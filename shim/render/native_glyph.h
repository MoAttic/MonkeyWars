/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_NATIVE_GLYPH_H
#define N64C_NATIVE_GLYPH_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The native draw of a text glyph, behind the r_nativeGlyph setting (n64c_native_glyph_mode).
 * 0 keeps the guest's glyph commands alone, which is the picture the hashes cover.
 * 1 also submits the native draw after the guest's, to read the two pictures side by side.
 * 2 draws the native glyph in place of the guest's.
 * A glyph the native draw cannot match exactly keeps its guest commands in every mode (see N64cGlyphSubmit). */
extern int n64c_native_glyph_mode;

/* One glyph as OnScreen_DrawScaledIntensityTexture draws it under the text setup (combiner 26, blend preset 21): a 4 bit
 * intensity image on a texture rectangle, coloured by the primitive colour and faded by the environment alpha.
 * The rectangle edges are the guest's own, in the RDP's screen in quarter pixels (10.2), and dsdx and dtdy its texture
 * steps per pixel (s5.10), so the native quad covers what the guest's rectangle covers.
 * The native draw takes an image of any width, read as packed texels. The guest reads a width that is not a multiple of 16
 * at a row stride of 8 bytes, which smears the rows (an old N64 quirk the native draw does not reproduce). It still
 * declines on a widescreen picture, where the interpreter places the rectangle by its own rules. */
typedef struct {
    const uint8_t *texels; /* the image as the cartridge stores it: two texels a byte, the high nibble first */
    int32_t width, height;
    int32_t xl, yl, xh, yh;
    int32_t dsdx, dtdy;
    uint8_t prim[3];
    uint8_t env[3];
    uint8_t env_alpha;
    int32_t ref_width, ref_height; /* the colour image the rectangle is in, in pixels (0 for the 320 by 240 screen) */
} N64cGlyphSubmit;

/* Whether a glyph rectangle (quarter pixels of the colour image, the RDP's 10.2 edges) covers any pixel and so goes to the
 * native draw. Any edge the colour image holds is drawn: a glyph past 256 pixels across a 480 by 360 match picture is as
 * native as one at its left edge. No guest path draws a glyph the native draw declines, so a bound here cuts the text. */
static inline int n64c_glyph_rect_drawable(int32_t xl, int32_t yl, int32_t xh, int32_t yh) {
    return xh > xl && yh > yl;
}

/* The renderer sets it when it opens. It is null in the game's own unit tests. The submit returns the id of a stored draw
 * (render/native_render.h) or 0 when the glyph is not drawn natively. */
extern uint64_t (*n64c_glyph_native_submit)(const N64cGlyphSubmit *glyph);

/* The image as RGBA8, rows top to bottom: the 4 bit intensity i becomes i * 17 in all four channels, as the interpreter
 * imports an I4 texel. out holds width * height * 4 bytes. False when the size is empty. */
int n64c_glyph_expand_i4(const uint8_t *texels, int32_t width, int32_t height, uint8_t *out);

/* How dark the drop shadow of a glyph is, 0 to 0.65: the guest's sprite strength (0.28) times the fade the combiner gives
 * the texture's alpha (the environment alpha). A black pass, primitive and environment both black, has no shadow of its
 * own, so it is 0. This is Compute2DShadowStrength of the interpreter for a non menu font sprite. */
float n64c_glyph_shadow_strength(const uint8_t prim[3], const uint8_t env[3], uint8_t env_alpha);

#ifdef __cplusplus
}
#endif

#endif
