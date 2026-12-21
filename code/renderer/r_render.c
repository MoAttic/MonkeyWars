/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "r_render.h"
#include "r_glyph.h"
#include "r_report.h"
#include "r_sky.h"
#include "r_model_capture.h"
#include "renderer/r_texrect.h"
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static pthread_mutex_t g_native_render_lock = PTHREAD_MUTEX_INITIALIZER;
static R_RenderStats g_last_stats;
static bool g_has_stats;

/* The stored mesh and quad draws, in id order. Ids rise by one, so the array is sorted and a lookup is a binary search.
 * It grows by doubling with no fixed size. The head moves past released slots. */
typedef struct {
    uint64_t id;
    R_Draw *draw; /* NULL once freed */
    uint32_t refs;
    bool retired;
} DrawSlot;
static DrawSlot *g_slots;
static size_t g_slot_head, g_slot_end, g_slot_cap;
static uint64_t g_next_draw_id = 1;
static R_ReportCause g_draw_refused;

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
        R_DrawFree(slot->draw);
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

static uint64_t store_draw(R_Draw *owned) {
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
    if (g_slot_end < g_slot_cap && g_next_draw_id != 0) {
        id = g_next_draw_id++;
        g_slots[g_slot_end++] = (DrawSlot){.id = id, .draw = owned};
    }
    pthread_mutex_unlock(&g_native_render_lock);
    if (!id) {
        R_DrawFree(owned);
        R_ReportAdd(&g_draw_refused, "native draw refused: memory for the draw store ran out");
    }
    return id;
}

uint64_t R_RenderSubmitDraw(const R_Draw *draw) {
    R_Draw *owned = R_DrawClone(draw);
    if (!owned) {
        R_ReportAdd(&g_draw_refused, "native draw refused: the draw is not valid");
        return 0;
    }
    return store_draw(owned);
}

uint64_t R_RenderSubmitQuads(const R_Quad *quads, size_t count, R_MaterialHandle material,
                                         float ref_width, float ref_height, const R_Scissor *scissor) {
    R_Draw *owned = R_DrawFromQuads(quads, count, material, ref_width, ref_height, scissor);
    if (!owned) {
        R_ReportAdd(&g_draw_refused, "native draw refused: the quads are not valid");
        return 0;
    }
    return store_draw(owned);
}

uint64_t R_RenderSubmitGradient(float left, float top, float right, float bottom, const uint8_t rgba[4][4],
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
    R_Draw draw;
    R_DrawInit(&draw);
    draw.vertices = vertices;
    draw.vertex_count = 4;
    draw.indices = indices;
    draw.index_count = 6;
    draw.material = material;
    draw.ref_width = ref_width;
    draw.ref_height = ref_height;
    return R_RenderSubmitDraw(&draw);
}

uint64_t R_RenderNextDrawId(void) {
    pthread_mutex_lock(&g_native_render_lock);
    const uint64_t id = g_next_draw_id;
    pthread_mutex_unlock(&g_native_render_lock);
    return id;
}

void R_RenderReleaseBefore(uint64_t id) {
    pthread_mutex_lock(&g_native_render_lock);
    for (size_t i = g_slot_head; i < g_slot_end && g_slots[i].id < id; ++i)
        if (g_slots[i].draw && !g_slots[i].retired)
            slot_retire(&g_slots[i]);
    slots_drop_front();
    pthread_mutex_unlock(&g_native_render_lock);
}

void R_RenderRelease(uint64_t id) {
    pthread_mutex_lock(&g_native_render_lock);
    DrawSlot *slot = slot_find(id);
    if (slot && slot->draw && !slot->retired)
        slot_retire(slot);
    slots_drop_front();
    pthread_mutex_unlock(&g_native_render_lock);
}

const R_Draw *R_RenderDrawAcquire(uint64_t id) {
    pthread_mutex_lock(&g_native_render_lock);
    DrawSlot *slot = slot_find(id);
    const R_Draw *draw = NULL;
    /* A released draw that a holder still keeps (a stored frame of the interpolation) stays drawable for as long as it is
     * held: its holder took it to draw that frame again, after the list that named it stopped running. */
    if (slot && slot->draw && (!slot->retired || slot->refs)) {
        ++slot->refs;
        draw = slot->draw;
    }
    pthread_mutex_unlock(&g_native_render_lock);
    return draw;
}

void R_RenderDrawPut(uint64_t id) {
    pthread_mutex_lock(&g_native_render_lock);
    DrawSlot *slot = slot_find(id);
    if (slot && slot->refs) {
        --slot->refs;
        if (slot->retired && !slot->refs) {
            R_DrawFree(slot->draw);
            slot->draw = NULL;
            slots_drop_front();
        }
    }
    pthread_mutex_unlock(&g_native_render_lock);
}

size_t R_RenderDrawCount(void) {
    pthread_mutex_lock(&g_native_render_lock);
    size_t count = 0;
    for (size_t i = g_slot_head; i < g_slot_end; ++i)
        count += g_slots[i].draw && !g_slots[i].retired;
    pthread_mutex_unlock(&g_native_render_lock);
    return count;
}

void R_RenderReset(void) {
    pthread_mutex_lock(&g_native_render_lock);
    for (size_t i = g_slot_head; i < g_slot_end; ++i)
        if (g_slots[i].draw && !g_slots[i].retired)
            slot_retire(&g_slots[i]);
    slots_drop_front();
    g_last_stats = (R_RenderStats){0};
    g_has_stats = false;
    pthread_mutex_unlock(&g_native_render_lock);
}

void R_RenderRecordStats(const R_RenderStats *stats) {
    if (!stats)
        return;
    pthread_mutex_lock(&g_native_render_lock);
    g_last_stats = *stats;
    g_has_stats = true;
    pthread_mutex_unlock(&g_native_render_lock);
}

uint64_t R_SkyFanNativeSubmit(const R_SkyFanSubmit *fan) {
    if (!fan || !fan->triangles || !fan->texels)
        return 0;
    if (fan->log2_width < 0 || fan->log2_height < 0 || fan->log2_width > R_SKY_FRAME_MAX_LOG2 ||
        fan->log2_height > R_SKY_FRAME_MAX_LOG2)
        return 0;
    const uint32_t width = 1u << fan->log2_width;
    const uint32_t height = 1u << fan->log2_height;
    uint8_t *rgba = malloc((size_t)width * height * 4u);
    if (!rgba)
        return 0;
    if (!R_SkyDecodeFrame(fan->format, fan->log2_width, fan->log2_height, fan->texels, fan->palette, rgba)) {
        free(rgba);
        return 0;
    }
    const R_TextureHandle texture = R_RegisterTexture(width, height, rgba);
    free(rgba);
    if (texture == R_TEXTURE_NONE)
        return 0;
    R_SkyFanMesh mesh;
    R_SkyFanToMesh(fan->vertices, fan->triangles, width, height, &mesh);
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
    R_Draw draw;
    R_DrawInit(&draw);
    draw.vertices = mesh.vertices;
    draw.vertex_count = mesh.vertex_count;
    draw.indices = mesh.indices;
    draw.index_count = mesh.index_count;
    draw.material = material;
    if (!R_CaptureApplyView(&draw))
        return 0;
    const uint64_t id = R_RenderSubmitDraw(&draw);
    if (id != 0) {
        /* A scene that draws a sky fan is found by this line, so the parity runs can pick it. */
        static atomic_ullong fans;
        const unsigned long long count = atomic_fetch_add(&fans, 1) + 1;
        if (count == 1 || count % 1000 == 0)
            fprintf(stderr, "native-sky: fan draws submitted %llu\n", count);
    }
    return id;
}


/* A lens flare tile as a native texture rectangle. The I4 intensity becomes a grey texture with the intensity in all four
 * channels, which the rectangle's colour (env rgb and env alpha) multiplies: the guest combiner with a black prim. */
static int flare_tile(const R_SkyFlareTile *tile, R_TexRect *out) {
    if (!tile || !tile->pixels || !tile->width || !tile->height || (tile->width & 1u))
        return 0;
    if (tile->right > 0xfffu || tile->bottom > 0xfffu || tile->left > 0xfffu || tile->top > 0xfffu ||
        tile->width > 0x7fffu || tile->height > 0x7fffu)
        return 0;
    if (!out)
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
    const R_TextureHandle texture = R_RegisterTexture(tile->width, tile->height, rgba);
    free(rgba);
    if (texture == R_TEXTURE_NONE)
        return 0;
    R_TexRect rect = {0};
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
    rect.flags = R_RECT_FILTER_LINEAR;
    *out = rect;
    static atomic_ullong tiles;
    const unsigned long long count = atomic_fetch_add(&tiles, 1) + 1;
    if (count == 1 || count % 1000 == 0)
        fprintf(stderr, "native-sky: flare tiles submitted %llu\n", count);
    return 1;
}

__attribute__((constructor)) static void install_sky_flare_tile(void) {
    R_SkyFlareNativeTile = flare_tile;
}

static _Atomic(bool (*)(void *, const void *, R_InterpFactor *)) g_matrix_sample;
static _Atomic(void *) g_matrix_sample_user;

void R_RenderSetMatrixSample(bool (*sample)(void *user, const void *matrix, R_InterpFactor *out),
                                          void *user) {
    atomic_store(&g_matrix_sample_user, user);
    atomic_store(&g_matrix_sample, sample);
}

void *R_RenderMatrixSampleUser(void) {
    return atomic_load(&g_matrix_sample) ? atomic_load(&g_matrix_sample_user) : NULL;
}

bool R_RenderSample(const void *matrix, R_InterpFactor *out) {
    bool (*sample)(void *, const void *, R_InterpFactor *) = atomic_load(&g_matrix_sample);
    return sample && sample(atomic_load(&g_matrix_sample_user), matrix, out);
}

/* Keep the full tile at its fractional pen. Kerning affects only the next pen. */

uint64_t R_GlyphSubmit(const R_Glyph *glyph) {
    if (!glyph || !glyph->texels || glyph->width <= 0 || glyph->height <= 0 || glyph->w <= 0 ||
        glyph->h <= 0 || !isfinite(glyph->ref_width) || !isfinite(glyph->ref_height) ||
        glyph->ref_width <= 0 || glyph->ref_height <= 0 || (size_t)glyph->height > SIZE_MAX / 4u / (size_t)glyph->width)
        return 0;
    uint8_t *rgba = malloc((size_t)glyph->width * (size_t)glyph->height * 4u);
    if (!rgba)
        return 0;
    if (!R_GlyphExpandI4(glyph->texels, glyph->width, glyph->height, rgba)) {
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
    const uint8_t rgb[] = {(uint8_t)(glyph->rgba >> 24u), (uint8_t)(glyph->rgba >> 16u), (uint8_t)(glyph->rgba >> 8u)};
    def.state.glyph_shadow_strength = R_GlyphShadowStrength(rgb, rgb, (uint8_t)glyph->rgba);
    def.state.sampler.wrap_u = R_WRAP_CLAMP;
    def.state.sampler.wrap_v = R_WRAP_CLAMP;
    const R_MaterialHandle material = R_RegisterMaterial(&def);
    if (material == R_MATERIAL_NONE)
        return 0;
    R_Quad quad;
    memset(&quad, 0, sizeof quad);
    float rect[4];
    R_GlyphQuadRect(glyph, rect);
    quad.x = rect[0];
    quad.y = rect[1];
    quad.width = rect[2];
    quad.height = rect[3];
    quad.src_x = 0.0f;
    quad.src_y = 0.0f;
    quad.src_width = (float)glyph->width;
    quad.src_height = (float)glyph->height;
    for (unsigned i = 0; i < 4; ++i)
        quad.color[i] = (float)((glyph->rgba >> (24u - i * 8u)) & 255u) / 255.0f;
    const uint64_t id = R_RenderSubmitQuads(&quad, 1, material, glyph->ref_width, glyph->ref_height, NULL);
    if (id != 0) {
        /* A scene that draws text natively is found by this line, so the parity runs can pick it. */
        static atomic_ullong glyphs;
        const unsigned long long count = atomic_fetch_add(&glyphs, 1) + 1;
        if (count == 1 || count % 1000 == 0)
            (void)fprintf(stderr, "native-glyph: glyph draws submitted %llu\n", count);
    }
    return id;
}

bool R_RenderLastStats(R_RenderStats *out_stats) {
    if (!out_stats)
        return false;
    pthread_mutex_lock(&g_native_render_lock);
    const bool ok = g_has_stats;
    if (ok)
        *out_stats = g_last_stats;
    pthread_mutex_unlock(&g_native_render_lock);
    return ok;
}
