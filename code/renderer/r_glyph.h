/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_GLYPH_H
#define R_GLYPH_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * The destination rectangle of one glyph in view pixels. The rectangle is exact: it is never rounded to quarter pixels,
 * so the glyphs of one number keep one width and sit one fractional advance apart.
 */
typedef struct {
    float x, y, w, h;
} R_Glyph;

/**
 * Writes the rectangle of a glyph as x, y, width and height.
 * @param glyph Glyph placement to read.
 * @param out Receives x, y, w and h in that order, all zero without a glyph. A NULL out does nothing.
 */
void R_GlyphQuadRect(const R_Glyph *glyph, float out[4]);

/**
 * The fractional advance of one glyph: its cell width in texels times the text scale, with no rounding.
 * @param cell_width Glyph cell width in texels.
 * @param scale Uniform text scale.
 * @return The pen travel in view pixels.
 */
float R_GlyphAdvance(int32_t cell_width, float scale);

/**
 * Expands a 4 bit intensity image to RGBA8: the 4 bit intensity i becomes i * 17 in all four channels, as the interpreter
 * imports an I4 texel. Rows run top to bottom, two texels a byte, the high nibble first.
 * @param texels Packed I4 texels.
 * @param width Image width in texels.
 * @param height Image height in texels.
 * @param out Receives width * height * 4 bytes.
 * @return 1 on success, 0 when a pointer is NULL or the size is empty or past the address space.
 */
int R_GlyphExpandI4(const uint8_t *texels, int32_t width, int32_t height, uint8_t *out);

/**
 * How dark the drop shadow of a glyph is, 0 to 0.65: the guest's sprite strength (0.28) times the fade the combiner gives
 * the texture's alpha (the environment alpha). A black pass, primitive and environment both black, has no shadow of its
 * own, so it is 0. This is Compute2DShadowStrength of the interpreter for a non menu font sprite.
 * @param prim Primitive color red, green and blue bytes.
 * @param env Environment color red, green and blue bytes.
 * @param env_alpha Environment alpha byte.
 * @return Shadow strength in 0 to 0.65.
 */
float R_GlyphShadowStrength(const uint8_t prim[3], const uint8_t env[3], uint8_t env_alpha);

#ifdef __cplusplus
}
#endif

#endif
