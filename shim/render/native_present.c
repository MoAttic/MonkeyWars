/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_present.h"
#include "native_console.h"
#include "native_list.h"
#include "native_render.h"
#include "native_ui.h"
#include "gfx/n64c_lights.h"
#include "ui/n64c_design.h"
#include "ui/n64c_menu.h"
#include "ui/n64c_menu_layout.h"
#include "ui/n64c_shade.h"

#include <math.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* The placement of an item on the target (native_item_place.h). With none set an item is the 320 by 240 reference
 * scaled to the target. The math behind it is plain float arithmetic over the target size it is handed, so a target of
 * any size, up to 100K a side, places the same layout scaled to it, and nothing in it reads time. */
static _Atomic(N64cItemPlaceFn) g_item_place;

void n64c_native_present_set_place(N64cItemPlaceFn place) { atomic_store(&g_item_place, place); }

/* Rect is in the reference space on entry and in target pixels on return. uv (4 floats, may be NULL) is cut with it. */
static bool place_rect(const N64cListPlace *place, bool fill, float target_w, float target_h, float rect[4],
                       float uv[4]) {
    N64cItemPlaceFn fn = atomic_load(&g_item_place);
    if (fn)
        return fn(place, fill, target_w, target_h, rect, uv);
    /* A fill's edges are in the colour image it was drawn on, every other item's in the 320 by 240 screen. */
    const float sx = target_w / (fill ? n64c_place_fill_ref_width(place) : (float)N64C_NATIVE_REF_WIDTH);
    const float sy = target_h / (fill ? n64c_place_fill_ref_height(place) : (float)N64C_NATIVE_REF_HEIGHT);
    rect[0] *= sx;
    rect[1] *= sy;
    rect[2] *= sx;
    rect[3] *= sy;
    return true;
}

/* True when an untextured quad on a FLOATING_PANEL screen is the cartridge's redundant inner dark panel backing
 * (which would create a double box inside the single Rev 4 amber scanline panel). */
static bool floating_quad_is_inner_backing(const R_NativeDraw *draw, const R_MaterialDef *def) {
    if (!draw || !def || def->texture != R_TEXTURE_NONE || !draw->vertices || draw->vertex_count < 4)
        return false;
    const float to_ref_y = (float)N64C_NATIVE_REF_HEIGHT / draw->ref_height;
    const R_Vertex *v = draw->vertices;
    const float y0 = (1.0f - v[0].position[1]) * 0.5f * draw->ref_height * to_ref_y;
    const float y1 = (1.0f - v[2].position[1]) * 0.5f * draw->ref_height * to_ref_y;
    const float h = fabsf(y1 - y0);
    if (h < 20.0f)
        return false;
    for (size_t k = 0; k < 4; ++k) {
        if (v[k].color[0] > 0.18f || v[k].color[1] > 0.18f || v[k].color[2] > 0.18f)
            return false;
    }
    return true;
}

static bool floating_texrect_is_inner_stripe(const N64cListItem *item, int role) {
    if (role == N64C_MENU_ROLE_GLASS_PANEL)
        return true;
    if (role == N64C_MENU_ROLE_ROCK || item->place.backdrop)
        return false;
    const uint32_t alpha = item->rect.rgba & 0xffu;
    const float w = (float)(item->rect.right - item->rect.left) / 4.0f;
    const float h = (float)(item->rect.bottom - item->rect.top) / 4.0f;
    return alpha < 0xA0u && w >= 60.0f && h > 0.0f && h <= 14.0f;
}

/* Computes the tight foreground content bounding box in reference space for FLOATING_PANEL screens so one single
 * Rev 4 amber scanline panel hugs the menu text cleanly across all 5 aspects (including 9:32 portrait safe width). */
static void floating_fit_content(N64cMenuLayout *layout, const N64cList *list) {
    if (!layout || !layout->active || layout->screen_kind != N64C_SCREEN_CONTAINER_FLOATING_PANEL || !list)
        return;
    float box[4] = {(float)N64C_NATIVE_REF_WIDTH, (float)N64C_NATIVE_REF_HEIGHT, 0.0f, 0.0f};
    bool any = false;
    for (size_t i = 0; i < list->count; ++i) {
        const N64cListItem *it = &list->items[i];
        if (it->kind == N64C_LIST_DRAW) {
            const R_NativeDraw *d = n64c_native_render_draw_acquire(it->draw);
            if (!d)
                continue;
            R_MaterialDef def;
            const bool is_quad = !d->use_guest_matrices && !d->lit && !d->scissor.enabled && !d->viewport.enabled &&
                                 d->ref_width > 0.0f && d->ref_height > 0.0f && d->vertices && d->indices &&
                                 d->vertex_count > 0 && d->vertex_count % 4 == 0 &&
                                 d->index_count == d->vertex_count / 4 * 6 &&
                                 R_MaterialFromHandle(d->material, &def) && !def.state.depth_test;
            if (is_quad && !floating_quad_is_inner_backing(d, &def)) {
                const float sx = (float)N64C_NATIVE_REF_WIDTH / d->ref_width;
                const float sy = (float)N64C_NATIVE_REF_HEIGHT / d->ref_height;
                for (size_t q = 0; q < d->vertex_count / 4; ++q) {
                    const R_Vertex *v = &d->vertices[q * 4];
                    const float x0 = (v[0].position[0] + 1.0f) * 0.5f * d->ref_width * sx;
                    const float y0 = (1.0f - v[0].position[1]) * 0.5f * d->ref_height * sy;
                    const float x1 = (v[2].position[0] + 1.0f) * 0.5f * d->ref_width * sx;
                    const float y1 = (1.0f - v[2].position[1]) * 0.5f * d->ref_height * sy;
                    if (x1 > x0 && y1 > y0) {
                        if (x0 < box[0]) box[0] = x0;
                        if (y0 < box[1]) box[1] = y0;
                        if (x1 > box[2]) box[2] = x1;
                        if (y1 > box[3]) box[3] = y1;
                        any = true;
                    }
                }
            }
            n64c_native_render_draw_put(it->draw);
        } else if (it->kind == N64C_LIST_TEXRECT) {
            const int role = (int)n64c_dl_texrect_role(it->rect.flags);
            if (role == N64C_MENU_ROLE_ROCK || it->place.backdrop || floating_texrect_is_inner_stripe(it, role))
                continue;
            const float x0 = (float)it->rect.left / 4.0f;
            const float y0 = (float)it->rect.top / 4.0f;
            const float x1 = (float)it->rect.right / 4.0f;
            const float y1 = (float)it->rect.bottom / 4.0f;
            if (x1 > x0 && y1 > y0) {
                if (x0 < box[0]) box[0] = x0;
                if (y0 < box[1]) box[1] = y0;
                if (x1 > box[2]) box[2] = x1;
                if (y1 > box[3]) box[3] = y1;
                any = true;
            }
        }
    }
    if (any)
        n64c_menu_layout_fit_floating_content(layout, box, (float)N64C_NATIVE_REF_WIDTH, (float)N64C_NATIVE_REF_HEIGHT);
}

/* Places the quads of a 2D draw (the glyphs and the quads of R_NativeDrawFromQuads: four vertices a quad, top left, top
 * right, bottom right, bottom left, no depth, in the design space of the draw). Returns an owned copy laid out in target
 * pixels, or NULL when the draw is not such a quad draw or nothing of it is left. */
static R_NativeDraw *place_quad_draw(const R_NativeDraw *draw, const N64cListPlace *place, const N64cMenuLayout *menu_layout,
                                     float target_w, float target_h) {
    R_MaterialDef def;
    const bool use_container = menu_layout && menu_layout->active;
    if ((!use_container && !atomic_load(&g_item_place)) || draw->use_guest_matrices || draw->lit || draw->scissor.enabled ||
        draw->viewport.enabled || draw->ref_width <= 0.0f ||
        draw->ref_height <= 0.0f || !draw->vertices || !draw->indices || draw->vertex_count == 0 ||
        draw->vertex_count % 4 != 0 || draw->index_count != draw->vertex_count / 4 * 6 ||
        !R_MaterialFromHandle(draw->material, &def) || def.state.depth_test)
        return NULL;
    if (use_container && menu_layout->screen_kind == N64C_SCREEN_CONTAINER_FLOATING_PANEL &&
        floating_quad_is_inner_backing(draw, &def)) {
        R_NativeDraw *empty = R_NativeDrawClone(draw);
        if (empty) {
            R_Vertex *ev = (R_Vertex *)empty->vertices;
            for (size_t k = 0; k < empty->vertex_count; ++k)
                ev[k].position[0] = ev[k].position[1] = 0.0f;
        }
        return empty;
    }
    R_NativeDraw *copy = R_NativeDrawClone(draw);
    if (!copy)
        return NULL;
    R_Vertex *vertices = (R_Vertex *)copy->vertices; /* the clone owns them */
    bool placed_any = false;
    for (size_t q = 0; q < copy->vertex_count / 4; ++q) {
        R_Vertex *v = &vertices[q * 4];
        float rect[4] = {(v[0].position[0] + 1.0f) * 0.5f * draw->ref_width,
                         (1.0f - v[0].position[1]) * 0.5f * draw->ref_height,
                         (v[2].position[0] + 1.0f) * 0.5f * draw->ref_width,
                         (1.0f - v[2].position[1]) * 0.5f * draw->ref_height};
        /* The design space of the draw is the reference of the rectangle. */
        const float to_ref_x = (float)N64C_NATIVE_REF_WIDTH / draw->ref_width;
        const float to_ref_y = (float)N64C_NATIVE_REF_HEIGHT / draw->ref_height;
        rect[0] *= to_ref_x;
        rect[2] *= to_ref_x;
        rect[1] *= to_ref_y;
        rect[3] *= to_ref_y;
        float uv[4] = {v[0].uv[0], v[0].uv[1], v[2].uv[0], v[2].uv[1]};
        const bool ok = use_container
                            ? n64c_menu_layout_place_2d(menu_layout, N64C_MENU_ROLE_NONE, false,
                                                        (float)N64C_NATIVE_REF_WIDTH, (float)N64C_NATIVE_REF_HEIGHT,
                                                        rect, uv)
                            : place_rect(place, false, target_w, target_h, rect, uv);
        if (!ok) {
            /* Nothing of the quad is left: collapse it so it draws nothing. */
            for (int k = 0; k < 4; ++k)
                v[k].position[0] = v[k].position[1] = 0.0f;
            continue;
        }
        placed_any = true;
        const float x0 = 2.0f * rect[0] / target_w - 1.0f, x1 = 2.0f * rect[2] / target_w - 1.0f;
        const float y0 = 1.0f - 2.0f * rect[1] / target_h, y1 = 1.0f - 2.0f * rect[3] / target_h;
        const float px[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
        const float tex[4][2] = {{uv[0], uv[1]}, {uv[2], uv[1]}, {uv[2], uv[3]}, {uv[0], uv[3]}};
        for (int k = 0; k < 4; ++k) {
            v[k].position[0] = px[k][0];
            v[k].position[1] = px[k][1];
            v[k].uv[0] = tex[k][0];
            v[k].uv[1] = tex[k][1];
        }
    }
    if (!placed_any) {
        R_NativeDrawFree(copy);
        return NULL;
    }
    copy->ref_width = target_w;
    copy->ref_height = target_h;
    return copy;
}

/* Cached Rev 4 procedural shader materials (rebuilt only on registry clear or glass height change: O(1) textures). */
typedef struct {
    uint64_t epoch;
    R_MaterialHandle backdrop;
    R_MaterialHandle scan_mul;
    R_MaterialHandle amber_add;
    R_MaterialHandle sheen;
    R_MaterialHandle medallion;
    int scan_glass_h;
} MenuShadeCache;

struct N64cNativePresent {
    N64cPresentBackend backend;
    R_NativeBuild build;
    R_MaterialHandle flat; /* the untextured material of the fills */
    MenuShadeCache shade;
    N64cPresentDrawFilter filter;
    void *filter_user;
    N64cNativeConsole *console; /* the drop down console, drawn over every frame (native_console.h) */
};

static double wall_seconds(void) {
    struct timespec ts;
    if (timespec_get(&ts, TIME_UTC) == TIME_UTC)
        return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
    return 0.0;
}

static R_MaterialHandle register_procedural_material(uint32_t w, uint32_t h, const uint8_t *rgba, R_BlendMode blend,
                                                     R_Wrap wrap) {
    const R_TextureHandle tex = R_RegisterTexture(w, h, rgba);
    if (tex == R_TEXTURE_NONE)
        return R_MATERIAL_NONE;
    R_MaterialDef def = R_MaterialDefault(tex);
    def.state.depth_test = false;
    def.state.depth_write = false;
    def.state.blend_mode = blend;
    def.state.sampler.wrap_u = wrap;
    def.state.sampler.wrap_v = wrap;
    def.state.sampler.filter = R_FILTER_LINEAR;
    return R_RegisterMaterial(&def);
}

static void menu_shade_sync(MenuShadeCache *cache, double glass_h) {
    const uint64_t epoch = R_RegistryEpoch();
    if (cache->epoch != epoch) {
        memset(cache, 0, sizeof *cache);
        cache->epoch = epoch;
        cache->backdrop = cache->scan_mul = cache->amber_add = cache->sheen = cache->medallion = R_MATERIAL_NONE;
    }
    if (cache->backdrop == R_MATERIAL_NONE) {
        enum { kBg = 128 };
        uint8_t *buf = malloc((size_t)kBg * kBg * 4u);
        if (buf) {
            n64c_menu_layout_backdrop_rgba(buf, kBg, kBg);
            cache->backdrop = register_procedural_material(kBg, kBg, buf, R_BLEND_NONE, R_WRAP_CLAMP);
            free(buf);
        }
    }
    if (cache->sheen == R_MATERIAL_NONE) {
        enum { kSh = 64 };
        uint8_t *buf = malloc((size_t)kSh * kSh * 4u);
        if (buf) {
            n64c_menu_layout_sheen_rgba(buf, kSh, kSh, 0.5);
            cache->sheen = register_procedural_material(kSh, kSh, buf, R_BLEND_ADDITIVE, R_WRAP_CLAMP);
            free(buf);
        }
    }
    if (cache->medallion == R_MATERIAL_NONE) {
        enum { kMed = 64 };
        uint8_t *buf = malloc((size_t)kMed * kMed * 4u);
        if (buf) {
            n64c_menu_layout_medallion_rgba(buf, kMed);
            cache->medallion = register_procedural_material(kMed, kMed, buf, R_BLEND_ADDITIVE, R_WRAP_CLAMP);
            free(buf);
        }
    }
    const int bucket_h = glass_h > 1.0 ? (int)lround(glass_h) : 0;
    if (bucket_h > 0 && (cache->scan_mul == R_MATERIAL_NONE || cache->amber_add == R_MATERIAL_NONE ||
                         abs(cache->scan_glass_h - bucket_h) > 8)) {
        const int tex_h = bucket_h < 64 ? 64 : (bucket_h > 1024 ? 1024 : bucket_h);
        uint8_t *mul_buf = malloc((size_t)tex_h * 4u);
        if (mul_buf) {
            n64c_menu_layout_scan_mul_rgba(mul_buf, tex_h, (double)bucket_h);
            cache->scan_mul = register_procedural_material(1, (uint32_t)tex_h, mul_buf, R_BLEND_MULTIPLY, R_WRAP_CLAMP);
            free(mul_buf);
        }
        enum { kAmberW = 32 };
        uint8_t *add_buf = malloc((size_t)kAmberW * (size_t)tex_h * 4u);
        if (add_buf) {
            n64c_menu_layout_amber_add_rgba(add_buf, kAmberW, tex_h, (double)bucket_h);
            cache->amber_add =
                register_procedural_material(kAmberW, (uint32_t)tex_h, add_buf, R_BLEND_ADDITIVE, R_WRAP_CLAMP);
            free(add_buf);
        }
        cache->scan_glass_h = bucket_h;
    }
}

static R_MaterialHandle ensure_flat_material(N64cNativePresent *present) {
    if (present->flat == R_MATERIAL_NONE) {
        R_MaterialDef def = R_MaterialDefault(R_TEXTURE_NONE);
        def.state.depth_test = false;
        def.state.depth_write = false;
        def.state.blend_mode = R_BLEND_ALPHA;
        present->flat = R_RegisterMaterial(&def);
    }
    return present->flat;
}

static R_NativeDraw *make_rect_quad(R_MaterialHandle material, float x0, float y0, float x1, float y1, float u0,
                                    float v0, float u1, float v1, const float color[4], float target_w, float target_h) {
    if (material == R_MATERIAL_NONE || !(x1 > x0) || !(y1 > y0))
        return NULL;
    R_MaterialDef def;
    if (!R_MaterialFromHandle(material, &def))
        return NULL;
    const R_Texture *tex = def.texture == R_TEXTURE_NONE ? NULL : R_TextureFromHandle(def.texture);
    const float tw = tex ? (float)tex->width : 1.0f;
    const float th = tex ? (float)tex->height : 1.0f;
    R_Quad q;
    memset(&q, 0, sizeof q);
    q.x = x0;
    q.y = y0;
    q.width = n64c_place_span(x0, x1);
    q.height = n64c_place_span(y0, y1);
    q.src_x = u0 * tw;
    q.src_y = v0 * th;
    q.src_width = (u1 - u0) * tw;
    q.src_height = (v1 - v0) * th;
    memcpy(q.color, color, sizeof q.color);
    return R_NativeDrawFromQuads(&q, 1, material, target_w, target_h, NULL);
}

void n64c_native_present_set_filter(N64cNativePresent *present, N64cPresentDrawFilter filter, void *user) {
    if (!present)
        return;
    present->filter = filter;
    present->filter_user = user;
}

N64cNativePresent *n64c_native_present_open(const N64cPresentBackend *backend) {
    if (!backend || !backend->render || !backend->update_resources)
        return NULL;
    N64cNativePresent *present = calloc(1, sizeof *present);
    if (!present)
        return NULL;
    present->backend = *backend;
    present->flat = R_MATERIAL_NONE;
    present->shade.epoch = UINT64_MAX;
    present->shade.backdrop = R_MATERIAL_NONE;
    present->shade.scan_mul = R_MATERIAL_NONE;
    present->shade.amber_add = R_MATERIAL_NONE;
    present->shade.sheen = R_MATERIAL_NONE;
    present->shade.medallion = R_MATERIAL_NONE;
    return present;
}

void n64c_native_present_close(N64cNativePresent *present) {
    if (!present)
        return;
    R_NativeBuildRelease(&present->build);
    n64c_native_console_close(present->console);
    free(present);
}

/* Whether the area (x, y, width, height) reaches every edge of a ref_w by ref_h space, give or take a few pixels. */
static bool area_covers_ref(float x, float y, float width, float height, float ref_w, float ref_h) {
    const float slack = 4.0f;
    return x <= slack && y <= slack && x + width >= ref_w - slack && y + height >= ref_h - slack;
}

bool n64c_native_present_is_preview(const R_NativeDraw *draw, const N64cListPlace *place) {
    if (!draw || !place || draw->vertex_count == 0 || !(draw->viewport.enabled || draw->scissor.enabled) ||
        place->panel_slot >= 0 || place->panel_known)
        return false;
    if (!(draw->ref_width > 0.0f && draw->ref_height > 0.0f))
        return true; /* in surface pixels: there is no whole to compare with, so a clipped draw is a preview */
    /* The world of a one player match is drawn through the whole view, so a viewport and a scissor that reach every edge
     * make it no preview. A menu preview is clipped to its bay by one of them. */
    const bool viewport_whole = !draw->viewport.enabled || area_covers_ref(draw->viewport.x, draw->viewport.y,
                                                                           draw->viewport.width, draw->viewport.height,
                                                                           draw->ref_width, draw->ref_height);
    const bool scissor_whole = !draw->scissor.enabled || area_covers_ref((float)draw->scissor.x, (float)draw->scissor.y,
                                                                         (float)draw->scissor.width,
                                                                         (float)draw->scissor.height, draw->ref_width,
                                                                         draw->ref_height);
    return !(viewport_whole && scissor_whole);
}

bool n64c_native_present_covers_target(const float rect[4], float target_w, float target_h) {
    return rect[0] <= 0.5f && rect[1] <= 0.5f && rect[2] >= target_w - 0.5f && rect[3] >= target_h - 0.5f;
}

bool n64c_native_present_previews_after_backdrop(const R_NativeDraw **draws, size_t count, size_t backdrop_end) {
    if (!draws || backdrop_end == 0 || backdrop_end > count)
        return true;
    size_t previews = 0;
    for (size_t i = 0; i < backdrop_end; ++i)
        previews += draws[i]->fit_frame;
    if (previews == 0)
        return true;
    const R_NativeDraw **moved = malloc(backdrop_end * sizeof *moved);
    if (!moved)
        return false;
    size_t kept = 0, at = 0;
    for (size_t i = 0; i < backdrop_end; ++i) {
        if (draws[i]->fit_frame)
            moved[backdrop_end - previews + at++] = draws[i];
        else
            moved[kept++] = draws[i];
    }
    memcpy(draws, moved, backdrop_end * sizeof *moved);
    free(moved);
    return true;
}

/* The draws of one frame: owned ones (made here from fills and rectangles) and borrowed ones (stored draws held for the
 * frame and put back when it is drawn). */
typedef struct {
    const R_NativeDraw **draws;
    size_t count, capacity;
    R_NativeDraw **owned;
    size_t owned_count, owned_capacity;
    uint64_t *held;
    size_t held_count, held_capacity;
} FrameDraws;

static bool grow(void **array, size_t *capacity, size_t count, size_t element) {
    if (count < *capacity)
        return true;
    const size_t grown = *capacity ? *capacity * 2 : 64;
    if (grown < *capacity || grown > SIZE_MAX / element)
        return false;
    void *bigger = realloc(*array, grown * element);
    if (!bigger)
        return false;
    *array = bigger;
    *capacity = grown;
    return true;
}

static bool add_draw(FrameDraws *f, const R_NativeDraw *draw) {
    if (!grow((void **)&f->draws, &f->capacity, f->count, sizeof *f->draws))
        return false;
    f->draws[f->count++] = draw;
    return true;
}

static bool add_owned(FrameDraws *f, R_NativeDraw *draw) {
    if (!grow((void **)&f->owned, &f->owned_capacity, f->owned_count, sizeof *f->owned)) {
        R_NativeDrawFree(draw);
        return false;
    }
    f->owned[f->owned_count++] = draw;
    return add_draw(f, draw);
}

/* A stored draw the frame holds until it is drawn. False (the caller puts it back) when memory ran out. */
static bool add_held(FrameDraws *f, uint64_t id, const R_NativeDraw *draw) {
    if (!grow((void **)&f->held, &f->held_capacity, f->held_count, sizeof *f->held) || !add_draw(f, draw))
        return false;
    f->held[f->held_count++] = id;
    return true;
}

/* The frame's dynamic lights as the lit native draws read them, packed as the interpreter packs them: the world lights in
 * their order and the viewmodel lights after them, so a pass that is not the weapon pass takes the first
 * world_light_count. A frame with no lights, or with lighting off, is an empty set: lit draws still draw, shaded by their
 * own vertex lighting. Pure data from the frame's light sidecar, so frame rate and resolution never enter. */
typedef struct {
    R_LightSet set;
    R_PointLight lights[N64C_MAX_DYNAMIC_LIGHTS];
    R_ShadowCaster casters[N64C_MAX_SHADOW_CASTERS];
} FrameLights;

static void frame_lights_fill(FrameLights *out) {
    N64cLightFrame lf;
    memset(out, 0, sizeof *out);
    memset(&lf, 0, sizeof lf);
    n64c_lights_snapshot(&lf);
    size_t at = 0, world = 0;
    if (lf.enabled && lf.count > 0) {
        const size_t count = lf.count < N64C_MAX_DYNAMIC_LIGHTS ? (size_t)lf.count : (size_t)N64C_MAX_DYNAMIC_LIGHTS;
        for (int pass = 0; pass < 2; ++pass) {
            for (size_t i = 0; i < count; ++i) {
                const N64cDynamicLight *light = &lf.lights[i];
                if (((light->flags & N64C_LIGHT_VIEWMODEL) != 0) != (pass == 1))
                    continue;
                R_PointLight *p = &out->lights[at++];
                memcpy(p->position, light->pos, sizeof p->position);
                p->inv_radius = 1.0f / (light->radius > 1.0f ? light->radius : 1.0f);
                memcpy(p->color, light->color, sizeof p->color);
                p->intensity = light->intensity;
                p->falloff = light->falloff > 0.0f ? light->falloff : N64C_LIGHT_FALLOFF_DEFAULT;
                /* 1 casts a shadow, plus 2 for a gun flash (a viewmodel light of the muzzle kind). */
                p->shadow = ((light->flags & N64C_LIGHT_SHADOW) ? 1.0f : 0.0f) +
                            ((light->flags & (N64C_LIGHT_VIEWMODEL | N64C_LIGHT_MUZZLE)) ==
                                     (N64C_LIGHT_VIEWMODEL | N64C_LIGHT_MUZZLE)
                                 ? 2.0f
                                 : 0.0f);
                p->wrap = light->wrap;
                p->spec_scale = light->spec_scale;
            }
            if (pass == 0)
                world = at;
        }
    }
    out->set.lights = out->lights;
    out->set.light_count = at;
    out->set.world_light_count = world;
    size_t casters = 0;
    if (lf.enabled && lf.caster_count > 0) {
        casters = lf.caster_count < N64C_MAX_SHADOW_CASTERS ? (size_t)lf.caster_count : (size_t)N64C_MAX_SHADOW_CASTERS;
        for (size_t i = 0; i < casters; ++i) {
            memcpy(out->casters[i].position, lf.casters[i].pos, sizeof out->casters[i].position);
            out->casters[i].radius = lf.casters[i].radius;
        }
    }
    out->set.casters = out->casters;
    out->set.caster_count = casters;
    memcpy(out->set.camera, lf.camera_pos, sizeof out->set.camera);
}

static void release_frame(FrameDraws *f) {
    for (size_t i = 0; i < f->held_count; ++i)
        n64c_native_render_draw_put(f->held[i]);
    for (size_t i = 0; i < f->owned_count; ++i)
        R_NativeDrawFree(f->owned[i]);
    free((void *)f->draws);
    free(f->owned);
    free(f->held);
    memset(f, 0, sizeof *f);
}

bool n64c_native_present_frame(N64cNativePresent *present, const uintptr_t *root, uint32_t target_width,
                               uint32_t target_height, const float clear[4], N64cPresentStats *stats) {
    N64cList list;
    memset(&list, 0, sizeof list);
    const bool walked = n64c_native_list_walk(root, &list);
    if (!walked && stats)
        memset(stats, 0, sizeof *stats);
    const bool drawn = n64c_native_present_list(present, &list, walked, target_width, target_height, clear, stats);
    n64c_native_list_free(&list);
    return drawn;
}

static bool console_sink(void *user, R_NativeDraw *draw) { return add_owned(user, draw); }

static bool emit_obsidian_backdrop(N64cNativePresent *present, FrameDraws *frame, float target_w, float target_h,
                                   bool *emitted) {
    if (*emitted || present->shade.backdrop == R_MATERIAL_NONE)
        return true;
    static const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    R_NativeDraw *bg =
        make_rect_quad(present->shade.backdrop, 0.0f, 0.0f, target_w, target_h, 0.0f, 0.0f, 1.0f, 1.0f, white, target_w, target_h);
    if (!bg)
        return false;
    *emitted = true;
    return add_owned(frame, bg);
}

static bool emit_glass_fx(N64cNativePresent *present, FrameDraws *frame, const N64cMenuLayout *layout, bool *emitted) {
    if (*emitted)
        return true;
    *emitted = true;
    const float *g = layout->glass;
    const float tw = layout->target_w, th = layout->target_h;
    static const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    if (present->shade.scan_mul != R_MATERIAL_NONE) {
        R_NativeDraw *mul = make_rect_quad(present->shade.scan_mul, g[0], g[1], g[2], g[3], 0.0f, 0.0f, 1.0f, 1.0f,
                                           white, tw, th);
        if (!mul || !add_owned(frame, mul))
            return false;
    }
    if (present->shade.amber_add != R_MATERIAL_NONE) {
        R_NativeDraw *add = make_rect_quad(present->shade.amber_add, g[0], g[1], g[2], g[3], 0.0f, 0.0f, 1.0f, 1.0f,
                                           white, tw, th);
        if (!add || !add_owned(frame, add))
            return false;
    }
    if (layout->screen_kind == N64C_SCREEN_CONTAINER_FLOATING_PANEL) {
        const R_MaterialHandle flat = ensure_flat_material(present);
        if (flat != R_MATERIAL_NONE) {
            const float bw = (tw < th ? tw : th) * 0.0025f;
            const float b = bw < 1.5f ? 1.5f : bw;
            static const float bezel[4] = {0.46f, 0.33f, 0.14f, 0.65f};
            const float edges[4][4] = {
                {g[0], g[1], g[2], g[1] + b},
                {g[0], g[3] - b, g[2], g[3]},
                {g[0], g[1] + b, g[0] + b, g[3] - b},
                {g[2] - b, g[1] + b, g[2], g[3] - b},
            };
            for (int e = 0; e < 4; ++e) {
                R_NativeDraw *line = make_rect_quad(flat, edges[e][0], edges[e][1], edges[e][2], edges[e][3],
                                                    0.0f, 0.0f, 1.0f, 1.0f, bezel, tw, th);
                if (line && !add_owned(frame, line))
                    return false;
            }
        }
    }
    return true;
}

static bool emit_rail_fx(N64cNativePresent *present, FrameDraws *frame, const N64cMenuLayout *layout) {
    if (layout->screen_kind != N64C_SCREEN_CONTAINER_SPLIT_RAIL &&
        layout->screen_kind != N64C_SCREEN_CONTAINER_THREE_COLUMN)
        return true;
    const float tw = layout->target_w, th = layout->target_h;
    const double t_sec = wall_seconds();
    const float pulse = (float)n64c_shade_pulse(t_sec);
    if (layout->container.portrait) {
        const float *bar = layout->medallion_bar;
        if (bar[2] > bar[0] && bar[3] > bar[1]) {
            bool drew_rom_bar = false;
            const uint32_t bar_tex_id = n64c_native_ui_medallion_bar_texture();
            R_Texture bar_tex;
            if (bar_tex_id != 0 && n64c_native_texture_get(bar_tex_id, &bar_tex)) {
                const R_TextureHandle h = R_RegisterTexture(bar_tex.width, bar_tex.height, bar_tex.rgba8);
                if (h != R_TEXTURE_NONE) {
                    R_MaterialDef def = R_MaterialDefault(h);
                    def.state.depth_test = false;
                    def.state.depth_write = false;
                    def.state.blend_mode = R_BLEND_ALPHA;
                    def.state.sampler.wrap_u = def.state.sampler.wrap_v = R_WRAP_CLAMP;
                    def.state.sampler.filter = R_FILTER_LINEAR;
                    const R_MaterialHandle mat = R_RegisterMaterial(&def);
                    static const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
                    R_NativeDraw *img = make_rect_quad(mat, bar[0], bar[1], bar[2], bar[3], 0.0f, 0.0f, 1.0f, 1.0f,
                                                       white, tw, th);
                    if (img) {
                        if (!add_owned(frame, img))
                            return false;
                        drew_rom_bar = true;
                    }
                }
            }
            if (!drew_rom_bar) {
                const R_MaterialHandle flat = ensure_flat_material(present);
                if (flat != R_MATERIAL_NONE) {
                    static const float steel[4] = {0.11f, 0.12f, 0.14f, 0.96f};
                    R_NativeDraw *body = make_rect_quad(flat, bar[0], bar[1], bar[2], bar[3], 0.0f, 0.0f, 1.0f, 1.0f,
                                                        steel, tw, th);
                    if (body && !add_owned(frame, body))
                        return false;
                }
            }
            if (present->shade.medallion != R_MATERIAL_NONE) {
                const float r = (bar[3] - bar[1]) * 0.42f;
                const float cx = drew_rom_bar ? (bar[0] + (bar[2] - bar[0]) * N64C_DESIGN_BAR_SOCKET_X)
                                              : (bar[0] + bar[2]) * 0.5f;
                const float cy = (bar[1] + bar[3]) * 0.5f;
                const float glow[4] = {pulse * 0.50f, pulse * 0.50f, pulse * 0.50f, 1.0f};
                R_NativeDraw *med = make_rect_quad(present->shade.medallion, cx - r, cy - r, cx + r, cy + r,
                                                   0.0f, 0.0f, 1.0f, 1.0f, glow, tw, th);
                if (med && !add_owned(frame, med))
                    return false;
            }
        }
        return true;
    }
    /* Landscape: infinite-Hz diagonal brushed gunmetal sheen and breathing medallion pulse. */
    const float phase = (float)(fmod(t_sec * 0.18, 1.6) - 0.3);
    const float sheen_color[4] = {0.32f, 0.34f, 0.38f, 1.0f};
    if (present->shade.sheen != R_MATERIAL_NONE) {
        const float *rails[2] = {layout->left_rail,
                                 layout->screen_kind == N64C_SCREEN_CONTAINER_THREE_COLUMN ? layout->right_rail : NULL};
        for (int i = 0; i < 2; ++i) {
            const float *r = rails[i];
            if (!r || !(r[2] > r[0] && r[3] > r[1]))
                continue;
            R_NativeDraw *sh = make_rect_quad(present->shade.sheen, r[0], r[1], r[2], r[3], -phase, -phase * 0.5f,
                                              1.0f - phase, 1.0f - phase * 0.5f, sheen_color, tw, th);
            if (sh && !add_owned(frame, sh))
                return false;
        }
    }
    if (present->shade.medallion != R_MATERIAL_NONE) {
        const N64cContainerMedallion meds[2] = {layout->container.medallion, layout->container.right_medallion};
        const float glow[4] = {pulse * 0.42f, pulse * 0.42f, pulse * 0.42f, 1.0f};
        for (int i = 0; i < 2; ++i) {
            if (!(meds[i].r > 0.0))
                continue;
            const float cx = (float)(meds[i].cx * tw);
            const float cy = (float)(meds[i].cy * th);
            const float rr = (float)(meds[i].r * tw) * 1.45f;
            R_NativeDraw *mg = make_rect_quad(present->shade.medallion, cx - rr, cy - rr, cx + rr, cy + rr,
                                              0.0f, 0.0f, 1.0f, 1.0f, glow, tw, th);
            if (mg && !add_owned(frame, mg))
                return false;
        }
    }
    return true;
}

static bool preview_apply_container_box(R_NativeDraw *draw, const N64cMenuLayout *layout) {
    if (!draw || !layout || !layout->active || !(draw->ref_width > 0.0f) || !(draw->ref_height > 0.0f))
        return false;
    float clip[4];
    if (draw->scissor.enabled && draw->scissor.width > 0 && draw->scissor.height > 0) {
        clip[0] = (float)draw->scissor.x;
        clip[1] = (float)draw->scissor.y;
        clip[2] = (float)draw->scissor.width;
        clip[3] = (float)draw->scissor.height;
    } else if (draw->viewport.enabled && draw->viewport.width > 0.0f && draw->viewport.height > 0.0f) {
        clip[0] = draw->viewport.x;
        clip[1] = draw->viewport.y;
        clip[2] = draw->viewport.width;
        clip[3] = draw->viewport.height;
    } else {
        return false;
    }
    float fb[4];
    if (!n64c_menu_layout_preview_frame_box(layout, draw->ref_width, draw->ref_height, clip, fb))
        return false;
    draw->has_frame_box = true;
    memcpy(draw->frame_box, fb, sizeof fb);
    return true;
}

bool n64c_native_present_list(N64cNativePresent *present, const N64cList *list_in, bool list_ok, uint32_t target_width,
                              uint32_t target_height, const float clear[4], N64cPresentStats *stats) {
    N64cPresentStats none;
    if (!stats)
        stats = &none;
    memset(stats, 0, sizeof *stats);
    if (!present || !list_in || !target_width || !target_height)
        return false;
    /* The registry may have been cleared since the last frame, so the fill material is looked up again (it is shared by
     * content, so this costs one lookup). */
    present->flat = R_MATERIAL_NONE;
    N64cMenuLayout menu_layout;
    const bool use_container = n64c_menu_layout_solve(&menu_layout, n64c_menu_container_kind(),
                                                      (float)target_width, (float)target_height);
    if (use_container && menu_layout.screen_kind == N64C_SCREEN_CONTAINER_FLOATING_PANEL)
        floating_fit_content(&menu_layout, list_in);
    if (use_container)
        menu_shade_sync(&present->shade, (double)(menu_layout.glass[3] - menu_layout.glass[1]));
    const N64cList list = *list_in; /* a view of the caller's items: they are not freed here */
    FrameDraws frame;
    memset(&frame, 0, sizeof frame);
    bool ok = list_ok;
    bool emitted_obsidian = false;
    bool emitted_glass_fx = false;
    size_t backdrop_end = 0; /* the draws up to and including the first rectangle that covers the whole target or glass */
    stats->items = list.count;
    stats->foreign = list.foreign;
    for (size_t i = 0; ok && i < list.count; ++i) {
        const N64cListItem *item = &list.items[i];
        if (item->kind == N64C_LIST_DRAW) {
            const R_NativeDraw *draw = n64c_native_render_draw_acquire(item->draw);
            if (!draw) {
                stats->skipped_missing++;
                continue;
            }
            /* The sky fan needs the guest's own matrices, which the pass builder refuses, so it waits for its own
             * extraction. A lit draw reads the frame's lights, which are set before the passes are built. */
            if (draw->use_guest_matrices) {
                n64c_native_render_draw_put(item->draw);
                stats->skipped_unsupported++;
                continue;
            }
            /* A 2D quad draw (a glyph) lands where the Container layout or HUD/panel/zoom spans put it. */
            R_NativeDraw *placed = place_quad_draw(draw, &item->place, use_container ? &menu_layout : NULL,
                                                   (float)target_width, (float)target_height);
            if (placed) {
                if (use_container && !emitted_obsidian) {
                    ok = emit_obsidian_backdrop(present, &frame, (float)target_width, (float)target_height,
                                                &emitted_obsidian);
                    if (ok && backdrop_end == 0)
                        backdrop_end = frame.count;
                }
                n64c_native_render_draw_put(item->draw);
                stats->draws++;
                if (ok)
                    ok = add_owned(&frame, placed);
                else
                    R_NativeDrawFree(placed);
                continue;
            }
            /* The filter may stand a changed copy in for the draw (the matrices of a picture between two ticks). The copy
             * borrows the stored draw's vertices, so the stored draw stays held until the frame is released. */
            R_NativeDraw *standin = present->filter ? present->filter(present->filter_user, draw) : NULL;
            /* A mesh draw through a partial viewport or scissor and no split screen panel is a menu's 3D preview (the
             * Character Select, Trial Catalog, and Pause bay previews). Under the Container layout it maps directly
             * into its solved rail bay; outside a Container it maps into the centred 4:3 frame. */
            const bool preview = n64c_native_present_is_preview(draw, &item->place);
            if (preview && !standin) {
                R_NativeDraw *framed = R_NativeDrawClone(draw);
                if (!framed) {
                    n64c_native_render_draw_put(item->draw);
                    ok = false;
                    break;
                }
                framed->fit_frame = true;
                if (use_container)
                    preview_apply_container_box(framed, &menu_layout);
                n64c_native_render_draw_put(item->draw);
                stats->draws++;
                ok = add_owned(&frame, framed);
                continue;
            }
            if (standin) {
                standin->fit_frame = preview;
                if (preview && use_container)
                    preview_apply_container_box(standin, &menu_layout);
                if (!grow((void **)&frame.held, &frame.held_capacity, frame.held_count, sizeof *frame.held)) {
                    R_NativeDrawFree(standin);
                    n64c_native_render_draw_put(item->draw);
                    ok = false;
                    break;
                }
                frame.held[frame.held_count++] = item->draw;
                stats->draws++;
                ok = add_owned(&frame, standin);
                continue;
            }
            if (!add_held(&frame, item->draw, draw)) {
                n64c_native_render_draw_put(item->draw);
                ok = false;
                break;
            }
            stats->draws++;
        } else if (item->kind == N64C_LIST_DEPTH_CLEAR) {
            R_NativeDraw *marker = R_NativeDrawDepthClear();
            if (!marker) {
                ok = false;
                break;
            }
            stats->depth_clears++;
            ok = add_owned(&frame, marker);
        } else if (item->kind == N64C_LIST_FILL) {
            const R_MaterialHandle flat = ensure_flat_material(present);
            R_Quad quad;
            memset(&quad, 0, sizeof quad);
            quad.x = (float)item->left;
            quad.y = (float)item->top;
            quad.width = (float)(item->right - item->left);
            quad.height = (float)(item->bottom - item->top);
            quad.color[0] = (float)item->r / 255.0f;
            quad.color[1] = (float)item->g / 255.0f;
            quad.color[2] = (float)item->b / 255.0f;
            quad.color[3] = (float)item->a / 255.0f;
            float rect[4] = {quad.x, quad.y, quad.x + quad.width, quad.y + quad.height};
            const bool placed = use_container
                                    ? n64c_menu_layout_place_2d(&menu_layout, N64C_MENU_ROLE_NONE, false,
                                                                n64c_place_fill_ref_width(&item->place),
                                                                n64c_place_fill_ref_height(&item->place), rect, NULL)
                                    : place_rect(&item->place, true, (float)target_width, (float)target_height, rect, NULL);
            if (!placed) {
                stats->skipped_missing++;
                continue;
            }
            if (use_container && !emitted_obsidian) {
                ok = emit_obsidian_backdrop(present, &frame, (float)target_width, (float)target_height, &emitted_obsidian);
                if (!ok)
                    break;
                if (backdrop_end == 0)
                    backdrop_end = frame.count;
            }
            quad.x = rect[0];
            quad.y = rect[1];
            quad.width = n64c_place_span(rect[0], rect[2]);
            quad.height = n64c_place_span(rect[1], rect[3]);
            R_NativeDraw *draw = flat == R_MATERIAL_NONE || quad.width <= 0.0f || quad.height <= 0.0f
                                     ? NULL
                                     : R_NativeDrawFromQuads(&quad, 1, flat, (float)target_width,
                                                             (float)target_height, NULL);
            if (!draw) {
                stats->skipped_missing++;
                continue;
            }
            stats->fills++;
            ok = add_owned(&frame, draw);
        } else if (item->kind == N64C_LIST_TEXRECT) {
            R_Texture texture;
            if (!n64c_native_texture_get(item->rect.texture, &texture)) {
                stats->skipped_missing++;
                continue;
            }
            const R_TextureHandle handle = R_RegisterTexture(texture.width, texture.height, texture.rgba8);
            R_MaterialDef def = R_MaterialDefault(handle);
            def.state.depth_test = false;
            def.state.depth_write = false;
            def.state.blend_mode = R_BLEND_ALPHA;
            def.state.sampler.wrap_u = def.state.sampler.wrap_v = R_WRAP_CLAMP;
            def.state.sampler.filter =
                item->rect.flags & N64C_DL_TEXRECT_FILTER_LINEAR ? R_FILTER_LINEAR : R_FILTER_NEAREST;
            const R_MaterialHandle material = handle == R_TEXTURE_NONE ? R_MATERIAL_NONE : R_RegisterMaterial(&def);
            R_Quad quad;
            memset(&quad, 0, sizeof quad);
            /* The rectangle is in quarter pixels, the texture start in texels with 5 fraction bits and the step per
             * pixel with 10, as the RDP holds them. */
            quad.x = (float)item->rect.left / 4.0f;
            quad.y = (float)item->rect.top / 4.0f;
            quad.width = (float)(item->rect.right - item->rect.left) / 4.0f;
            quad.height = (float)(item->rect.bottom - item->rect.top) / 4.0f;
            quad.src_x = (float)item->rect.s / 32.0f;
            quad.src_y = (float)item->rect.t / 32.0f;
            quad.src_width = quad.width * (float)item->rect.dsdx / 1024.0f;
            quad.src_height = quad.height * (float)item->rect.dtdy / 1024.0f;
            quad.color[0] = (float)(item->rect.rgba >> 24 & 0xffu) / 255.0f;
            quad.color[1] = (float)(item->rect.rgba >> 16 & 0xffu) / 255.0f;
            quad.color[2] = (float)(item->rect.rgba >> 8 & 0xffu) / 255.0f;
            quad.color[3] = (float)(item->rect.rgba & 0xffu) / 255.0f;
            float rect[4] = {quad.x, quad.y, quad.x + quad.width, quad.y + quad.height};
            float uv[4] = {quad.src_x, quad.src_y, quad.src_x + quad.src_width, quad.src_y + quad.src_height};
            const int role = (int)n64c_dl_texrect_role(item->rect.flags);
            if (use_container && menu_layout.screen_kind == N64C_SCREEN_CONTAINER_FLOATING_PANEL &&
                floating_texrect_is_inner_stripe(item, role)) {
                stats->skipped_missing++;
                continue;
            }
            const bool is_rock = use_container && (role == N64C_MENU_ROLE_ROCK || item->place.backdrop);
            const bool placed = use_container
                                    ? n64c_menu_layout_place_2d(&menu_layout, role, is_rock,
                                                                (float)N64C_NATIVE_REF_WIDTH,
                                                                (float)N64C_NATIVE_REF_HEIGHT, rect, uv)
                                    : place_rect(&item->place, false, (float)target_width, (float)target_height, rect, uv);
            if (!placed) {
                stats->skipped_missing++;
                continue;
            }
            if (use_container && !emitted_obsidian) {
                ok = emit_obsidian_backdrop(present, &frame, (float)target_width, (float)target_height, &emitted_obsidian);
                if (!ok)
                    break;
                if (backdrop_end == 0)
                    backdrop_end = frame.count;
            }
            if (is_rock) {
                /* Rev 4 amber CRT glass base tint (n64c_shade_amber_glass): exact rock * (0.52, 0.40, 0.22). */
                quad.color[0] *= 0.52f;
                quad.color[1] *= 0.40f;
                quad.color[2] *= 0.22f;
            }
            quad.x = rect[0];
            quad.y = rect[1];
            quad.width = n64c_place_span(rect[0], rect[2]);
            quad.height = n64c_place_span(rect[1], rect[3]);
            quad.src_x = uv[0];
            quad.src_y = uv[1];
            quad.src_width = uv[2] - uv[0];
            quad.src_height = uv[3] - uv[1];
            R_NativeDraw *draw = material == R_MATERIAL_NONE || quad.width <= 0.0f || quad.height <= 0.0f
                                     ? NULL
                                     : R_NativeDrawFromQuads(&quad, 1, material, (float)target_width,
                                                             (float)target_height, NULL);
            if (!draw) {
                stats->skipped_missing++;
                continue;
            }
            stats->texrects++;
            ok = add_owned(&frame, draw);
            if (ok && is_rock) {
                ok = emit_glass_fx(present, &frame, &menu_layout, &emitted_glass_fx);
                if (ok)
                    backdrop_end = frame.count;
            } else if (ok && !use_container && backdrop_end == 0 &&
                       n64c_native_present_covers_target(rect, (float)target_width, (float)target_height)) {
                backdrop_end = frame.count;
            }
        }
    }
    if (ok && use_container)
        ok = emit_rail_fx(present, &frame, &menu_layout);
    if (ok && !present->console)
        present->console = n64c_native_console_open();
    if (ok && present->console)
        ok = n64c_native_console_emit(present->console, (float)target_width, (float)target_height, wall_seconds(),
                                      console_sink, &frame);
    /* A menu's 3D preview is written before the page, so the page's wallpaper would paint over it: it draws just after the
     * wallpaper instead, under the console frame and the rest of the page. */
    n64c_native_present_previews_after_backdrop(frame.draws, frame.count, backdrop_end);
    bool drawn = false;
    FrameLights frame_lights;
    frame_lights_fill(&frame_lights);
    R_NativeBuildSetLights(&present->build, &frame_lights.set);
    if (ok) {
        static const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        R_CommandList commands;
        memset(&commands, 0, sizeof commands);
        R_Begin(&commands, clear ? clear : black);
        if (frame.count == 0 || R_NativeBuildPasses(&commands, &present->build, frame.draws, frame.count, target_width,
                                                    target_height, clear ? clear : black, R_TEXFILTER_HARDWARE)) {
            bool resources = true;
            if (frame.count != 0 && present->build.table_changed) {
                const R_Mesh mesh = R_NativeBuildResources(&present->build);
                resources = present->backend.update_resources(present->backend.user, &mesh, present->build.first_new);
            }
            stats->passes = commands.pass_count;
            drawn = resources && present->backend.render(present->backend.user, &commands);
        }
        R_Free(&commands);
    }
    R_NativeBuildSetLights(&present->build, NULL); /* the set lives on this stack frame */
    release_frame(&frame);
    return drawn;
}

bool n64c_native_present_capture(N64cNativePresent *present, const char *path) {
    return present && path && present->backend.capture && present->backend.capture(present->backend.user, path);
}
