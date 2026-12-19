/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_present.h"
#include "native_list.h"
#include "native_render.h"
#include "gfx/n64c_lights.h"

#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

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

/* Places the quads of a 2D draw (the glyphs and the quads of R_NativeDrawFromQuads: four vertices a quad, top left, top
 * right, bottom right, bottom left, no depth, in the design space of the draw). Returns an owned copy laid out in target
 * pixels, or NULL when the draw is not such a quad draw or nothing of it is left. */
static R_NativeDraw *place_quad_draw(const R_NativeDraw *draw, const N64cListPlace *place, float target_w,
                                     float target_h) {
    R_MaterialDef def;
    if (!atomic_load(&g_item_place) || draw->use_guest_matrices || draw->lit || draw->scissor.enabled ||
        draw->viewport.enabled || draw->ref_width <= 0.0f ||
        draw->ref_height <= 0.0f || !draw->vertices || !draw->indices || draw->vertex_count == 0 ||
        draw->vertex_count % 4 != 0 || draw->index_count != draw->vertex_count / 4 * 6 ||
        !R_MaterialFromHandle(draw->material, &def) || def.state.depth_test)
        return NULL;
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
        if (!place_rect(place, false, target_w, target_h, rect, uv)) {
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

struct N64cNativePresent {
    N64cPresentBackend backend;
    R_NativeBuild build;
    R_MaterialHandle flat; /* the untextured material of the fills */
    N64cPresentDrawFilter filter;
    void *filter_user;
};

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
    return present;
}

void n64c_native_present_close(N64cNativePresent *present) {
    if (!present)
        return;
    R_NativeBuildRelease(&present->build);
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
    const N64cList list = *list_in; /* a view of the caller's items: they are not freed here */
    FrameDraws frame;
    memset(&frame, 0, sizeof frame);
    bool ok = list_ok;
    size_t backdrop_end = 0; /* the draws up to and including the first rectangle that covers the whole target */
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
            /* A 2D quad draw (a glyph) lands where the HUD, panel and zoom spans it was written in put it. */
            R_NativeDraw *placed = place_quad_draw(draw, &item->place, (float)target_width, (float)target_height);
            if (placed) {
                n64c_native_render_draw_put(item->draw);
                stats->draws++;
                ok = add_owned(&frame, placed);
                continue;
            }
            /* The filter may stand a changed copy in for the draw (the matrices of a picture between two ticks). The copy
             * borrows the stored draw's vertices, so the stored draw stays held until the frame is released. */
            R_NativeDraw *standin = present->filter ? present->filter(present->filter_user, draw) : NULL;
            /* A mesh draw through a partial viewport or scissor and no split screen panel is a menu's 3D preview (the
             * Character Select and Trials previews). Its 2D panels sit in the centred 4:3 frame, so it maps into that
             * frame too. A world view has neither, and a split screen panel is declared by its own span. */
            const bool preview = n64c_native_present_is_preview(draw, &item->place);
            if (preview && !standin) {
                R_NativeDraw *framed = R_NativeDrawClone(draw);
                if (!framed) {
                    n64c_native_render_draw_put(item->draw);
                    ok = false;
                    break;
                }
                framed->fit_frame = true;
                n64c_native_render_draw_put(item->draw);
                stats->draws++;
                ok = add_owned(&frame, framed);
                continue;
            }
            if (standin)
                standin->fit_frame = preview;
            if (standin) {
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
            if (present->flat == R_MATERIAL_NONE) {
                R_MaterialDef def = R_MaterialDefault(R_TEXTURE_NONE);
                def.state.depth_test = false;
                def.state.depth_write = false;
                def.state.blend_mode = R_BLEND_ALPHA;
                present->flat = R_RegisterMaterial(&def);
            }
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
            /* The tag holds a 10 bit span in whole pixels of the 320 by 240 screen, not quarter pixels: a fill is not
             * fractional. The fill is placed on the target (widened to its edges, moved by the HUD span it is in). */
            float rect[4] = {quad.x, quad.y, quad.x + quad.width, quad.y + quad.height};
            if (!place_rect(&item->place, true, (float)target_width, (float)target_height, rect, NULL)) {
                stats->skipped_missing++;
                continue;
            }
            quad.x = rect[0];
            quad.y = rect[1];
            quad.width = n64c_place_span(rect[0], rect[2]);
            quad.height = n64c_place_span(rect[1], rect[3]);
            R_NativeDraw *draw = present->flat == R_MATERIAL_NONE || quad.width <= 0.0f || quad.height <= 0.0f
                                     ? NULL
                                     : R_NativeDrawFromQuads(&quad, 1, present->flat, (float)target_width,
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
            if (!place_rect(&item->place, false, (float)target_width, (float)target_height, rect, uv)) {
                stats->skipped_missing++;
                continue;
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
            if (ok && backdrop_end == 0 && n64c_native_present_covers_target(rect, (float)target_width, (float)target_height))
                backdrop_end = frame.count;
        }
    }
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
