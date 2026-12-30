/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Native in-match 2D HUD renderer API replacing R_QueueFill, Texrect, Span, and R_Mark.
 */
#ifndef R_HUD_H
#define R_HUD_H

#include <stdint.h>

#include "motech/status.h"
#include "renderer/r_model.h"
#include "renderer/r_public.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Textured 2D quad in view pixels with normalized UV coordinates.
 */
typedef struct R_Quad {
    float x0;
    float y0;
    float x1;
    float y1;
    float u0;
    float v0;
    float u1;
    float v1;
} R_Quad;

/**
 * Releases retired HUD segments from the previous frame. Called once per frame from R_FrameBegin and on shutdown.
 */
void R_HudFrameBegin(void);

/**
 * Opens an in-match 2D HUD pass for one player viewport.
 * @param player Zero-based player index.
 * @param view Target viewport in window pixels.
 * @return MOTECH_OK or MOTECH_ERR_INVALID.
 */
int R_HudBegin(int player, const R_Viewport *view);

/**
 * Closes the active HUD pass and submits its draw commands through R_FramePass.
 * @return MOTECH_OK or MOTECH_ERR_CONTRACT when no HUD pass is open.
 */
int R_HudEnd(void);

/**
 * Clears the depth buffer inside the active HUD viewport (for 3D HUD weapon overlays).
 * @return MOTECH_OK or MOTECH_ERR_CONTRACT.
 */
int R_HudDepthClear(void);

/**
 * Emits a solid color rectangle in active view pixels.
 * @param x0 Left edge in view pixels.
 * @param y0 Top edge in view pixels.
 * @param x1 Right edge in view pixels.
 * @param y1 Bottom edge in view pixels.
 * @param rgba Red, green, blue, and alpha bytes.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_HudFill(float x0, float y0, float x1, float y1, const uint8_t rgba[4]);

/**
 * Emits a textured quad in active view pixels.
 * @param texture Registered texture handle.
 * @param quad Destination rectangle and UV bounds.
 * @param rgba Tint color and alpha bytes.
 * @param blend Blend mode for the quad.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_HudImage(R_TextureHandle texture, const R_Quad *quad, const uint8_t rgba[4], R_BlendMode blend);

/**
 * Emits a whole 2D picture in active view pixels, alpha blended.
 * @behavior Samples it by R_FILTER_PICTURE, so the three point texture filter never applies to it.
 * @param texture Registered texture handle of the picture.
 * @param quad Destination rectangle and UV bounds.
 * @param rgba Tint color and alpha bytes.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_HudPicture(R_TextureHandle texture, const R_Quad *quad, const uint8_t rgba[4]);

/**
 * Emits a picture of an animation as R_HudPicture does. While animated images fade (R_ModelTextureInterpSet) every picture
 * of the frame shows its own part of the way through the play, and else the texture shows whole.
 * @param texture Registered texture handle of the picture the animation stands on.
 * @param play The registered textures it runs through, all of one size, with a rate over 0.
 * @param quad Destination rectangle and UV bounds.
 * @param rgba Tint color and alpha bytes.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_HudPicturePlay(R_TextureHandle texture, const R_ImagePlay *play, const R_Quad *quad, const uint8_t rgba[4]);

/**
 * Registers the texture of one glyph the font cache holds, before any text shows it. It needs no open HUD pass.
 * @param language The game's text language, which picks its font.
 * @param code Unicode scalar value of the character.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a glyph the font cache lacks, or MOTECH_ERR_NOMEM.
 */
int R_HudGlyphRegister(int language, unsigned code);

/**
 * Emits fractional-kerning UTF-8 HUD text in active view pixels.
 * @param utf8 Null-terminated UTF-8 text string.
 * @param x Left origin in view pixels.
 * @param y Top origin in view pixels.
 * @param scale Uniform glyph scale factor.
 * @param rgba Text color and alpha bytes.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_HudText(const char *utf8, float x, float y, float scale, const uint8_t rgba[4]);

/**
 * Emits fractional-kerning UTF-8 HUD text in active view pixels with independent horizontal and vertical scales.
 * @param utf8 Null-terminated UTF-8 text string.
 * @param x Left origin in view pixels.
 * @param y Top origin in view pixels.
 * @param scale_x Horizontal glyph scale factor.
 * @param scale_y Vertical glyph scale factor.
 * @param rgba Text color and alpha bytes.
 * @return MOTECH_OK or a negative MoTechStatus error code.
 */
int R_HudTextXY(const char *utf8, float x, float y, float scale_x, float scale_y, const uint8_t rgba[4]);

#ifdef __cplusplus
}
#endif

#endif
