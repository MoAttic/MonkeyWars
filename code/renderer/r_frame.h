/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_FRAME_H
#define R_FRAME_H
#include "r_public.h"
#include <stdbool.h>
#include <stdint.h>

/* CPU frame preparation, before draw commands or submission. Coordinates are
 * logical pixels; viewport maps signed normalized coordinates to pixels and
 * normalized depth via scale/offset. Scissor right/bottom are exclusive.
 * The depth attachment is the renderer-owned shared target. No color target,
 * clear, render mode or combiner is selected by this operation. Those belong
 * to subsequent draw/submission owners, not to frame preparation. */
enum {
    R_GEOMETRY_DEPTH = 1u << 0,
    R_GEOMETRY_SHADE = 1u << 1,
    R_GEOMETRY_SMOOTH = 1u << 2,
    R_GEOMETRY_CULL_FRONT = 1u << 3,
    R_GEOMETRY_CULL_BACK = 1u << 4,
    R_GEOMETRY_FOG = 1u << 5,
    R_GEOMETRY_LIGHTING = 1u << 6,
    R_GEOMETRY_TEXTURE_GENERATION = 1u << 7,
    R_GEOMETRY_LINEAR_GENERATION = 1u << 8,
    R_GEOMETRY_LOD = 1u << 9,
    R_GEOMETRY_ALL = (1u << 10) - 1
};
/* First blend stage for later material recipes. Fog uses either the fog
 * color's alpha or the interpolated vertex fog factor; disabled passes the
 * input color through. This does not select a framebuffer blend/depth mode. */
typedef enum { R_FOG_DISABLED, R_FOG_COLOR_ALPHA, R_FOG_VERTEX_ALPHA } R_FogBlend;
typedef struct {
    uint32_t geometry;
    R_FogBlend constant_fog, vertex_fog;
} R_RenderModes;
/* Pixel output selected independently of geometry, texture, alpha comparison
 * and the prepared fog choices. DIRECT writes the incoming color without
 * framebuffer blending, depth comparison/writes, or antialiasing; coverage
 * clamps and does not alter alpha. UNSELECTED is preparation before a material.
 * A recipe alone does not clear an attachment or submit work. */
typedef enum { R_RASTER_UNSELECTED, R_RASTER_DIRECT } R_RasterMode;
typedef enum { R_TEXEL_POINT, R_TEXEL_TRIANGULAR, R_TEXEL_AVERAGE } R_TexelFilter;
typedef enum { R_DETAIL_CLAMP, R_DETAIL_SHARPEN, R_DETAIL_ADD } R_TextureDetail;
/* Texture-coordinate basis, quantized to signed multiples of 1/128.
 * These directions are independent of scene illumination. */
typedef struct {
    float direction[2][3];
} R_TextureBasis;
typedef struct {
    uint32_t width, height;
    float viewport_scale[3], viewport_offset[3];
    float scissor[4]; /* left, top, right, bottom */
    /* Borrowed mathematical projection; owner remains alive through frame use.
     * NULL until a view is selected. This is still preparation, not submission. */
    const float *projection;
    const R_TextureBasis *look_at; /* Borrowed from the selected camera. */
    uint32_t geometry;
    float ambient[3], light_color[3], light_direction[3];
    R_TexelFilter filter;
    R_TextureDetail detail;
    bool perspective, mipmapped, color_key, alpha_compare;
} R_FrameSetup;
/* Validates the native preparation recipe, not GPU execution. This recipe
 * deliberately cannot be passed to Sys_Render as a completed command list. */
bool R_ValidateFrameSetup(const R_FrameSetup *setup);
/* Populates a pass's viewport, scissor, projection, and lighting from a validated frame setup. */
bool R_PassFromFrameSetup(const R_FrameSetup *setup, R_Pass *pass);
/* Partitions target_width x target_height for 1P, 2P (top/bottom), or 4P (2x2) split-screen views. */
bool R_PartitionSplitScreen(uint32_t target_width, uint32_t target_height, uint32_t player_count,
                            uint32_t player_index, R_Viewport *out_viewport,
                            R_Scissor *out_scissor);
/* Evaluates directional + ambient vertex lighting for a surface normal and base color. */
void R_EvaluateVertexLight(const R_LightState *light, const float normal[3],
                           const float base_color[4], float out_color[4]);
/* Encodes view-space depth (positive distance in front of camera) into 0..1 perspective depth. */
float R_EncodePerspectiveDepth(float view_z, float near_z, float far_z);
/* Computes the clamped linear fog blend factor in [0, 1] for an encoded depth value. */
float R_EncodeLinearFog(const R_FogState *fog, float encoded_depth);
#endif
