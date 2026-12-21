/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_glyph.h"

int R_GlyphMode;
uint64_t (*R_GlyphSubmit)(const R_GlyphSubmitFn *glyph);

void R_GlyphQuadRect(const R_GlyphSubmitFn *glyph, float out[4]) {
    if (glyph->fw > 0.0f && glyph->fh > 0.0f) {
        out[0] = glyph->fx;
        out[1] = glyph->fy;
        out[2] = glyph->fw;
        out[3] = glyph->fh;
        return;
    }
    out[0] = (float)glyph->xl / 4.0f;
    out[1] = (float)glyph->yl / 4.0f;
    out[2] = (float)(glyph->xh - glyph->xl) / 4.0f;
    out[3] = (float)(glyph->yh - glyph->yl) / 4.0f;
}

int R_GlyphExpandI4(const uint8_t *texels, int32_t width, int32_t height, uint8_t *out) {
    if (!texels || !out || width <= 0 || height <= 0)
        return 0;
    for (int32_t y = 0; y < height; ++y)
        for (int32_t x = 0; x < width; ++x) {
            const size_t index = (size_t)y * (size_t)width + (size_t)x;
            const uint8_t byte = texels[index >> 1];
            const uint8_t level = (index & 1u) ? (uint8_t)(byte & 0xf) : (uint8_t)(byte >> 4);
            const uint8_t value = (uint8_t)(level * 17u);
            uint8_t *pixel = out + index * 4u;
            pixel[0] = pixel[1] = pixel[2] = pixel[3] = value;
        }
    return 1;
}

float R_GlyphShadowStrength(const uint8_t prim[3], const uint8_t env[3], uint8_t env_alpha) {
    const int black = !prim[0] && !prim[1] && !prim[2] && !env[0] && !env[1] && !env[2];
    const float fade = (float)env_alpha / 255.0f;
    if (black || fade <= 0.01f)
        return 0.0f;
    const float strength = 0.28f * fade;
    return strength > 0.65f ? 0.65f : strength;
}
