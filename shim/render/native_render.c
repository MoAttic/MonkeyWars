/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_render.h"
#include "native_ui_filter.h"
#include "native_glyph.h"
#include "native_report.h"
#include "native_sky.h"
#include "gfx/n64c_dl.h"
#include "render/native_extract.h"
#include "render/native_texture.h"
#include "gfx/n64c_dl_tags.h"
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static pthread_mutex_t g_native_render_lock = PTHREAD_MUTEX_INITIALIZER;
/* The frame's overlays in submit order. The array grows by doubling and has no fixed size. The consumer
 * takes it whole and hands it back as the spare, so a steady frame allocates nothing. */
static N64cNativeOverlay *g_pending_overlays;
static size_t g_pending_count, g_pending_cap;
static N64cNativeOverlay *g_spare_overlays;
static size_t g_spare_cap;
static R_RenderStats g_last_stats;
static bool g_has_stats;
static N64cReportCause g_overlay_full, g_overlay_no_reference;

/* The stored mesh and quad draws, in id order. Ids rise by one, so the array is sorted and a lookup is a binary search.
 * It grows by doubling with no fixed size. The head moves past released slots. */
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

uint64_t n64c_native_render_submit_gradient(float left, float top, float right, float bottom, const uint8_t rgba[4][4],
                                            float ref_width, float ref_height) {
    if (!rgba || !(right > left) || !(bottom > top) || !(ref_width > 0.0f) || !(ref_height > 0.0f))
        return 0;
    R_MaterialDef def = R_MaterialDefault(R_TEXTURE_NONE);
    def.state.depth_test = false;
    def.state.depth_write = false;
    def.state.blend_mode = R_BLEND_ALPHA;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    if (material == R_MATERIAL_NONE)
        return 0;
    const float x0 = 2.0f * left / ref_width - 1.0f, x1 = 2.0f * right / ref_width - 1.0f;
    const float y0 = 1.0f - 2.0f * top / ref_height, y1 = 1.0f - 2.0f * bottom / ref_height;
    const float px[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
    R_Vertex vertices[4];
    for (int i = 0; i < 4; ++i) {
        vertices[i] = (R_Vertex){.position = {px[i][0], px[i][1], 0.0f}, .uv = {0.0f, 0.0f}};
        for (int c = 0; c < 4; ++c)
            vertices[i].color[c] = (float)rgba[i][c] / 255.0f;
    }
    /* The split runs along the top left to bottom right diagonal, as the guest's two triangles do, so a corner colour
     * blends over the same triangles. */
    const uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
    R_NativeDraw draw;
    R_NativeDrawInit(&draw);
    draw.vertices = vertices;
    draw.vertex_count = 4;
    draw.indices = indices;
    draw.index_count = 6;
    draw.material = material;
    draw.ref_width = ref_width;
    draw.ref_height = ref_height;
    return n64c_native_render_submit_draw(&draw);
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

void n64c_native_render_release(uint64_t id) {
    pthread_mutex_lock(&g_native_render_lock);
    DrawSlot *slot = slot_find(id);
    if (slot && slot->draw && !slot->retired)
        slot_retire(slot);
    slots_drop_front();
    pthread_mutex_unlock(&g_native_render_lock);
}

const R_NativeDraw *n64c_native_render_draw_acquire(uint64_t id) {
    pthread_mutex_lock(&g_native_render_lock);
    DrawSlot *slot = slot_find(id);
    const R_NativeDraw *draw = NULL;
    /* A released draw that a holder still keeps (a stored frame of the interpolation) stays drawable for as long as it is
     * held: its holder took it to draw that frame again, after the list that named it stopped running. */
    if (slot && slot->draw && (!slot->retired || slot->refs)) {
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

bool n64c_native_render_widescreen(void) { return atomic_load(&g_widescreen); }

bool n64c_native_render_fill_in_list_exact(int32_t left, int32_t top, int32_t right, int32_t bottom) {
    const int32_t most = 1023; /* the list holds each edge in 10 bits */
    if (left < 0 || top < 0 || right > most || bottom > most || right <= left || bottom <= top)
        return false;
    /* On a widescreen picture the renderer places the fill by the interpreter's own rules (native_place.h). The real
     * scenes match the guest's picture with it: split-1p-hopeless in every frame, pause-4p in all but one frame of 954.
     * The wide seam test reports a soft edge on its guest picture that comes from its scaled readback, not the surface. */
    return true;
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
    free(scratch->minified);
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

/* The texture registry. Entries hold their pixels apart from the entry array, so growing the array never moves a texture
 * a draw may still read. Slots is an open addressed table of entry numbers plus one (0 is empty) that doubles with the
 * count. Both live under the render lock. */
typedef struct {
    uint64_t hash;
    uint32_t width;
    uint32_t height;
    uint8_t *rgba8;
} NativeTexture;
static NativeTexture *g_textures;
static size_t g_texture_count, g_texture_cap;
static uint32_t *g_texture_slots;
static size_t g_texture_slot_cap;

static uint64_t texture_hash(uint32_t width, uint32_t height, const uint8_t *rgba8, size_t bytes) {
    uint64_t hash = UINT64_C(1469598103934665603);
    const uint32_t dims[2] = {width, height};
    const uint8_t *dim_bytes = (const uint8_t *)dims;
    for (size_t i = 0; i < sizeof(dims); ++i)
        hash = (hash ^ dim_bytes[i]) * UINT64_C(1099511628211);
    for (size_t i = 0; i < bytes; ++i)
        hash = (hash ^ rgba8[i]) * UINT64_C(1099511628211);
    return hash;
}

/* Rebuilds the slot table for at least count entries. Call with the lock held. False when memory ran out. */
static bool texture_slots_grow(size_t count) {
    size_t cap = g_texture_slot_cap ? g_texture_slot_cap : 256;
    while (cap < count * 2 + 2) {
        if (cap > SIZE_MAX / 4)
            return false;
        cap *= 2;
    }
    if (cap == g_texture_slot_cap)
        return true;
    uint32_t *slots = calloc(cap, sizeof(*slots));
    if (!slots)
        return false;
    for (size_t i = 0; i < g_texture_count; ++i) {
        size_t at = (size_t)g_textures[i].hash & (cap - 1);
        while (slots[at])
            at = (at + 1) & (cap - 1);
        slots[at] = (uint32_t)(i + 1);
    }
    free(g_texture_slots);
    g_texture_slots = slots;
    g_texture_slot_cap = cap;
    return true;
}

uint32_t n64c_native_texture_register(uint32_t width, uint32_t height, const uint8_t *rgba8) {
    if (!rgba8 || !width || !height || (size_t)width > SIZE_MAX / 4u / height)
        return 0; /* no fixed size: only a texture whose byte count overflows is refused */
    const size_t bytes = (size_t)width * height * 4u;
    const uint64_t hash = texture_hash(width, height, rgba8, bytes);
    uint32_t id = 0;
    pthread_mutex_lock(&g_native_render_lock);
    if (g_texture_slot_cap) {
        size_t at = (size_t)hash & (g_texture_slot_cap - 1);
        while (g_texture_slots[at]) {
            const NativeTexture *entry = &g_textures[g_texture_slots[at] - 1];
            if (entry->hash == hash && entry->width == width && entry->height == height &&
                !memcmp(entry->rgba8, rgba8, bytes)) {
                id = g_texture_slots[at];
                break;
            }
            at = (at + 1) & (g_texture_slot_cap - 1);
        }
    }
    if (!id && g_texture_count < N64C_NATIVE_TEXTURE_MAX_ID && texture_slots_grow(g_texture_count + 1)) {
        uint8_t *copy = malloc(bytes);
        bool room = copy != NULL;
        if (room && g_texture_count == g_texture_cap) {
            const size_t cap = g_texture_cap ? g_texture_cap * 2 : 64;
            NativeTexture *grown = cap > g_texture_cap && cap <= SIZE_MAX / sizeof(*grown)
                                       ? realloc(g_textures, cap * sizeof(*grown))
                                       : NULL;
            if (grown) {
                g_textures = grown;
                g_texture_cap = cap;
            } else {
                room = false;
            }
        }
        if (room) {
            memcpy(copy, rgba8, bytes);
            g_textures[g_texture_count] = (NativeTexture){hash, width, height, copy};
            size_t at = (size_t)hash & (g_texture_slot_cap - 1);
            while (g_texture_slots[at])
                at = (at + 1) & (g_texture_slot_cap - 1);
            id = (uint32_t)++g_texture_count;
            g_texture_slots[at] = id;
        } else {
            free(copy);
        }
    }
    pthread_mutex_unlock(&g_native_render_lock);
    return id;
}

bool n64c_native_texture_get(uint32_t id, R_Texture *out) {
    bool found = false;
    pthread_mutex_lock(&g_native_render_lock);
    if (id && id <= g_texture_count) {
        const NativeTexture *entry = &g_textures[id - 1];
        if (out)
            *out = (R_Texture){.width = entry->width, .height = entry->height, .rgba8 = entry->rgba8};
        found = true;
    }
    pthread_mutex_unlock(&g_native_render_lock);
    return found;
}

size_t n64c_native_texture_count(void) {
    pthread_mutex_lock(&g_native_render_lock);
    const size_t count = g_texture_count;
    pthread_mutex_unlock(&g_native_render_lock);
    return count;
}

/* A box filter over the texture area u0,v0 to u1,v1 (texels) into out_w by out_h texels: each output texel is the mean of
 * the source it covers, with the fractional edges weighted by their coverage and colour weighted by alpha. The renderer
 * samples two texels a pixel and has no mip chain, so a sprite that shrinks its texture many times would show stripes
 * the cartridge's picture averages away. The result is in the scratch. False when memory runs out. */
static bool box_minify(N64cNativeRenderScratch *scratch, const R_Texture *tex, float u0, float v0, float u1, float v1,
                       uint32_t out_w, uint32_t out_h) {
    if (out_w == 0 || out_h == 0 || (size_t)out_w > SIZE_MAX / 4u / (size_t)out_h)
        return false;
    const size_t bytes = (size_t)out_w * (size_t)out_h * 4u;
    if (scratch->minified_capacity < bytes) {
        uint8_t *grown = realloc(scratch->minified, bytes);
        if (!grown)
            return false;
        scratch->minified = grown;
        scratch->minified_capacity = bytes;
    }
    const float du = (u1 - u0) / (float)out_w, dv = (v1 - v0) / (float)out_h;
    for (uint32_t j = 0; j < out_h; ++j) {
        const float y0 = v0 + (float)j * dv, y1 = y0 + dv;
        const int ty0 = (int)floorf(y0), ty1 = (int)ceilf(y1);
        for (uint32_t i = 0; i < out_w; ++i) {
            const float x0 = u0 + (float)i * du, x1 = x0 + du;
            const int tx0 = (int)floorf(x0), tx1 = (int)ceilf(x1);
            double sum_w = 0.0, sum_a = 0.0, sum_c[3] = {0.0, 0.0, 0.0};
            for (int ty = ty0; ty < ty1; ++ty) {
                const float wy = fminf((float)(ty + 1), y1) - fmaxf((float)ty, y0);
                if (wy <= 0.0f)
                    continue;
                const uint32_t cy = (uint32_t)(ty < 0 ? 0 : ty >= (int)tex->height ? (int)tex->height - 1 : ty);
                for (int tx = tx0; tx < tx1; ++tx) {
                    const float wx = fminf((float)(tx + 1), x1) - fmaxf((float)tx, x0);
                    if (wx <= 0.0f)
                        continue;
                    const uint32_t cx = (uint32_t)(tx < 0 ? 0 : tx >= (int)tex->width ? (int)tex->width - 1 : tx);
                    const uint8_t *px = tex->rgba8 + ((size_t)cy * tex->width + cx) * 4u;
                    const double weight = (double)wx * (double)wy;
                    sum_w += weight;
                    sum_a += weight * px[3];
                    for (int c = 0; c < 3; ++c)
                        sum_c[c] += weight * px[3] * px[c];
                }
            }
            uint8_t *out = scratch->minified + ((size_t)j * out_w + i) * 4u;
            for (int c = 0; c < 3; ++c)
                out[c] = sum_a > 0.0 ? (uint8_t)(sum_c[c] / sum_a + 0.5) : 0;
            out[3] = sum_w > 0.0 ? (uint8_t)(sum_a / sum_w + 0.5) : 0;
        }
    }
    return true;
}

static _Atomic(N64cNativePlaceFn) g_sprite_place;

void n64c_native_render_set_place(N64cNativePlaceFn place) { atomic_store(&g_sprite_place, place); }

bool n64c_native_render_build_sprite_list(const N64cNativeSprite *sprite, uint32_t viewport_width,
                                          uint32_t viewport_height, N64cNativeRenderScratch *scratch,
                                          R_CommandList *out_list, R_RenderStats *out_stats) {
    R_Texture image;
    N64cNativeSprite placed;
    if (!sprite || !scratch || !out_list || !viewport_width || !viewport_height || sprite->ref_width <= 0 ||
        sprite->ref_height <= 0 || sprite->right <= sprite->left || sprite->bottom <= sprite->top ||
        sprite->u1 <= sprite->u0 || sprite->v1 <= sprite->v0 || !n64c_native_texture_get(sprite->texture, &image) ||
        !scratch_reserve(scratch, 1))
        return false;
    N64cNativePlaceFn place = atomic_load(&g_sprite_place);
    if (place) {
        placed = *sprite;
        if (!place(&placed, viewport_width, viewport_height))
            return false;
        sprite = &placed;
    }
    scratch->draw_states[0] = (R_DrawState){.depth_test = false,
                                            .depth_write = false,
                                            .cull_mode = R_CULL_NONE,
                                            .blend_mode = R_BLEND_ALPHA,
                                            .alpha_compare = R_ALPHA_COMPARE_NONE,
                                            .alpha_cutoff = 0.0f,
                                            .sampler = {.wrap_u = R_WRAP_CLAMP,
                                                        .wrap_v = R_WRAP_CLAMP,
                                                        .filter = n64c_ui_filter_linear() ? R_FILTER_LINEAR : R_FILTER_NEAREST}};
    const float clear_zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    R_Begin(out_list, clear_zero);
    out_list->retired_gbi_commands = 0;
    const float sx = (float)viewport_width / (float)sprite->ref_width;
    const float sy = (float)viewport_height / (float)sprite->ref_height;
    const R_UIRect dst = {.x = sprite->left * sx,
                          .y = sprite->top * sy,
                          .width = (sprite->right - sprite->left) * sx,
                          .height = (sprite->bottom - sprite->top) * sy};
    R_UIRect src = {.x = sprite->u0,
                    .y = sprite->v0,
                    .width = sprite->u1 - sprite->u0,
                    .height = sprite->v1 - sprite->v0};
    /* A sprite that shrinks its texture is drawn from a box filtered copy at the size it lands, so it shows the
     * average the picture shows and not two texels a pixel. An axis that does not shrink keeps its texels. */
    const float shrink_x = dst.width > 0.0f ? src.width / dst.width : 1.0f;
    const float shrink_y = dst.height > 0.0f ? src.height / dst.height : 1.0f;
    if (shrink_x > 1.0f || shrink_y > 1.0f) {
        const long want_w = lroundf(shrink_x > 1.0f ? dst.width : src.width);
        const long want_h = lroundf(shrink_y > 1.0f ? dst.height : src.height);
        const uint32_t out_w = want_w < 1 ? 1u : (uint32_t)want_w, out_h = want_h < 1 ? 1u : (uint32_t)want_h;
        if (box_minify(scratch, &image, src.x, src.y, src.x + src.width, src.y + src.height, out_w, out_h)) {
            image.width = out_w;
            image.height = out_h;
            image.rgba8 = scratch->minified;
            src = (R_UIRect){.x = 0.0f, .y = 0.0f, .width = (float)out_w, .height = (float)out_h};
        }
    }
    const R_UIPaint paint = {.rgba = {(float)sprite->r / 255.0f, (float)sprite->g / 255.0f,
                                      (float)sprite->b / 255.0f, (float)sprite->a / 255.0f},
                             .wrap_u = R_WRAP_CLAMP,
                             .wrap_v = R_WRAP_CLAMP,
                             .filter = n64c_ui_filter_linear() ? R_FILTER_LINEAR : R_FILTER_NEAREST,
                             .alpha_mode = R_ALPHA_BLEND,
                             .alpha_cutoff = 0.0f};
    const R_UIBuffers buffers = {.vertices = scratch->vertices,
                                 .vertex_capacity = 4,
                                 .indices = scratch->indices,
                                 .index_capacity = 6,
                                 .materials = scratch->materials,
                                 .material_capacity = 1,
                                 .batches = scratch->batches,
                                 .batch_capacity = 1};
    R_UIBuilder builder;
    R_Mesh mesh;
    scratch->textures[0] = image; /* the mesh keeps a pointer to its textures, so they live in the scratch, not here */
    if (!R_UIBegin(&builder, &buffers, scratch->textures, 1, (float)viewport_width, (float)viewport_height) ||
        !R_UIAddQuad(&builder, 0, dst, src, &paint) || !R_UIFinish(&builder, &mesh) ||
        !submit_overlay_pass(out_list, &mesh, scratch->draw_states, viewport_width, viewport_height) ||
        !R_Validate(out_list))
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

/* A sky fan as a native draw. The fan's vertices are the guest's own, in the space its model view matrix takes, so the
 * draw uses the matrices the list loaded (use_guest_matrices) and the game gives no matrix. */
static uint64_t sky_fan_submit(const N64cSkyFanSubmit *fan) {
    if (!fan || !fan->triangles || !fan->texels)
        return 0;
    if (fan->log2_width < 0 || fan->log2_height < 0 || fan->log2_width > N64C_SKY_FRAME_MAX_LOG2 ||
        fan->log2_height > N64C_SKY_FRAME_MAX_LOG2)
        return 0;
    const uint32_t width = 1u << fan->log2_width;
    const uint32_t height = 1u << fan->log2_height;
    uint8_t *rgba = malloc((size_t)width * height * 4u);
    if (!rgba)
        return 0;
    if (!n64c_sky_decode_frame(fan->format, fan->log2_width, fan->log2_height, fan->texels, fan->palette, rgba)) {
        free(rgba);
        return 0;
    }
    const R_TextureHandle texture = R_RegisterTexture(width, height, rgba);
    free(rgba);
    if (texture == R_TEXTURE_NONE)
        return 0;
    N64cSkyFanMesh mesh;
    n64c_sky_fan_to_mesh(fan->vertices, fan->triangles, width, height, &mesh);
    for (size_t i = 0; i < mesh.vertex_count; i++) {
        mesh.vertices[i].uv[0] *= fan->scale_s;
        mesh.vertices[i].uv[1] *= fan->scale_t;
        if (fan->combine == 32) {
            for (int c = 0; c < 3; c++)
                mesh.vertices[i].color[c] *= (float)fan->env[c] / 255.0f;
        }
    }
    R_MaterialDef def = R_MaterialDefault(texture);
    def.state.depth_test = true;
    def.state.depth_write = false;
    def.state.cull_mode = R_CULL_NONE;
    def.state.blend_mode = R_BLEND_ALPHA;
    def.state.combiner_mode = R_COMBINER_MODULATE;
    def.state.sampler.wrap_u = R_WRAP_REPEAT;
    def.state.sampler.wrap_v = R_WRAP_REPEAT;
    def.state.sampler.filter = R_FILTER_LINEAR;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    if (material == R_MATERIAL_NONE)
        return 0;
    R_NativeDraw draw;
    R_NativeDrawInit(&draw);
    draw.vertices = mesh.vertices;
    draw.vertex_count = mesh.vertex_count;
    draw.indices = mesh.indices;
    draw.index_count = mesh.index_count;
    draw.material = material;
    draw.use_guest_matrices = true;
    const uint64_t id = n64c_native_render_submit_draw(&draw);
    if (id != 0) {
        /* A scene that draws a sky fan is found by this line, so the parity runs can pick it. */
        static atomic_ullong fans;
        const unsigned long long count = atomic_fetch_add(&fans, 1) + 1;
        if (count == 1 || count % 1000 == 0)
            fprintf(stderr, "native-sky: fan draws submitted %llu\n", count);
    }
    return id;
}

/* The game finds the sky fan submit through a pointer, so its own unit tests link without the renderer. */
__attribute__((constructor)) static void install_sky_fan_submit(void) {
    n64c_sky_fan_native_submit = sky_fan_submit;
}

/* A lens flare tile as a native texture rectangle. The I4 intensity becomes a grey texture with the intensity in all four
 * channels, which the rectangle's colour (env rgb and env alpha) multiplies: the guest combiner with a black prim. */
static int flare_tile(const N64cSkyFlareTile *tile, uint64_t parts[4]) {
    if (!tile || !tile->pixels || !tile->width || !tile->height || (tile->width & 1u))
        return 0;
    if (atomic_load(&g_widescreen))
        return 0;
    if (tile->right > 0xfffu || tile->bottom > 0xfffu || tile->left > 0xfffu || tile->top > 0xfffu ||
        tile->width > 0x7fffu || tile->height > 0x7fffu)
        return 0;
    if (!parts)
        return 1;
    const size_t pixels = (size_t)tile->width * tile->height;
    uint8_t *rgba = malloc(pixels * 4u);
    if (!rgba)
        return 0;
    for (size_t i = 0; i < pixels; i++) {
        const uint8_t byte = tile->pixels[i >> 1];
        const uint8_t v = (uint8_t)(((i & 1u) ? (byte & 0xfu) : (byte >> 4)) * 17u);
        rgba[i * 4 + 0] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = rgba[i * 4 + 3] = v;
    }
    const uint32_t texture = n64c_native_texture_register(tile->width, tile->height, rgba);
    free(rgba);
    if (!texture)
        return 0;
    N64cDlTexRect rect;
    rect.texture = texture;
    rect.left = tile->left;
    rect.top = tile->top;
    rect.right = tile->right;
    rect.bottom = tile->bottom;
    rect.s = 0;
    rect.t = 0;
    rect.dsdx = tile->dsdx;
    rect.dtdy = tile->dtdy;
    rect.rgba = (uint32_t)tile->env[0] << 24 | (uint32_t)tile->env[1] << 16 | (uint32_t)tile->env[2] << 8 | tile->env[3];
    rect.flags = N64C_DL_TEXRECT_FILTER_LINEAR;
    n64c_dl_texrect_pack(&rect, parts);
    static atomic_ullong tiles;
    const unsigned long long count = atomic_fetch_add(&tiles, 1) + 1;
    if (count == 1 || count % 1000 == 0)
        fprintf(stderr, "native-sky: flare tiles submitted %llu\n", count);
    return 1;
}

__attribute__((constructor)) static void install_sky_flare_tile(void) {
    n64c_sky_flare_native_tile = flare_tile;
}

/* The look at every translated root at r_nativeWorld 2. It rewrites the root so the triangles the extractor models draw
 * natively and the rest stay guest (n64c_extract_rewrite), and counts what it covered and what stopped it, so the counts
 * say what to model next. A line prints at the first root and every 100th. */

/* Every opcode the root runs, calls followed, counted once per root: what the frame holds, not only the first command
 * the extractor stops at. The stack of return points grows with the nesting. */
static atomic_ullong g_root_ops[256];

/* The screen the root draws on, read from its scissors: the largest lower right corner any G_SETSCISSOR names, in pixels.
 * A scissor or viewport that covers it whole is no clip, and one that does not keeps its fraction of it. 0 when the root
 * sets no scissor. */
static void survey_root(const uintptr_t *root, uint32_t *screen_width, uint32_t *screen_height) {
    *screen_width = *screen_height = 0;
    typedef struct {
        const uintptr_t *list;
        size_t next;
    } Back;
    Back *back = NULL;
    size_t depth = 0, capacity = 0;
    const uintptr_t *list = root;
    for (size_t i = 0;; i++) {
        const uint32_t op = (uint32_t)(list[i * 2] >> 24) & 0xffu;
        if (op == 0xDFu) {
            if (!depth)
                break;
            depth--;
            list = back[depth].list;
            i = back[depth].next - 1;
            continue;
        }
        atomic_fetch_add(&g_root_ops[op], 1);
        if (op == 0xEDu) { /* G_SETSCISSOR: upper left then lower right, x then y, 10.2 */
            const uint32_t w1 = (uint32_t)list[i * 2 + 1];
            const uint32_t lrx = (w1 >> 12 & 0xFFFu) / 4u, lry = (w1 & 0xFFFu) / 4u;
            if (lrx > *screen_width)
                *screen_width = lrx;
            if (lry > *screen_height)
                *screen_height = lry;
        }
        if (op == 0xDEu && list[i * 2 + 1]) {
            if (!(list[i * 2] >> 16 & 1u)) {
                if (depth == capacity) {
                    const size_t grown = capacity ? capacity * 2 : 16;
                    Back *bigger = realloc(back, grown * sizeof *back);
                    if (!bigger)
                        break;
                    back = bigger;
                    capacity = grown;
                }
                back[depth++] = (Back){list, i + 1};
            }
            list = (const uintptr_t *)list[i * 2 + 1];
            i = (size_t)-1;
        }
    }
    free(back);
}

/* The ids of the native draws the rewritten lists of one arena name. The arena releases them when it resets, which is when
 * its lists stop running, so a draw lives exactly as long as the lists that name it. */
typedef struct {
    uint64_t *ids;
    size_t count, capacity;
} RootIds;

static void release_root_ids(void *user) {
    RootIds *ids = user;
    for (size_t i = 0; i < ids->count; i++)
        n64c_native_render_release(ids->ids[i]);
    free(ids->ids);
    free(ids);
}

typedef struct {
    N64cDlArena *arena;
    RootIds *ids;
} RootRewrite;

static void *rewrite_alloc(void *user, size_t bytes) {
    return n64c_dl_arena_alloc(((RootRewrite *)user)->arena, bytes);
}

static uint64_t rewrite_submit(void *user, const R_NativeDraw *draw) {
    RootIds *ids = ((RootRewrite *)user)->ids;
    if (ids->count == ids->capacity) {
        const size_t grown = ids->capacity ? ids->capacity * 2 : 64;
        uint64_t *bigger = grown > ids->capacity && grown <= SIZE_MAX / sizeof *bigger ? realloc(ids->ids, grown * sizeof *bigger) : NULL;
        if (!bigger)
            return 0;
        ids->ids = bigger;
        ids->capacity = grown;
    }
    const uint64_t id = n64c_native_render_submit_draw(draw);
    if (id)
        ids->ids[ids->count++] = id;
    return id;
}

/* How many triangle commands each unmodelled combiner word kept. Distinct words are few, so a list that grows with them and
 * is searched in a line is enough. */
typedef struct {
    uint32_t w0, w1;
    unsigned long long count;
} CombineCount;
static pthread_mutex_t g_combine_lock = PTHREAD_MUTEX_INITIALIZER;
static CombineCount *g_combines;
static size_t g_combine_count, g_combine_capacity;

static void note_combiner(void *user, uint32_t w0, uint32_t w1) {
    (void)user;
    pthread_mutex_lock(&g_combine_lock);
    size_t i = 0;
    while (i < g_combine_count && (g_combines[i].w0 != w0 || g_combines[i].w1 != w1))
        i++;
    if (i == g_combine_count) {
        if (g_combine_count == g_combine_capacity) {
            const size_t grown = g_combine_capacity ? g_combine_capacity * 2 : 32;
            CombineCount *bigger = realloc(g_combines, grown * sizeof *bigger);
            if (!bigger) {
                pthread_mutex_unlock(&g_combine_lock);
                return;
            }
            g_combines = bigger;
            g_combine_capacity = grown;
        }
        g_combines[g_combine_count++] = (CombineCount){w0, w1, 0};
    }
    g_combines[i].count++;
    pthread_mutex_unlock(&g_combine_lock);
}

static void print_combiners(void) {
    pthread_mutex_lock(&g_combine_lock);
    fprintf(stderr, "native-world: combiner words not modelled, by triangle commands kept:");
    unsigned long long below = ~0ull; /* the next word is the largest count under the last one printed, or equal to it later */
    size_t after = 0;
    for (unsigned rank = 0; rank < 12; rank++) {
        size_t best = g_combine_count;
        for (size_t i = 0; i < g_combine_count; i++) {
            const bool eligible = g_combines[i].count < below || (g_combines[i].count == below && i >= after);
            if (eligible && (best == g_combine_count || g_combines[i].count > g_combines[best].count))
                best = i;
        }
        if (best == g_combine_count)
            break;
        fprintf(stderr, " 0x%08x/0x%08x=%llu", g_combines[best].w0, g_combines[best].w1, g_combines[best].count);
        below = g_combines[best].count;
        after = best + 1;
    }
    fprintf(stderr, "\n");
    pthread_mutex_unlock(&g_combine_lock);
}

static _Atomic(bool (*)(void *, const void *, R_NativeInterpFactor *)) g_matrix_sample;
static _Atomic(void *) g_matrix_sample_user;

void n64c_native_render_set_matrix_sample(bool (*sample)(void *user, const void *matrix, R_NativeInterpFactor *out),
                                          void *user) {
    atomic_store(&g_matrix_sample_user, user);
    atomic_store(&g_matrix_sample, sample);
}

void *n64c_native_render_matrix_sample_user(void) {
    return atomic_load(&g_matrix_sample) ? atomic_load(&g_matrix_sample_user) : NULL;
}

/* The extractor's hook: the lookup is the one the frame interpolation set, with its own user pointer, so the texture
 * resolver keeps the hooks' user for itself. */
static bool matrix_sample_hook(void *unused, const void *matrix, R_NativeInterpFactor *out) {
    (void)unused;
    bool (*sample)(void *, const void *, R_NativeInterpFactor *) = atomic_load(&g_matrix_sample);
    return sample && sample(atomic_load(&g_matrix_sample_user), matrix, out);
}

bool native_render_sample(const void *matrix, R_NativeInterpFactor *out) { return matrix_sample_hook(NULL, matrix, out); }

static atomic_ullong g_rw_roots, g_rw_rewritten, g_rw_draws, g_rw_covered, g_rw_kept, g_rw_poisoned;
static atomic_ullong g_rw_poison_op[256], g_rw_refused_op[256], g_rw_kept_why[3], g_rw_kept_detail[16];

static const uintptr_t *observe_root(const uintptr_t *root, const N64cDlStats *stats, N64cDlArena *arena) {
    (void)stats;
    if (n64c_native_world_mode != 2 || !arena)
        return NULL;
    uint32_t screen_width = 0, screen_height = 0;
    survey_root(root, &screen_width, &screen_height);
    /* The rewrite covers the triangles the extractor models and leaves the rest of the root to the guest. Textured
     * triangles are modelled through the texture resolver (render/native_texture.h). */
    if (!arena->release) {
        RootIds *fresh = calloc(1, sizeof *fresh);
        if (fresh) {
            arena->release = release_root_ids;
            arena->release_user = fresh;
        }
    }
    const uintptr_t *rewritten = NULL;
    N64cRewriteStats rs = {0};
    if (arena->release == release_root_ids) {
        RootRewrite state = {arena, arena->release_user};
        const N64cExtractRewrite rw = {rewrite_alloc, rewrite_submit, &state, note_combiner};
        N64cExtractHooks hooks = {0};
        hooks.resolve_texture = n64c_native_resolve_texture;
        hooks.matrix_sample = matrix_sample_hook;
        hooks.screen_width = screen_width;
        hooks.screen_height = screen_height;
        rewritten = n64c_extract_rewrite(root, &hooks, &rw, &rs);
    }
    const unsigned long long seen = atomic_fetch_add(&g_rw_roots, 1) + 1;
    atomic_fetch_add(&g_rw_rewritten, rewritten != NULL);
    atomic_fetch_add(&g_rw_draws, rs.draws);
    atomic_fetch_add(&g_rw_covered, rs.covered);
    atomic_fetch_add(&g_rw_kept, rs.kept);
    for (unsigned i = 0; i < 256; i++)
        if (rs.refusals[i])
            atomic_fetch_add(&g_rw_refused_op[i], rs.refusals[i]);
    for (unsigned i = 0; i < 16; i++)
        atomic_fetch_add(&g_rw_kept_detail[i], rs.kept_detail[i]);
    if (rs.bad_viewport_known) {
        static atomic_uint viewports;
        if (atomic_fetch_add(&viewports, 1) < 12) /* the first viewports not taken: scale xyzw then translate xyzw */
            fprintf(stderr, "native-world: viewport not taken %d %d %d %d %d %d %d %d\n", rs.bad_viewport[0],
                    rs.bad_viewport[1], rs.bad_viewport[2], rs.bad_viewport[3], rs.bad_viewport[4], rs.bad_viewport[5],
                    rs.bad_viewport[6], rs.bad_viewport[7]);
    }
    if (rs.bad_combine_w1) {
        static atomic_uint combines;
        if (atomic_fetch_add(&combines, 1) < 30) /* the first combiner words not modelled, to read what the game uses */
            fprintf(stderr, "native-world: combiner not modelled 0x%08x 0x%08x\n", rs.bad_combine_w0, rs.bad_combine_w1);
    }
    if (rs.poisoned) {
        atomic_fetch_add(&g_rw_poisoned, 1);
        atomic_fetch_add(&g_rw_poison_op[rs.poison_op & 0xffu], 1);
        static atomic_uint printed;
        if (atomic_fetch_add(&printed, 1) < 20) /* the first words that stopped covering, to read the forms */
            fprintf(stderr, "native-world: covering stopped at op 0x%02x word 0x%08x\n", rs.poison_op, rs.poison_w0);
    }
    if (rs.first_kept_state >= 0x100 && rs.first_kept_state <= 0x102)
        atomic_fetch_add(&g_rw_kept_why[rs.first_kept_state - 0x100], 1);
    if (seen == 1 || seen % 100 == 0) {
        fprintf(stderr,
                "native-world: roots %llu rewritten %llu, draws %llu, triangle commands covered %llu kept %llu, "
                "roots stopped early %llu, first kept for texture %llu shift %llu state %llu\n",
                seen, (unsigned long long)atomic_load(&g_rw_rewritten), (unsigned long long)atomic_load(&g_rw_draws),
                (unsigned long long)atomic_load(&g_rw_covered), (unsigned long long)atomic_load(&g_rw_kept),
                (unsigned long long)atomic_load(&g_rw_poisoned), (unsigned long long)atomic_load(&g_rw_kept_why[0]),
                (unsigned long long)atomic_load(&g_rw_kept_why[1]), (unsigned long long)atomic_load(&g_rw_kept_why[2]));
        fprintf(stderr, "native-world: ops that stopped covering:");
        for (unsigned i = 0; i < 256; i++) {
            const unsigned long long c = atomic_load(&g_rw_poison_op[i]);
            if (c)
                fprintf(stderr, " %02x=%llu", i, c);
        }
        fprintf(stderr, "\nnative-world: triangle commands kept by state, by reason 1 texgen 2 combiner 3 no proj 4 no mv "
                        "5 blend colour 6 fog blender 7 vertex state 8 viewport 9 draw store 10 memory 11 no load 12 no hook "
                        "13 texture not decoded 14 vertex not loaded 15 covering stopped:");
        for (unsigned i = 0; i < 16; i++)
            fprintf(stderr, " %u=%llu", i, (unsigned long long)atomic_load(&g_rw_kept_detail[i]));
        fprintf(stderr, "\nnative-world: every command the extractor could not follow:");
        for (unsigned i = 0; i < 256; i++) {
            const unsigned long long c = atomic_load(&g_rw_refused_op[i]);
            if (c)
                fprintf(stderr, " %02x=%llu", i, c);
        }
        fprintf(stderr, "\n");
        fprintf(stderr, "native-world: registry textures %zu materials %zu\n", R_RegistryTextureCount(),
                R_RegistryMaterialCount());
        print_combiners();
        fprintf(stderr, "native-world: ops run by the roots so far:");
        for (unsigned i = 0; i < 256; i++) {
            const unsigned long long c = atomic_load(&g_root_ops[i]);
            if (c)
                fprintf(stderr, " %02x=%llu", i, c);
        }
        fprintf(stderr, "\n");
    }
    return rewritten;
}

__attribute__((constructor)) static void install_root_observer(void) {
    n64c_dl_root_observer = observe_root;
}

/* A text glyph as one native quad under R_COMBINER_GLYPH (the clean sampling and drop shadow of the guest's 2D enhance
 * pass, in the standalone backend's shader). The quad is the guest's texture rectangle: its edges in quarter pixels of the
 * 320 by 240 screen, and the texture span it covers from the guest's step per pixel. */
static uint64_t glyph_submit(const N64cGlyphSubmit *glyph) {
    if (!glyph || !glyph->texels || glyph->width <= 0 || glyph->height <= 0 || glyph->xh <= glyph->xl ||
        glyph->yh <= glyph->yl || glyph->dsdx <= 0 || glyph->dtdy <= 0)
        return 0;
    /* Any width draws: the texels are packed two a byte with no row padding, which is how the image is stored. The guest
     * reads a width that is not a multiple of 16 at an 8 byte row stride (an old N64 quirk, erased here). */
    /* A widescreen picture places the rectangle by the interpreter's own rules, which a quad draw does not carry yet. */
    if (atomic_load(&g_widescreen))
        return 0;
    if ((size_t)glyph->height > SIZE_MAX / 4u / (size_t)glyph->width)
        return 0;
    /* N64C_NATIVE_GLYPH_TRACE=1 names the first 200 glyphs the game hands over: their size and first bytes, for a parity
     * run to read. */
    static int glyph_trace = -1;
    static atomic_uint glyph_traced;
    if (glyph_trace < 0) {
        const char *env = getenv("N64C_NATIVE_GLYPH_TRACE");
        glyph_trace = env && env[0] == '1';
    }
    if (glyph_trace && atomic_fetch_add(&glyph_traced, 1) < 200)
        fprintf(stderr, "native-glyph: %dx%d rect %d %d %d %d step %d %d bytes %02x%02x%02x%02x%02x%02x%02x%02x\n",
                glyph->width, glyph->height, glyph->xl, glyph->yl, glyph->xh, glyph->yh, glyph->dsdx, glyph->dtdy,
                glyph->texels[0], glyph->texels[1], glyph->texels[2], glyph->texels[3], glyph->texels[4],
                glyph->texels[5], glyph->texels[6], glyph->texels[7]);
    uint8_t *rgba = malloc((size_t)glyph->width * (size_t)glyph->height * 4u);
    if (!rgba)
        return 0;
    if (!n64c_glyph_expand_i4(glyph->texels, glyph->width, glyph->height, rgba)) {
        free(rgba);
        return 0;
    }
    const R_TextureHandle texture = R_RegisterTexture((uint32_t)glyph->width, (uint32_t)glyph->height, rgba);
    free(rgba);
    if (texture == R_TEXTURE_NONE)
        return 0;
    R_MaterialDef def = R_MaterialDefault(texture);
    def.state.depth_test = false;
    def.state.depth_write = false;
    def.state.blend_mode = R_BLEND_PREMULTIPLIED;
    def.state.combiner_mode = R_COMBINER_GLYPH;
    def.state.glyph_shadow_strength = n64c_glyph_shadow_strength(glyph->prim, glyph->env, glyph->env_alpha);
    def.state.sampler.wrap_u = R_WRAP_CLAMP;
    def.state.sampler.wrap_v = R_WRAP_CLAMP;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    if (material == R_MATERIAL_NONE)
        return 0;
    R_Quad quad;
    memset(&quad, 0, sizeof quad);
    quad.x = (float)glyph->xl / 4.0f;
    quad.y = (float)glyph->yl / 4.0f;
    quad.width = (float)(glyph->xh - glyph->xl) / 4.0f;
    quad.height = (float)(glyph->yh - glyph->yl) / 4.0f;
    quad.src_x = 0.0f;
    quad.src_y = 0.0f;
    /* The guest steps dsdx / 1024 texels a pixel, so the rectangle covers this many texels. */
    quad.src_width = quad.width * (float)glyph->dsdx / 1024.0f;
    quad.src_height = quad.height * (float)glyph->dtdy / 1024.0f;
    quad.color[0] = (float)glyph->prim[0] / 255.0f;
    quad.color[1] = (float)glyph->prim[1] / 255.0f;
    quad.color[2] = (float)glyph->prim[2] / 255.0f;
    quad.color[3] = (float)glyph->env_alpha / 255.0f;
    /* The rectangle is laid out on the colour image it was drawn on, 480 by 360 for a match and not 320 by 240. */
    const float ref_w = glyph->ref_width > 0 ? (float)glyph->ref_width : (float)N64C_NATIVE_REF_WIDTH;
    const float ref_h = glyph->ref_height > 0 ? (float)glyph->ref_height : (float)N64C_NATIVE_REF_HEIGHT;
    const uint64_t id = n64c_native_render_submit_quads(&quad, 1, material, ref_w, ref_h, NULL);
    if (id != 0) {
        /* A scene that draws text natively is found by this line, so the parity runs can pick it. */
        static atomic_ullong glyphs;
        const unsigned long long count = atomic_fetch_add(&glyphs, 1) + 1;
        if (count == 1 || count % 1000 == 0)
            fprintf(stderr, "native-glyph: glyph draws submitted %llu\n", count);
    }
    return id;
}

__attribute__((constructor)) static void install_glyph_submit(void) {
    n64c_glyph_native_submit = glyph_submit;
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
