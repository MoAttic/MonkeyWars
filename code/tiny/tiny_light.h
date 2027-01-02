/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The light of the Tiny benchmark: a sun, lamps, shots that fly, the shadows of the
 * fighters, and a baked light with normal maps on the arena. It lights the picture the way a level
 * with a light profile does, so the benchmark costs what such a level costs.
 */
#ifndef TINY_LIGHT_H
#define TINY_LIGHT_H

#include <stdint.h>

#include "motech/vec3.h"
#include "renderer/r_draw.h"
#include "renderer/r_public.h"

/** The light of a scene. Made by Tiny_LightCreate and freed by Tiny_LightDestroy. */
typedef struct TinyLight TinyLight;

/** What a frame is lit by. */
typedef struct TinyLightFrame {
    uint32_t number;             /* of the frame */
    MoTechVec3 eye;              /* in the space of the arena */
    const MoTechVec3 *casters;   /* the middles of the bodies that cast a shadow */
    uint32_t caster_count;       /* at most MOTECH_SHADOW_MAX_TILES */
    uint32_t passes_of_a_caster; /* the lit passes of each body, which follow each other */
} TinyLightFrame;

/**
 * Registers the images of the light.
 * @return The light, nullptr without memory and when the renderer refused an image.
 */
[[nodiscard]] TinyLight *Tiny_LightCreate(void);

/**
 * Frees a light.
 * @param light The light, or nullptr for none.
 */
void Tiny_LightDestroy(TinyLight *light);

/**
 * Places the lights of a frame and plans its shadows.
 * @param light The light.
 * @param frame The frame.
 * @return The light set, which lives until the next call. nullptr when the plan was refused.
 */
[[nodiscard]] const R_LightSet *Tiny_LightFrameSet(TinyLight *light, const TinyLightFrame *frame);

/**
 * Tells every lit pass of a list what it is: the arena is a baked wall, a fighter is a body that
 * casts, and a crate is a thing. Textures of the arena get a normal map.
 * @param light The light.
 * @param list The list, built with the light set.
 * @param frame The frame.
 */
void Tiny_LightPasses(TinyLight *light, R_CommandList *list, const TinyLightFrame *frame);

/**
 * Makes normals of unit length for a triangle list.
 * @param vertices The vertices.
 * @param count Their count.
 * @param indices Three for each triangle.
 * @param index_count Their count.
 * @return One normal for each vertex, freed by the caller. nullptr without memory.
 */
[[nodiscard]] float (*Tiny_LightNormals(const R_Vertex *vertices, size_t count,
                                        const uint32_t *indices, size_t index_count))[3];

#endif
