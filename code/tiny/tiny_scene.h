/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The fixed scene of the Tiny benchmark: an arena with fighters, smoke, sparks, a weapon
 * and a HUD. It is made in code and needs no cartridge and no pack. The scene goes through the draw
 * calls of the game (renderer/r_draw.h). It moves by the number of the frame and never by a clock,
 * so every run draws the same pictures.
 */
#ifndef TINY_SCENE_H
#define TINY_SCENE_H

#include <stdint.h>

#include "renderer/r_public.h"

/** How a scene is drawn. */
typedef struct TinySceneSpec {
    uint32_t
        texture_filter; /* R_TEXFILTER_HARDWARE mixes four texels, R_TEXFILTER_POINT takes one */
    int fog_level;      /* R_FOG_LEVEL_OFF, R_FOG_LEVEL_LINEAR or R_FOG_LEVEL_ENHANCED */
    bool lit;           /* with lights, shadows, baked walls and normal maps (tiny_light.h) */
} TinySceneSpec;

/** The scene. Made by Tiny_SceneCreate and freed by Tiny_SceneDestroy. */
typedef struct TinyScene TinyScene;

/**
 * Makes the meshes, the textures and the materials. Only one scene may live at a time, since the
 * registry of the renderer is one for the process.
 * @param spec How it is drawn.
 * @return The scene, nullptr for a fog level that is none and without memory.
 */
[[nodiscard]] TinyScene *Tiny_SceneCreate(const TinySceneSpec *spec);

/**
 * Frees a scene and empties the registry of the renderer.
 * @param scene The scene, or nullptr for none.
 */
void Tiny_SceneDestroy(TinyScene *scene);

/**
 * Builds the picture of a frame.
 * @param scene The scene.
 * @param frame The number of the frame.
 * @param width Width of the picture in pixels.
 * @param height Height of the picture in pixels.
 * @return The list to draw, which lives until the next call. nullptr when the renderer refused it.
 */
[[nodiscard]] const R_CommandList *Tiny_SceneFrame(TinyScene *scene, uint32_t frame, uint32_t width,
                                                   uint32_t height);

#endif
