/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Native 3D model, sky, ribbon, and camera view submission API replacing R_Capture.
 */
#ifndef R_MODEL_H
#define R_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "assets/pack_model.h"
#include "motech/status.h"
#include "renderer/r_public.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Opaque handle to a registered renderable model. */
typedef uint32_t R_ModelHandle;
/** Opaque handle to a registered material. */
typedef uint32_t R_MaterialHandle;
/** Opaque handle to a registered texture. */
typedef uint32_t R_TextureHandle;

/** Invalid handle sentinel for models, materials, and textures. */
enum {
    R_MODEL_INVALID = 0u,
    R_MATERIAL_INVALID = 0u,
    R_TEXTURE_INVALID = 0u
};

/**
 * Per-draw render state for native models, ribbons, and sky domes.
 */
typedef struct R_ModelState {
    R_Viewport view;
    R_Scissor scissor;
    uint8_t prim[4];
    uint8_t env[4];
    R_LightState lights;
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

#ifdef __cplusplus
}
#endif

#endif
