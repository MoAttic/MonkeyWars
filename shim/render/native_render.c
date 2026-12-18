/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_render.h"
#include "native_report.h"
#include "gfx/n64c_dl_tags.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

static pthread_mutex_t g_native_render_lock = PTHREAD_MUTEX_INITIALIZER;
/* The frame's overlays in submit order. The array grows by doubling and has no fixed size (ruling 2143). The consumer
 * takes it whole and hands it back as the spare, so a steady frame allocates nothing. */
static N64cNativeOverlay *g_pending_overlays;
static size_t g_pending_count, g_pending_cap;
static N64cNativeOverlay *g_spare_overlays;
static size_t g_spare_cap;
static R_RenderStats g_last_stats;
static bool g_has_stats;
static N64cReportCause g_overlay_full, g_overlay_no_reference;

/* The stored mesh and quad draws, in id order. Ids rise by one, so the array is sorted and a lookup is a binary search.
 * It grows by doubling with no fixed size (ruling 2143). The head moves past released slots. */
typedef struct {
    uint64_t id;
    R_NativeDraw *draw; /* NULL once freed */
    uint32_t refs;
    bool retired;
} DrawSlot;
static DrawSlot *g_slots;
static size_t g_slot_head, g_slot_end, g_slot_cap;
static uint64_t g_next_draw_id = 1;
static N64cReportCause g_draw_refused;

/* Call with the lock held. */
static void slots_drop_front(void) {
    while (g_slot_head < g_slot_end && !g_slots[g_slot_head].draw)
        ++g_slot_head;
    if (g_slot_head == g_slot_end) {
        g_slot_head = g_slot_end = 0;
        g_next_draw_id = 1; /* nothing is stored, so no list can name an old id */
    } else if (g_slot_head > g_slot_cap / 2) {
        memmove(g_slots, g_slots + g_slot_head, (g_slot_end - g_slot_head) * sizeof(*g_slots));
        g_slot_end -= g_slot_head;
        g_slot_head = 0;
    }
}

static void slot_retire(DrawSlot *slot) {
    slot->retired = true;
    if (!slot->refs) {
        R_NativeDrawFree(slot->draw);
        slot->draw = NULL;
    }
}

static DrawSlot *slot_find(uint64_t id) {
    size_t lo = g_slot_head, hi = g_slot_end;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        if (g_slots[mid].id == id)
            return &g_slots[mid];
        if (g_slots[mid].id < id)
            lo = mid + 1;
        else
            hi = mid;
    }
    return NULL;
}

static uint64_t store_draw(R_NativeDraw *owned) {
    if (!owned)
        return 0;
    pthread_mutex_lock(&g_native_render_lock);
    uint64_t id = 0;
    if (g_slot_end == g_slot_cap) {
        const size_t cap = g_slot_cap ? g_slot_cap * 2 : 64;
        DrawSlot *grown = cap > g_slot_cap && cap <= SIZE_MAX / sizeof(*grown)
                              ? realloc(g_slots, cap * sizeof(*grown))
                              : NULL;
        if (grown) {
            g_slots = grown;
            g_slot_cap = cap;
        }
    }
    if (g_slot_end < g_slot_cap && g_next_draw_id <= N64C_DL_DRAW_ID_MAX) {
        id = g_next_draw_id++;
        g_slots[g_slot_end++] = (DrawSlot){.id = id, .draw = owned};
    }
    pthread_mutex_unlock(&g_native_render_lock);
    if (!id) {
        R_NativeDrawFree(owned);
        n64c_report_cause(&g_draw_refused, "native draw refused: memory for the draw store ran out");
    }
    return id;
}

uint64_t n64c_native_render_submit_draw(const R_NativeDraw *draw) {
    R_NativeDraw *owned = R_NativeDrawClone(draw);
    if (!owned) {
        n64c_report_cause(&g_draw_refused, "native draw refused: the draw is not valid");
        return 0;
    }
    return store_draw(owned);
}

uint64_t n64c_native_render_submit_quads(const R_Quad *quads, size_t count, R_MaterialHandle material,
                                         float ref_width, float ref_height, const R_Scissor *scissor) {
    R_NativeDraw *owned = R_NativeDrawFromQuads(quads, count, material, ref_width, ref_height, scissor);
    if (!owned) {
        n64c_report_cause(&g_draw_refused, "native draw refused: the quads are not valid");
        return 0;
    }
    return store_draw(owned);
}

uint64_t n64c_native_render_next_draw_id(void) {
    pthread_mutex_lock(&g_native_render_lock);
    const uint64_t id = g_next_draw_id;
    pthread_mutex_unlock(&g_native_render_lock);
    return id;
}

void n64c_native_render_release_before(uint64_t id) {
    pthread_mutex_lock(&g_native_render_lock);
    for (size_t i = g_slot_head; i < g_slot_end && g_slots[i].id < id; ++i)
        if (g_slots[i].draw && !g_slots[i].retired)
            slot_retire(&g_slots[i]);
    slots_drop_front();
    pthread_mutex_unlock(&g_native_render_lock);
}

const R_NativeDraw *n64c_native_render_draw_acquire(uint64_t id) {
    pthread_mutex_lock(&g_native_render_lock);
    DrawSlot *slot = slot_find(id);
    const R_NativeDraw *draw = NULL;
    if (slot && slot->draw && !slot->retired) {
        ++slot->refs;
        draw = slot->draw;
    }
    pthread_mutex_unlock(&g_native_render_lock);
    return draw;
}

void n64c_native_render_draw_put(uint64_t id) {
    pthread_mutex_lock(&g_native_render_lock);
    DrawSlot *slot = slot_find(id);
    if (slot && slot->refs) {
        --slot->refs;
        if (slot->retired && !slot->refs) {
            R_NativeDrawFree(slot->draw);
            slot->draw = NULL;
            slots_drop_front();
        }
    }
    pthread_mutex_unlock(&g_native_render_lock);
}

size_t n64c_native_render_draw_count(void) {
    pthread_mutex_lock(&g_native_render_lock);
    size_t count = 0;
    for (size_t i = g_slot_head; i < g_slot_end; ++i)
        count += g_slots[i].draw && !g_slots[i].retired;
    pthread_mutex_unlock(&g_native_render_lock);
    return count;
}

void n64c_native_render_reset(void) {
    pthread_mutex_lock(&g_native_render_lock);
    for (size_t i = g_slot_head; i < g_slot_end; ++i)
        if (g_slots[i].draw && !g_slots[i].retired)
            slot_retire(&g_slots[i]);
    slots_drop_front();
    g_pending_count = 0;
    g_last_stats = (R_RenderStats){0};
    g_has_stats = false;
    pthread_mutex_unlock(&g_native_render_lock);
}

/* Makes room for one more pending overlay. Call with the lock held. False when memory ran out. */
static bool pending_grow(void) {
    if (g_pending_count < g_pending_cap)
        return true;
    if (!g_pending_overlays && g_spare_overlays) {
        g_pending_overlays = g_spare_overlays;
        g_pending_cap = g_spare_cap;
        g_spare_overlays = NULL;
        g_spare_cap = 0;
        return g_pending_cap > 0;
    }
    const size_t cap = g_pending_cap ? g_pending_cap * 2 : 64;
    if (cap <= g_pending_cap || cap > SIZE_MAX / sizeof(*g_pending_overlays))
        return false;
    N64cNativeOverlay *grown = realloc(g_pending_overlays, cap * sizeof(*grown));
    if (!grown)
        return false;
    g_pending_overlays = grown;
    g_pending_cap = cap;
    return true;
}

void n64c_native_render_submit_color_rect(uint8_t r, uint8_t g, uint8_t b, uint8_t a, int32_t left,
                                          int32_t top, int32_t right, int32_t bottom,
                                          int32_t ref_width, int32_t ref_height) {
    if (ref_width <= 0 || ref_height <= 0) {
        n64c_report_cause(&g_overlay_no_reference,
                          "overlay refused: its reference size is not positive, so the surface it is laid out on is unknown");
        return;
    }
    if (a == 0 || right <= left || bottom <= top)
        return; /* nothing to draw: not an error */
    pthread_mutex_lock(&g_native_render_lock);
    const bool room = pending_grow();
    if (room)
        g_pending_overlays[g_pending_count++] = (N64cNativeOverlay){.r = r,
                                                                    .g = g,
                                                                    .b = b,
                                                                    .a = a,
                                                                    .left = left,
                                                                    .top = top,
                                                                    .right = right,
                                                                    .bottom = bottom,
                                                                    .ref_width = ref_width,
                                                                    .ref_height = ref_height};
    pthread_mutex_unlock(&g_native_render_lock);
    if (!room)
        n64c_report_cause(&g_overlay_full, "overlay dropped: memory for the frame's overlay queue ran out");
}

static atomic_bool g_widescreen;

void n64c_native_render_set_widescreen(bool on) { atomic_store(&g_widescreen, on); }

bool n64c_native_render_fill_in_list_exact(int32_t left, int32_t top, int32_t right, int32_t bottom) {
    const int32_t most = 1023; /* the list holds each edge in 10 bits */
    if (left < 0 || top < 0 || right > most || bottom > most || right <= left || bottom <= top)
        return false;
    /* A fill over the whole picture lands the same on a widescreen picture, which the interpreter widens to the whole
     * window (test_f3d_native_seam wide). A smaller one is placed by its own rules there and its edges differ. */
    const bool whole = left <= 0 && top <= 0 && right >= N64C_NATIVE_REF_WIDTH && bottom >= N64C_NATIVE_REF_HEIGHT;
    return whole || !atomic_load(&g_widescreen);
}

void n64c_native_render_submit_transition_overlay(uint8_t r, uint8_t g, uint8_t b, uint8_t a,
                                                  int32_t ref_width, int32_t ref_height) {
    n64c_native_render_submit_color_rect(r, g, b, a, 0, 0, ref_width, ref_height, ref_width, ref_height);
}

unsigned long n64c_native_render_dropped_count(void) { return n64c_report_count(&g_overlay_full); }

unsigned long n64c_native_render_refused_count(void) { return n64c_report_count(&g_overlay_no_reference); }

bool n64c_native_render_has_pending(void) {
    pthread_mutex_lock(&g_native_render_lock);
    const bool pending = g_pending_count > 0;
    pthread_mutex_unlock(&g_native_render_lock);
    return pending;
}

bool n64c_native_render_take_overlays(N64cNativeOverlay **out, size_t *count) {
    if (!out || !count)
        return false;
    *out = NULL;
    *count = 0;
    pthread_mutex_lock(&g_native_render_lock);
    const size_t pending = g_pending_count;
    N64cNativeOverlay *copy = NULL;
    if (pending > 0 && pending <= SIZE_MAX / sizeof(*copy)) {
        copy = malloc(pending * sizeof(*copy));
        if (copy) {
            memcpy(copy, g_pending_overlays, pending * sizeof(*copy));
            g_pending_count = 0;
        }
    }
    pthread_mutex_unlock(&g_native_render_lock);
    if (!copy) {
        if (pending > 0)
            n64c_report_cause(&g_overlay_full, "overlay dropped: memory for the frame's overlay queue ran out");
        return false;
    }
    *out = copy;
    *count = pending;
    return true;
}

size_t n64c_native_render_pending_count(void) {
    pthread_mutex_lock(&g_native_render_lock);
    const size_t count = g_pending_count;
    pthread_mutex_unlock(&g_native_render_lock);
    return count;
}

void n64c_native_render_scratch_release(N64cNativeRenderScratch *scratch) {
    if (!scratch)
        return;
    free(scratch->vertices);
    free(scratch->indices);
    free(scratch->materials);
    free(scratch->batches);
    memset(scratch, 0, sizeof(*scratch));
}

/* Makes the scratch hold at least count overlays. False when the size overflows or memory runs out. */
static bool scratch_reserve(N64cNativeRenderScratch *scratch, size_t count) {
    if (scratch->capacity >= count)
        return true;
    if (count > UINT32_MAX / 6 || count > SIZE_MAX / (4 * sizeof(R_Vertex)) ||
        count > SIZE_MAX / (6 * sizeof(uint32_t)) || count > SIZE_MAX / sizeof(R_Material) ||
        count > SIZE_MAX / sizeof(R_Batch))
        return false;
    R_Vertex *vertices = realloc(scratch->vertices, count * 4 * sizeof(R_Vertex));
    if (vertices)
        scratch->vertices = vertices;
    uint32_t *indices = vertices ? realloc(scratch->indices, count * 6 * sizeof(uint32_t)) : NULL;
    if (indices)
        scratch->indices = indices;
    R_Material *materials = indices ? realloc(scratch->materials, count * sizeof(R_Material)) : NULL;
    if (materials)
        scratch->materials = materials;
    R_Batch *batches = materials ? realloc(scratch->batches, count * sizeof(R_Batch)) : NULL;
    if (!batches)
        return false;
    scratch->batches = batches;
    scratch->capacity = count;
    return true;
}

/* Adds the pass that draws one finished mesh over the whole viewport. */
static bool submit_overlay_pass(R_CommandList *list, const R_Mesh *mesh, R_DrawState *draw_states,
                                uint32_t viewport_width, uint32_t viewport_height) {
    R_Pass pass;
    R_PassInit(&pass);
    pass.viewport = (R_Viewport){.x = 0.0f,
                                 .y = 0.0f,
                                 .width = (float)viewport_width,
                                 .height = (float)viewport_height,
                                 .min_depth = 0.0f,
                                 .max_depth = 1.0f,
                                 .enabled = true};
    pass.scissor = (R_Scissor){.x = 0, .y = 0, .width = viewport_width, .height = viewport_height, .enabled = true};
    pass.clear_flags = R_CLEAR_NONE;
    pass.mesh = *mesh;
    pass.has_mesh = true;
    pass.draw_states = draw_states;
    pass.draw_state_count = 1;
    return R_SubmitPass(list, &pass);
}

bool n64c_native_render_build_overlay_list(const N64cNativeOverlay *overlays, size_t overlay_count,
                                           uint32_t viewport_width, uint32_t viewport_height,
                                           N64cNativeRenderScratch *scratch,
                                           R_CommandList *out_list, R_RenderStats *out_stats,
                                           size_t *used) {
    if (used)
        *used = 0;
    if (!overlays || !overlay_count || !viewport_width || !viewport_height ||
        viewport_width > (uint32_t)INT32_MAX || viewport_height > (uint32_t)INT32_MAX || !scratch ||
        !out_list || !scratch_reserve(scratch, overlay_count))
        return false;

    scratch->draw_states[0] = (R_DrawState){.depth_test = false,
                                            .depth_write = false,
                                            .cull_mode = R_CULL_NONE,
                                            .blend_mode = R_BLEND_ALPHA,
                                            .alpha_compare = R_ALPHA_COMPARE_NONE,
                                            .alpha_cutoff = 0.0f,
                                            .sampler = {.wrap_u = R_WRAP_CLAMP,
                                                        .wrap_v = R_WRAP_CLAMP,
                                                        .filter = R_FILTER_NEAREST}};
    const float clear_zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    R_Free(out_list); /* a list the caller zeroed, or the one of the last call */
    R_Begin(out_list, clear_zero);
    out_list->retired_gbi_commands = 0;

    /* The renderer bounds nothing, so one list takes every overlay and used is the whole count. The loop below still
     * stops at a quad the builder refuses and reports how many it took, and the caller asks again for the rest. */
    const R_UIRect unit_src = {.x = 0.0f, .y = 0.0f, .width = 1.0f, .height = 1.0f};
    size_t added = 0, next = 0;
    {
        const size_t left = overlay_count;
        const R_UIBuffers buffers = {.vertices = scratch->vertices,
                                     .vertex_capacity = left * 4,
                                     .indices = scratch->indices,
                                     .index_capacity = left * 6,
                                     .materials = scratch->materials,
                                     .material_capacity = left,
                                     .batches = scratch->batches,
                                     .batch_capacity = left};
        R_UIBuilder builder;
        if (!R_UIBegin(&builder, &buffers, NULL, 0, (float)viewport_width, (float)viewport_height))
            return false;
        size_t in_mesh = 0;
        while (next < overlay_count) {
            const N64cNativeOverlay *ov = &overlays[next];
            if (ov->a == 0 || ov->right <= ov->left || ov->bottom <= ov->top || ov->ref_width <= 0 ||
                ov->ref_height <= 0) {
                ++next;
                continue;
            }
            const float sx = (float)viewport_width / (float)ov->ref_width;
            const float sy = (float)viewport_height / (float)ov->ref_height;
            const R_UIRect dst = {.x = (float)ov->left * sx,
                                  .y = (float)ov->top * sy,
                                  .width = (float)(ov->right - ov->left) * sx,
                                  .height = (float)(ov->bottom - ov->top) * sy};
            const R_UIPaint paint = {.rgba = {(float)ov->r / 255.0f, (float)ov->g / 255.0f,
                                              (float)ov->b / 255.0f, (float)ov->a / 255.0f},
                                     .wrap_u = R_WRAP_CLAMP,
                                     .wrap_v = R_WRAP_CLAMP,
                                     .filter = R_FILTER_NEAREST,
                                     .alpha_mode = R_ALPHA_BLEND,
                                     .alpha_cutoff = 0.0f};
            if (!R_UIAddQuad(&builder, R_TEXTURE_NONE, dst, unit_src, &paint)) {
                if (!in_mesh)
                    return false; /* an empty mesh refuses it: the overlay itself is bad */
                break;            /* the list is full: this overlay starts the next one */
            }
            ++in_mesh;
            ++next;
        }
        if (in_mesh) {
            R_Mesh mesh;
            if (!R_UIFinish(&builder, &mesh) ||
                !submit_overlay_pass(out_list, &mesh, scratch->draw_states, viewport_width, viewport_height))
                return false;
            added = in_mesh;
        }
    }
    if (used)
        *used = next;
    if (!added || !R_Validate(out_list))
        return false;
    if (out_stats)
        R_ComputeStats(out_list, out_stats);
    return true;
}

bool n64c_native_render_consume_command_list(uint32_t viewport_width, uint32_t viewport_height,
                                             N64cNativeRenderScratch *scratch,
                                             R_CommandList *out_list, R_RenderStats *out_stats) {
    N64cNativeOverlay *taken = NULL;
    size_t count = 0, cap = 0;
    pthread_mutex_lock(&g_native_render_lock);
    if (g_pending_count > 0) {
        taken = g_pending_overlays;
        count = g_pending_count;
        cap = g_pending_cap;
        g_pending_overlays = NULL;
        g_pending_count = 0;
        g_pending_cap = 0;
    }
    pthread_mutex_unlock(&g_native_render_lock);
    if (!count)
        return false;
    R_RenderStats stats = {0};
    size_t used = 0;
    const bool built = n64c_native_render_build_overlay_list(taken, count, viewport_width, viewport_height,
                                                             scratch, out_list, &stats, &used);
    pthread_mutex_lock(&g_native_render_lock);
    if (used > 0 && used < count) {
        /* The list was full: the rest waits at the head of the queue for the next call. */
        const size_t rest = count - used;
        const size_t need = rest + g_pending_count;
        if (need <= g_pending_cap || need <= SIZE_MAX / sizeof(*taken)) {
            N64cNativeOverlay *queue = need <= g_pending_cap
                                           ? g_pending_overlays
                                           : realloc(g_pending_overlays, need * sizeof(*queue));
            if (queue) {
                if (need > g_pending_cap)
                    g_pending_cap = need;
                memmove(queue + rest, queue, g_pending_count * sizeof(*queue));
                memcpy(queue, taken + used, rest * sizeof(*queue));
                g_pending_overlays = queue;
                g_pending_count = need;
            } else {
                n64c_report_cause(&g_overlay_full, "overlay dropped: memory for the frame's overlay queue ran out");
            }
        }
    }
    /* The array goes back as the spare, the larger of two kept. */
    if (!g_spare_overlays || g_spare_cap < cap) {
        N64cNativeOverlay *smaller = g_spare_overlays;
        g_spare_overlays = taken;
        g_spare_cap = cap;
        taken = smaller;
    }
    pthread_mutex_unlock(&g_native_render_lock);
    free(taken);
    if (!built)
        return false;
    n64c_native_render_record_stats(&stats);
    if (out_stats)
        *out_stats = stats;
    return true;
}

void n64c_native_render_record_stats(const R_RenderStats *stats) {
    if (!stats)
        return;
    pthread_mutex_lock(&g_native_render_lock);
    g_last_stats = *stats;
    g_has_stats = true;
    pthread_mutex_unlock(&g_native_render_lock);
}

bool n64c_native_render_last_stats(R_RenderStats *out_stats) {
    if (!out_stats)
        return false;
    pthread_mutex_lock(&g_native_render_lock);
    const bool ok = g_has_stats;
    if (ok)
        *out_stats = g_last_stats;
    pthread_mutex_unlock(&g_native_render_lock);
    return ok;
}
