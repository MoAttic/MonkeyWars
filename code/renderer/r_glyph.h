/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef R_GLYPH_H
#define R_GLYPH_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const uint8_t *texels;
    int32_t width, height;
    float x, y, w, h;
    float ref_width, ref_height;
    uint32_t rgba;
} R_Glyph;

void R_GlyphQuadRect(const R_Glyph *glyph, float out[4]);

uint64_t R_GlyphSubmit(const R_Glyph *glyph);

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
