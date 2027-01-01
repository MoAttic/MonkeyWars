/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The part of the material block that both GPU devices fill from a frame's light set, and the light set of a frame.
 */
#ifndef SYS_GPU_LIGHT_H
#define SYS_GPU_LIGHT_H

#include <math.h>
#include <stddef.h>
#include <string.h>

#include "renderer/r_lights.h"
#include "renderer/r_public.h"
#include "renderer/r_shots.h"

/* The floats of the material block of triangle.frag, and where its rig fields (rig_sky), the size of the image
 * (room.zw, OpenGL ES 2.0 alone), the light of the draw (own_ambient), the fade of its image (fade), the size of the next
 * image (fade.zw, OpenGL ES 2.0 alone), the light behind a preview (own_behind), the fade near the scene (soft) and the
 * lights that reach the batch (reaching) start. */
enum {
    SYS_MATERIAL_FLOATS = 304,
    SYS_MATERIAL_RIG = 56,
    SYS_MATERIAL_IMAGE = 182,
    SYS_MATERIAL_OWN = 184,
    SYS_MATERIAL_FADE = 196,
    SYS_MATERIAL_NEXT = 198,
    SYS_MATERIAL_BEHIND = 200,
    SYS_MATERIAL_SOFT = 204,
    SYS_MATERIAL_REACHING = 208,
    SYS_REACHING_LIGHTS = 96 /* the most lights of a frame */
};

static_assert(SYS_MATERIAL_RIG + 32 + R_LEVEL_LIGHTS + 24 + 4 == SYS_MATERIAL_OWN);
static_assert(SYS_MATERIAL_OWN + 12 == SYS_MATERIAL_FADE);
static_assert(SYS_MATERIAL_FADE + 4 == SYS_MATERIAL_BEHIND);
static_assert(SYS_MATERIAL_BEHIND + 4 == SYS_MATERIAL_SOFT);
static_assert(SYS_MATERIAL_SOFT + 4 == SYS_MATERIAL_REACHING);
static_assert(SYS_MATERIAL_REACHING + SYS_REACHING_LIGHTS == SYS_MATERIAL_FLOATS);
static_assert(R_LEVEL_LIGHTS + R_MAX_DYNAMIC_LIGHTS <= SYS_REACHING_LIGHTS);

/**
 * Gives how the shader tells the parts of bodies from walls.
 * @param pass A lit pass.
 * @return 2 for an item to pick up, 1 for any other body, else 0.
 */
static inline float Sys_GpuBodyMark(const R_Pass *pass) {
    if (pass->pickup)
        return 2.0f;
    return pass->body ? 1.0f : 0.0f;
}

/**
 * Gives how many lights of the frame shine on a pass.
 * @param set Light set of the pass, or NULL.
 * @param pass The pass.
 * @return All of them for the weapon in the hand, those of the world for the level, and none for a menu and its previews: they stand
 * in a space of their own, where a light of the level behind them would shine from anywhere.
 */
static inline uint32_t Sys_GpuLightsUsed(const R_LightSet *set, const R_Pass *pass) {
    if (!set || pass->ui)
        return 0;
    return (uint32_t)(pass->weapon_pass ? set->light_count : set->world_light_count);
}

/** The box around the corners of a batch, in the space the lights are in. */
typedef struct Sys_GpuBox {
    float low[3], high[3];
} Sys_GpuBox;

/**
 * Measures the box around a batch. The model matrix moves the corners, so a pixel of the batch lies inside the box.
 * @param pass The pass.
 * @param batch A batch of its mesh, with at least one index.
 * @return The box.
 */
static inline Sys_GpuBox Sys_GpuBatchBox(const R_Pass *pass, const R_Batch *batch) {
    const float *m = pass->model;
    Sys_GpuBox box = {{INFINITY, INFINITY, INFINITY}, {-INFINITY, -INFINITY, -INFINITY}};
    for (uint32_t i = 0; i < batch->index_count; ++i) {
        const float *at = pass->mesh.vertices[pass->mesh.indices[batch->first_index + i]].position;
        for (size_t axis = 0; axis < 3; ++axis) {
            const float moved = m[axis] * at[0] + m[4 + axis] * at[1] + m[8 + axis] * at[2] + m[12 + axis];
            box.low[axis] = fminf(box.low[axis], moved);
            box.high[axis] = fmaxf(box.high[axis], moved);
        }
    }
    return box;
}

/**
 * Tells whether a light gives a box anything before its cone and its shadows. A light with a place is black from its range on,
 * and the sun has no range. The bound is a thousandth wide, so the rounding of a pixel never meets it.
 * @param row Row of the light.
 * @param box The box.
 * @return False only for a light that is black at every point of the box.
 */
static inline bool Sys_GpuLightReaches(const MoTechLightRow *row, const Sys_GpuBox *box) {
    if (!(row->inverse_range > 0.0f))
        return true;
    float square = 0.0f;
    for (size_t axis = 0; axis < 3; ++axis) {
        const float off = fmaxf(fmaxf(box->low[axis] - row->position[axis], row->position[axis] - box->high[axis]), 0.0f);
        square += off * off;
    }
    return square * row->inverse_range * row->inverse_range < 1.001f;
}

/**
 * Lists the lights that can change a pixel of a batch, in their order. The fragment stage steps through these alone. Every light
 * left out gives the batch nothing in gather_lights of triangle.frag, so the picture is the same. Without the list each pixel
 * reads every lamp of the level, which took a phone most of its frame.
 * @param out Receives the numbers of the lights, SYS_REACHING_LIGHTS floats.
 * @param set Light set of the pass.
 * @param pass A lit pass.
 * @param batch A batch of its mesh.
 * @return How many.
 */
static inline uint32_t Sys_GpuReachingLights(float *out, const R_LightSet *set, const R_Pass *pass, const R_Batch *batch) {
    if (pass->rig && pass->self_lit)
        return 0;
    const bool profiled = set->linear && pass->rig;
    const bool wall = profiled && pass->baked;
    const size_t suns = set->rig_count, level = suns + (profiled ? set->room_count : 0);
    /* What the lights of the level give, a wall and the weapon take with no light of the frame on the pass too. */
    size_t end = Sys_GpuLightsUsed(set, pass);
    if (wall || (pass->rig && pass->weapon_pass))
        end = end > level ? end : level;
    const Sys_GpuBox box = Sys_GpuBatchBox(pass, batch);
    uint32_t found = 0;
    /* A pass without the rig has the light of the level in its colours, so it takes the others alone. */
    for (size_t light = pass->rig ? 0 : suns; light < end; ++light) {
        const MoTechLightRow *row = &set->lights[light];
        const bool lamp = row->inverse_range > 0.0f, of_level = light < level;
        /* A lamp of the bake changes a wall only where a body casts from it. */
        if (wall && of_level && light >= suns && !(row->tile_count > 0.0f))
            continue;
        /* The last lamp stands for the light without a tile, which gives a body nothing. */
        if (profiled && !wall && set->room_count > 0 && light + 1 == level)
            continue;
        if (profiled && !wall && of_level && lamp && pass->body_light && !(pass->body_light->share[light] > 0.0f))
            continue;
        if (Sys_GpuLightReaches(row, &box))
            out[found++] = (float)light;
    }
    return found;
}

static inline float Sys_GpuCameraFog(const R_Pass *pass) {
    if (pass->fog.mode == R_FOG_ENHANCED)
        return 2.0f;
    return pass->fog.mode == R_FOG_VERTEX_FACTOR ? 1.0f : 0.0f;
}

/**
 * Writes the distance fog of one pass into the material block: parameters.zw, then the colour and the mode in fog_color.
 * The r_fog level is in pass->fog already, and both lighting modes draw that one fog.
 * The modes are 0 none, 1 linear in depth, 2 vertex factor and 3 enhanced in depth.
 * @param out The block, SYS_MATERIAL_FLOATS floats.
 * @param pass The pass.
 */
static inline void Sys_GpuFogUniforms(float *out, const R_Pass *pass) {
    float mode = 0.0f;
    if (pass->fog.enabled) {
        if (pass->fog.mode == R_FOG_VERTEX_FACTOR)
            mode = 2.0f;
        else
            mode = pass->fog.mode == R_FOG_ENHANCED ? 3.0f : 1.0f;
    }
    out[2] = pass->fog.near_plane;
    out[3] = pass->fog.far_plane;
    memcpy(out + 4, pass->fog.color, 3 * sizeof *out);
    out[7] = mode;
}

/**
 * Gives how many light rows a frame uploads: its lights, the rows of its previews and their outlines.
 * @param set Light set of the frame, or NULL.
 * @return The number of rows.
 */
static inline size_t Sys_GpuLightRows(const R_LightSet *set) { return set ? R_LightRows(set) : 0; }

/**
 * Fills the fields of the material block for the light of the draw: whether the batch has a normal map and, for relief or a
 * preview that shades itself, that light and the row whose tile holds it off.
 * @param out The block, SYS_MATERIAL_FLOATS floats.
 * @param pass A lit pass.
 * @param material Material of the batch.
 */
static inline void Sys_GpuOwnLightUniforms(float *out, const R_Pass *pass, const R_Material *material) {
    const bool mapped = material->normal_map != 0;
    float *own = out + SYS_MATERIAL_OWN;
    own[3] = mapped ? 1.0f : 0.0f;
    if (pass->own_shadow == 0 && !(mapped && pass->relief))
        return;
    memcpy(own, pass->lighting.ambient, sizeof pass->lighting.ambient);
    memcpy(own + 4, pass->lighting.diffuse_color, sizeof pass->lighting.diffuse_color);
    own[7] = 1.0f;
    memcpy(own + 8, pass->lighting.diffuse_direction, sizeof pass->lighting.diffuse_direction);
    own[11] = (float)pass->own_shadow;
}

/**
 * Fills the fields of the material block for the light behind a preview and the outline it shows on, and puts the eye of its bay
 * in the place of the camera, which stands in the level.
 * @param out The block, SYS_MATERIAL_FLOATS floats, whose camera is set already.
 * @param set Light set of the pass.
 * @param pass A lit pass.
 */
static inline void Sys_GpuBehindUniforms(float *out, const R_LightSet *set, const R_Pass *pass) {
    if (!pass->lighting.enabled || !(pass->lighting.rim > 0.0f))
        return;
    memcpy(out + 16, pass->eye, sizeof pass->eye);
    memcpy(out + SYS_MATERIAL_BEHIND, pass->lighting.rim_direction, sizeof pass->lighting.rim_direction);
    out[SYS_MATERIAL_BEHIND + 3] = pass->lighting.rim;
    out[SYS_MATERIAL_FADE + 1] =
        (float)(set->light_count + set->preview_count + (size_t)(pass->outline - 1u) * R_OUTLINE_ROWS);
}

/**
 * Fills the rig fields of the material block, and which lights the body of the pass fired itself.
 * @param out The block, SYS_MATERIAL_FLOATS floats.
 * @param set Light set of the pass.
 * @param pass A lit pass.
 */
static inline void Sys_GpuRigUniforms(float *out, const R_LightSet *set, const R_Pass *pass) {
    float *rig = out + SYS_MATERIAL_RIG;
    out[22] = (float)pass->own_shots;
    out[23] = (float)(set->rig_count + set->room_count);
    memcpy(rig, set->rig_sky, sizeof set->rig_sky);
    rig[3] = (float)set->rig_count;
    rig[7] = 0.0f;
    if (pass->rig) {
        if (pass->self_lit)
            rig[7] = 2.0f;
        else
            rig[7] = pass->rig_inward ? -1.0f : 1.0f;
    }
    rig[8] = set->weapon_lift;
    rig[9] = R_SHOT_SELF_SHARE;
    rig[10] = set->rig_bump ? 1.0f : 0.0f;
    memcpy(rig + 12, set->rig_ground, sizeof set->rig_ground);
    rig[15] = set->rig_ceiling;
    memcpy(rig + 16, set->rig_shadow_tint, sizeof set->rig_shadow_tint);
    memcpy(rig + 20, set->rig_rim, sizeof set->rig_rim);
    memcpy(rig + 24, set->rig_rim_direction, sizeof set->rig_rim_direction);
    if (!set->linear || !pass->rig)
        return;
    rig[28] = 1.0f;
    rig[29] = set->exposure;
    rig[30] = set->bake_scale;
    rig[31] = pass->baked ? 1.0f : 2.0f;
    rig[124] = (float)set->room_count;
    if (pass->baked) {
        memcpy(rig + 32, set->channels, sizeof set->channels);
    } else if (pass->body_light) {
        memcpy(rig + 32, pass->body_light->share, sizeof pass->body_light->share);
        memcpy(rig + 100, pass->body_light->air, sizeof pass->body_light->air);
        rig[125] = pass->body_light->level;
    }
}

/**
 * Finds the light set the lit passes of a frame share.
 * @param passes Passes.
 * @param count Their number.
 * @param out Receives the set, or NULL when no pass is lit.
 * @return False when two lit passes name different sets, or one with more lights than a batch can name.
 */
static inline bool Sys_GpuFrameLights(const R_Pass *passes, size_t count, const R_LightSet **out) {
    *out = NULL;
    for (size_t p = 0; p < count; ++p) {
        if (!passes[p].lit || !passes[p].has_mesh)
            continue;
        if (*out && *out != passes[p].lights)
            return false;
        *out = passes[p].lights;
    }
    return !*out || (*out)->light_count <= SYS_REACHING_LIGHTS;
}

/**
 * Finds the passes that cast shadows, so the tiles of a frame look through these alone and not through every pass.
 * @param passes Passes.
 * @param count Their number.
 * @param casters Receives the places of the casting passes in their order, with room for count.
 * @return How many cast.
 */
static inline size_t Sys_GpuCasters(const R_Pass *passes, size_t count, uint32_t *casters) {
    size_t found = 0;
    for (size_t p = 0; p < count; ++p)
        if (passes[p].shadow_caster != 0 && passes[p].has_mesh)
            casters[found++] = (uint32_t)p;
    return found;
}

/**
 * Gives the scale of a texture coordinate for the tile shift of the original tile.
 * @param shift 1 to 10 shifts the coordinate right, 11 to 15 left by 16 minus it, 0 leaves it.
 * @return The scale.
 */
static inline float Sys_GpuTileScale(uint32_t shift) {
    if (shift == 0)
        return 1.0f;
    const int exponent = shift <= 10 ? -(int)shift : 16 - (int)shift;
    return ldexpf(1.0f, exponent);
}

/**
 * Gives the state a batch draws with.
 * @param pass Pass of the batch.
 * @param batch Batch.
 * @return Its draw state.
 */
static inline R_DrawState Sys_GpuBatchState(const R_Pass *pass, const R_Batch *batch) {
    return pass->draw_state_count > 0 ? pass->draw_states[batch->draw_state_index]
                                      : R_DrawStateFromMaterial(&pass->mesh.materials[batch->material_index]);
}

/**
 * Gives the least alpha of a texel that casts a shadow.
 * @param state Draw state of the batch.
 * @return The cutoff, 0 when every texel casts.
 */
static inline float Sys_GpuCastCutoff(const R_DrawState *state) {
    return state->alpha_compare == R_ALPHA_COMPARE_THRESHOLD ? state->alpha_cutoff : 0.0f;
}

#endif
