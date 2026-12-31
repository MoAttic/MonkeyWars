#ifndef RENDER_NATIVE_EFFECT_H
#define RENDER_NATIVE_EFFECT_H
/**
 * @module Effect draws: particles, ribbons, markers and masks submitted through R_RibbonDraw.
 *
 * One effect state lives on the simulation thread. A caller sets blend, depth, colours, matrix and texture, then
 * draws vertex records. The state maps onto R_ModelState: blend, zbuffer, mix, prim, env and owner. No render word and
 * no display list exists. Vertices become final normalized float UVs here, never in the renderer.
 *
 * A vertex record is 16 bytes in host order: x, y, z as int16, a flag word, s and t as int16 in s10.5, then
 * red, green, blue and alpha bytes.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "renderer/r_model.h"

/** Bytes of one vertex record the effect draws read. */
#define EFFECT_VERTEX_BYTES 16u

/**
 * Binds one frame of a texture resource as the effect texture.
 * @param resource Cache handle of the texture resource.
 * @param frame Frame index.
 * @param scaleS Tile width in texels the vertex s coordinates are measured on.
 * @param scaleT Tile height in texels the vertex t coordinates are measured on.
 * @param wrap Wrap bits for both axes, 1 mirror, 2 clamp.
 */
void Textload_BindEffectFrame(void *resource, unsigned int frame, unsigned int scaleS, unsigned int scaleT, unsigned int wrap);

/**
 * Makes the following draws fade through frames of the texture resource that is bound, where animated textures fade. The next
 * texture that is bound ends it.
 * @param resource Cache handle of the texture resource.
 * @param play The play, its images frame indices.
 */
void Textload_PlayEffectFrames(void *resource, const R_ImagePlay *play);

/**
 * Tells whether a frame of a texture resource holds no picture: every texel has one value.
 * @param resource Cache handle of the texture resource.
 * @param frame Frame index.
 * @return True for a frame of one value.
 */
bool Textload_FrameBlank(void *resource, unsigned int frame);

/**
 * Binds one frame and palette of a texture resource as the effect texture.
 * @param resource Cache handle of the texture resource.
 * @param frame Frame index.
 * @param palette Palette index.
 * @param scaleS Tile width in texels the vertex s coordinates are measured on.
 * @param scaleT Tile height in texels the vertex t coordinates are measured on.
 * @param wrapS Wrap bits of s, 1 mirror, 2 clamp.
 * @param wrapT Wrap bits of t, 1 mirror, 2 clamp.
 */
void Textload_BindMaterialFrame(void *resource, unsigned int frame, unsigned int palette, unsigned int scaleS,
                                unsigned int scaleT, unsigned int wrapS, unsigned int wrapT);

/**
 * Resets the effect state: no blend, depth tested, hard ends, white prim, white env, R_MIX_MODULATE, no texture, identity matrix.
 */
void Effect_Begin(void);

/**
 * Sets the blend of the following draws.
 * @param blend One of the R_BlendMode values.
 */
void Effect_SetBlend(R_BlendMode blend);

/**
 * Makes the following draws fade before they touch a solid surface of the scene. They must test depth, and blend by alpha or add
 * their light.
 * @param range How far before the surface the fade starts, in world units (r_soft.h), 0 for a hard end.
 */
void Effect_SetSoft(float range);

/**
 * Turns depth testing of the following draws on or off.
 * @param on True to depth test.
 */
void Effect_SetZbuffer(bool on);

/**
 * Sets how the following draws mix the texel, the vertex colour and the two colours.
 * @param mix One of the R_ColorMix values.
 */
void Effect_SetMix(R_ColorMix mix);

/**
 * Sets the primitive colour the mix reads.
 * @param r Red byte.
 * @param g Green byte.
 * @param b Blue byte.
 * @param a Alpha byte.
 */
void Effect_SetPrim(unsigned int r, unsigned int g, unsigned int b, unsigned int a);

/**
 * Sets the environment colour, the dark end of the duotone mixes.
 * @param r Red byte.
 * @param g Green byte.
 * @param b Blue byte.
 * @param a Alpha byte.
 */
void Effect_SetEnv(unsigned int r, unsigned int g, unsigned int b, unsigned int a);

/**
 * Chooses where vertex colour comes from.
 * @param vertex True to shade with each vertex record's colour, false to shade with white.
 */
void Effect_SetVertexColor(bool vertex);

/**
 * Sets the interpolation owner of the following draws.
 * @param owner Stable key of the thing drawn, such as the effect's address.
 */
void Effect_SetOwner(uint64_t owner);

/**
 * Sets the model view matrix the following draws are placed by. Vertices reach the renderer in view space.
 * @param matrix One packed matrix record, 64 bytes.
 */
void Effect_SetModelview(const void *matrix);

/**
 * Selects no texture for the following draws.
 */
void Effect_SetUntextured(void);

/**
 * Selects an intensity texture, one byte per texel, as the effect texture.
 * @param texels Intensity bytes, row 0 on top.
 * @param width Width in texels.
 * @param height Height in texels.
 */
void Effect_SetIntensity(const uint8_t *texels, uint32_t width, uint32_t height);

/**
 * Selects a texture frame by its pack keys as the effect texture.
 * @param frame_key Frame key of the world texture.
 * @param palette_key Palette key, 0 for a texture without a palette.
 * @param wrapS Wrap bits of s, 1 mirror, 2 clamp.
 * @param wrapT Wrap bits of t, 1 mirror, 2 clamp.
 * @param scaleS The gSPTexture scale of s that multiplies the vertex coordinates, u0.16 with 65536 as one.
 * @param scaleT The gSPTexture scale of t.
 */
void Effect_SetTextureKeys(uint64_t frame_key, uint64_t palette_key, unsigned int wrapS, unsigned int wrapT,
                           unsigned int scaleS, unsigned int scaleT);

/**
 * Makes the following draws fade through registered textures of the size of the effect texture, where animated textures fade.
 * Selecting another effect texture ends it.
 * @param play The play, its images registered textures.
 */
void Effect_SetPlay(const R_ImagePlay *play);

/**
 * Sets a factor applied to the vertex texture coordinates of the following draws.
 * @param scaleS Factor in s, 65536 is one.
 * @param scaleT Factor in t, 65536 is one.
 */
void Effect_SetUvScale(unsigned int scaleS, unsigned int scaleT);

/**
 * Draws indexed triangles of vertex records.
 * @param records Vertex records, EFFECT_VERTEX_BYTES each.
 * @param count Number of records.
 * @param indices Triangle list into records.
 * @param index_count Number of indices, a multiple of three.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Effect_DrawTriangles(const void *records, uint32_t count, const uint16_t *indices, uint32_t index_count);

/**
 * Draws the shared four vertex quad of a particle or marker, two triangles.
 * @param records Four vertex records.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Effect_DrawQuad(const void *records);

/**
 * Draws one ribbon segment between two rows of vertex records.
 * @param first First row of count records.
 * @param second Second row of count records.
 * @param matrix_first Matrix placing the first row.
 * @param matrix_second Matrix placing the second row.
 * @param count Records per row.
 * @param closed True when the last record of a row joins the first.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Effect_DrawRibbon(const void *first, const void *second, const void *matrix_first, const void *matrix_second,
                      uint32_t count, bool closed);

/**
 * Sets the player view a following model draw belongs to.
 * @param player Zero based player view.
 * @param projection 16 floats, the projection with any model transform folded in.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Effect_ViewSet(int player, const float *projection);

/**
 * Stops the game when an effect draw failed. An effect has no fallback.
 * @param status Return code of the draw to check.
 */
static inline void Effect_Check(int status) {
    if (status < 0)
        abort();
}

#endif
