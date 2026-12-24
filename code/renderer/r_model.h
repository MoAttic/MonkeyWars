/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Native 3D model, sky, ribbon, and camera view submission API replacing R_Capture.
 */
#ifndef R_MODEL_H
#define R_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "assets/pack_model.h"
#include "assets/pack_texture.h"
#include "motech/status.h"
#include "renderer/r_draw.h"
#include "renderer/r_public.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Opaque handle to a registered renderable model. */
typedef uint32_t R_ModelHandle;

/** Invalid handle sentinels. The material and texture sentinels are the registry's own R_MATERIAL_NONE and R_TEXTURE_NONE. */
#define R_MODEL_INVALID 0u
#define R_MATERIAL_INVALID R_MATERIAL_NONE
#define R_TEXTURE_INVALID R_TEXTURE_NONE

/**
 * Where R_ModelRegister reads the image of a material from. The composition root binds one over the mounted pack.
 */
typedef struct R_ModelImageSource {
    /** Loads the pack image at path into out. Returns MOTECH_OK or a negative MoTechStatus. */
    int (*load)(void *user, const char *path, Pack_Image *out);
    /** Releases the pixels load allocated. */
    void (*release)(void *user, Pack_Image *image);
    /** Passed to both calls. */
    void *user;
} R_ModelImageSource;

/**
 * The texture variations of a draw below zero, which step through the images of a material by the game clock instead of
 * naming one. FLICKER wraps its step at 256, as the game counts it.
 */
enum { R_VARIATION_CYCLE = -1, R_VARIATION_FLICKER = -2 };

/**
 * Per-draw render state for native models, ribbons, and sky domes.
 */
typedef struct R_ModelState {
    R_Viewport view;
    R_Scissor scissor;
    uint8_t prim[4];
    uint8_t env[4];
    R_LightState lights;
    /* The light the caller computed for each vertex the game lights itself, 255 is full scale, one entry for each lit slot
     * of the model (Pack_Model lit_slots). It replaces lights on those vertices. Null when the draw has none. */
    const uint8_t (*vertex_light)[3];
    uint32_t vertex_light_count; /* must equal the model's lit_count when vertex_light is given */
    /* Which image of each material a model draw shows: a variation from 0 up, modulo the images of the material, or
     * R_VARIATION_CYCLE or R_VARIATION_FLICKER. A ribbon and a sky name their texture and read neither field. */
    int32_t variation;
    uint32_t clock; /* game frames since the start, which the two variations below zero step by */
    R_FogState fog;
    R_BlendMode blend;
    bool zbuffer;
    bool preview;
    uint64_t owner;
} R_ModelState;

/**
 * Registers a loaded Pack_Model for native 3D rendering.
 * @param model Loaded pack model geometry and materials.
 * @return Non-zero R_ModelHandle or R_MODEL_INVALID on error.
 */
R_ModelHandle R_ModelRegister(const Pack_Model *model);

/**
 * Releases a registered render model handle.
 * @param model Handle previously returned by R_ModelRegister.
 */
void R_ModelRelease(R_ModelHandle model);

/**
 * Draws one skinned or articulated part of a registered model.
 * @param model Registered model handle.
 * @param part Part index within the model.
 * @param bones Array of column-major 4x4 bone transform matrices.
 * @param bone_count Number of matrices in bones.
 * @param state Draw state, lighting, fog, and interpolation owner key.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_ModelDraw(R_ModelHandle model, uint32_t part, const float (*bones)[16], uint32_t bone_count,
                const R_ModelState *state);

/**
 * Draws all parts of a static registered model under one world transform.
 * @param model Registered model handle.
 * @param world Column-major 4x4 world transform matrix.
 * @param state Draw state, lighting, fog, and interpolation owner key.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_ModelDrawStatic(R_ModelHandle model, const float world[16], const R_ModelState *state);

/**
 * Draws a dynamic particle or effect ribbon strip.
 * @param vertices Vertex array forming the ribbon strip.
 * @param count Number of vertices.
 * @param material Registered material handle.
 * @param state Draw state, lighting, and fog parameters.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_RibbonDraw(const R_Vertex *vertices, uint32_t count, R_MaterialHandle material, const R_ModelState *state);

/**
 * Draws a native sky fan with a registered sky texture.
 * @param fan Vertex array forming the sky geometry.
 * @param count Number of vertices.
 * @param texture Registered sky texture handle.
 * @param state Draw state and fog parameters.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_SkyDraw(const R_Vertex *fan, uint32_t count, R_TextureHandle texture, const R_ModelState *state);

/**
 * Sets the active projection and modelview matrices for one player view.
 * @param player Zero-based player viewport index.
 * @param projection Column-major 4x4 projection matrix.
 * @param modelview Column-major 4x4 modelview matrix.
 * @return MOTECH_OK or MOTECH_ERR_INVALID.
 */
int R_ViewSet(int player, const float projection[16], const float modelview[16]);

/**
 * Reads back the matrices R_ViewSet stored for a player.
 * @param player Zero-based player viewport index.
 * @param projection Receives the column-major projection, or nullptr.
 * @param modelview Receives the column-major modelview, or nullptr.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when the player never set a view.
 */
int R_ViewGet(int player, float projection[16], float modelview[16]);

/**
 * Binds the source of material images. Without one, a model with a textured material is refused.
 * @param source Source to bind, or nullptr to unbind. The struct is copied.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when a source lacks load or release.
 */
int R_ModelBindImages(const R_ModelImageSource *source);

/**
 * Sets the interpolation fraction every model draw uses until the next call. 1 draws the newest tick exactly.
 * @param alpha Fraction from 0 to 1 between the previous and the newest simulation tick.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a value that is not finite or lies outside 0 to 1.
 */
int R_ModelAlphaSet(float alpha);

/**
 * Marks the following draws as the first person weapon, lit by every light and not only the world lights.
 * @param weapon True to start the weapon pass, false to end it.
 */
void R_ModelWeaponSet(bool weapon);

/**
 * Starts a frame: releases the frame's draw storage and the models released during the last frame. Called by R_FrameBegin.
 */
void R_ModelFrameBegin(void);

/**
 * Releases every model, the stored views and the draw storage, and clears the bound image source.
 */
void R_ModelShutdown(void);

#ifdef __cplusplus
}
#endif

#endif
