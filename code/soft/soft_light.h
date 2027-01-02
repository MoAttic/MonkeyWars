/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The light on a lit draw of the software picture: the lights of the level and of the
 * frame, their shadows, the baked light of walls and the relief of normal maps. It follows the lit
 * half of code/sys/shaders/triangle.frag and light_surface.glsl of MoTech, and reads the material
 * block that every GPU device fills (sys/sys_gpu_material.h).
 */
#ifndef SOFT_LIGHT_H
#define SOFT_LIGHT_H

#include <stdint.h>

#include "motech/light_reach.h"
#include "renderer/r_public.h"
#include "soft/soft_image.h"
#include "soft/soft_raster.h"
#include "soft/soft_shadow.h"
#include "sys/sys_gpu_light.h"

struct Fragment;
struct Color;

/** The material block of triangle.frag by the names that it has there. */
typedef struct LitBlock {
    float parameters[4], fog_color[4], combiner[4], light_info[4], camera_pos[4], counts[4];
    float extra[4], prim_color[4], env_color[4], comb[4][4], tint[4];
    float rig_sky[4], rig_fog[4], rig_range[4], rig_ground[4], rig_tint[4], rig_rim[4];
    float rig_rim_aim[4], level[4];
    float air[6][4];
    float room[4], own_ambient[4], own_diffuse[4], own_direction[4], fade[4], own_behind[4];
    float soft[4];
    float forms[80];
} LitBlock;
static_assert(sizeof(LitBlock) == SYS_MATERIAL_FLOATS * sizeof(float));
static_assert(offsetof(LitBlock, rig_sky) == SYS_MATERIAL_RIG * sizeof(float));
static_assert(offsetof(LitBlock, own_ambient) == SYS_MATERIAL_OWN * sizeof(float));
static_assert(offsetof(LitBlock, forms) == SYS_MATERIAL_FORMS * sizeof(float));

/** Everything that lights a batch. */
typedef struct Lighting {
    LitBlock block;
    const R_LightSet *set;
    const float *reaching; /* the numbers of the lights that reach the batch (sys/sys_gpu_plan.h) */
    const float *shares;   /* what of each light of the level reaches it, read for those alone */
    /* Of all triangles: a bit for each light that reaches one, then a bit for each of these that a
     * kept wall cannot hold, since it is a shot or its shadow falls on the triangle. */
    const uint32_t *marks;
    uint32_t mark_words; /* the words of a triangle of this batch, for each of the two */
    bool still;          /* light with the lights that shine on walls themselves, and no others */
    const SoftShadows *shadows; /* of the frame, nullptr without a shadow */
    uint32_t taps;              /* the texels that a shadow edge reads: 1, 4 or 9 */
    const SoftImage *bake_light, *bake_visibility; /* of a baked wall */
    const SoftImage *normal, *next_normal;         /* of a surface with a normal map */
} Lighting;

/** The number of the light that the lowest bit left in a word of marks stands for. */
static inline size_t Soft_MarkedLight(const Lighting *lighting, size_t word, uint32_t left) {
    return (size_t)lighting->reaching[word * LIGHTS_A_WORD + (uint32_t)__builtin_ctz(left)];
}

/**
 * Tells whether a shot or a shadow reaches a stretch of a kept wall.
 * @param canvas The band, for the light of the batch and the face of the triangle.
 * @param triangle The triangle.
 * @param span The stretch.
 * @return False only when each of its pixels has the light that is kept.
 */
bool Soft_IsStirred(const Canvas *canvas, const Triangle *triangle, const Span *span);

/**
 * Lights 16 pixels.
 * @param lighting What lights the batch.
 * @param f The pixels, whose vertex color is set.
 * @param face The triangle in the space of the lights.
 * @param texel The texels of the surface.
 * @param color The color of the surface before any light. Receives the lit one.
 */
void Soft_LightChunk(const Lighting *lighting, const struct Fragment *f, const LitTriangle *face,
                     const struct Color *texel, struct Color *color);

#endif
