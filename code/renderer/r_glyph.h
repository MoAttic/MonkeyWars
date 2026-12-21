/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_GLYPH_H
#define R_GLYPH_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The native draw of a text glyph, behind the r_nativeGlyph setting (R_GlyphMode).
 * 0 keeps the guest's glyph commands alone, which is the picture the hashes cover.
 * 1 also submits the native draw after the guest's, to read the two pictures side by side.
 * 2 draws the native glyph in place of the guest's.
 * A glyph the native draw cannot match exactly keeps its guest commands in every mode (see R_GlyphSubmitFn). */
extern int R_GlyphMode;

/* One glyph as OnScreen_DrawScaledIntensityTexture draws it under the text setup (combiner 26, blend preset 21): a 4 bit
 * intensity image on a texture rectangle, coloured by the primitive colour and faded by the environment alpha.
 * The rectangle edges are the guest's own, in the RDP's screen in quarter pixels (10.2), and dsdx and dtdy its texture
 * steps per pixel (s5.10), so the native quad covers what the guest's rectangle covers.
 * The native draw takes an image of any width, read as packed texels. The guest reads a width that is not a multiple of 16
 * at a row stride of 8 bytes, which smears the rows (an old N64 quirk the native draw does not reproduce). It still
 * draws on a widescreen picture too: the rectangle is laid out on the colour image it was drawn on (ref_width by ref_height,
 * wider than 4:3 in widescreen), so the quad keeps the HUD aspect and anchoring the guest gave it. */
typedef struct {
    const uint8_t *texels; /* the image as the cartridge stores it: two texels a byte, the high nibble first */
    int32_t width, height;
    int32_t xl, yl, xh, yh;
    int32_t dsdx, dtdy;
    uint8_t prim[3];
    uint8_t env[3];
    uint8_t env_alpha;
    int32_t ref_width, ref_height; /* the colour image the rectangle is in, in pixels (0 for the 320 by 240 screen) */
    /* The rectangle before the guest rounds it to quarter pixels, in pixels of the colour image. When fw and fh are set the
     * native quad is this rectangle: a line of digits then keeps the spacing its pen gave it at any output size, where the
     * quarter pixel edges move each glyph by up to an eighth of a pixel and the spacing looks uneven once scaled up. */
    float fx, fy, fw, fh;
} R_GlyphSubmitFn;

/* The native quad of a glyph in pixels of its colour image: x, y, width, height. The exact rectangle when the caller gave
 * one, else the guest's quarter pixel edges. */
void R_GlyphQuadRect(const R_GlyphSubmitFn *glyph, float out[4]);

/* 1 when the renderer draws a glyph natively now: it is installed, so the text path may keep the exact pen where it would
 * otherwise snap each glyph to the guest's rectangle grid. */
int R_GlyphNativeDraws(void);

/* Whether a glyph rectangle (quarter pixels of the colour image, the RDP's 10.2 edges) covers any pixel and so goes to the
 * native draw. Any edge the colour image holds is drawn: a glyph past 256 pixels across a 480 by 360 match picture is as
 * native as one at its left edge. No guest path draws a glyph the native draw declines, so a bound here cuts the text. */
static inline int R_GlyphRectDrawable(int32_t xl, int32_t yl, int32_t xh, int32_t yh) {
    return xh > xl && yh > yl;
}

/* The renderer sets it when it opens. It is null in the game's own unit tests. The submit returns the id of a stored draw
 * (renderer/r_render.h) or 0 when the glyph is not drawn natively. */
extern uint64_t (*R_GlyphSubmit)(const R_GlyphSubmitFn *glyph);

/* The image as RGBA8, rows top to bottom: the 4 bit intensity i becomes i * 17 in all four channels, as the interpreter
 * imports an I4 texel. out holds width * height * 4 bytes. False when the size is empty. */
int R_GlyphExpandI4(const uint8_t *texels, int32_t width, int32_t height, uint8_t *out);

/* How dark the drop shadow of a glyph is, 0 to 0.65: the guest's sprite strength (0.28) times the fade the combiner gives
 * the texture's alpha (the environment alpha). A black pass, primitive and environment both black, has no shadow of its
 * own, so it is 0. This is Compute2DShadowStrength of the interpreter for a non menu font sprite. */
float R_GlyphShadowStrength(const uint8_t prim[3], const uint8_t env[3], uint8_t env_alpha);

#ifdef __cplusplus
}
#endif

#endif
