/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "native_present.h"
#include "native_list.h"
#include "native_render.h"
#include "gfx/n64c_lights.h"

#include <stdlib.h>
#include <string.h>

struct N64cNativePresent {
    N64cPresentBackend backend;
    R_NativeBuild build;
    R_MaterialHandle flat; /* the untextured material of the fills */
};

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
    N64cPresentStats none;
    if (!stats)
        stats = &none;
    memset(stats, 0, sizeof *stats);
    if (!present || !target_width || !target_height)
        return false;
    /* The registry may have been cleared since the last frame, so the fill material is looked up again (it is shared by
     * content, so this costs one lookup). */
    present->flat = R_MATERIAL_NONE;
    N64cList list;
    memset(&list, 0, sizeof list);
    FrameDraws frame;
    memset(&frame, 0, sizeof frame);
    bool ok = n64c_native_list_walk(root, &list);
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
            if (!add_held(&frame, item->draw, draw)) {
                n64c_native_render_draw_put(item->draw);
                ok = false;
                break;
            }
            stats->draws++;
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
             * fractional. */
            R_NativeDraw *draw = present->flat == R_MATERIAL_NONE || quad.width <= 0.0f || quad.height <= 0.0f
                                     ? NULL
                                     : R_NativeDrawFromQuads(&quad, 1, present->flat, (float)N64C_NATIVE_REF_WIDTH,
                                                             (float)N64C_NATIVE_REF_HEIGHT, NULL);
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
            R_NativeDraw *draw = material == R_MATERIAL_NONE || quad.width <= 0.0f || quad.height <= 0.0f
                                     ? NULL
                                     : R_NativeDrawFromQuads(&quad, 1, material, (float)N64C_NATIVE_REF_WIDTH,
                                                             (float)N64C_NATIVE_REF_HEIGHT, NULL);
            if (!draw) {
                stats->skipped_missing++;
                continue;
            }
            stats->texrects++;
            ok = add_owned(&frame, draw);
        }
    }
    n64c_native_list_free(&list);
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
