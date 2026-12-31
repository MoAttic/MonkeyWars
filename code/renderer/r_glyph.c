/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "renderer/r_glyph.h"

/**
 * Writes the rectangle of a glyph as x, y, width and height.
 * @param glyph Glyph placement to read.
 * @param out Receives x, y, w and h in that order, all zero without a glyph.
 */
void R_GlyphQuadRect(const R_Glyph *glyph, float out[4]) {
    if (!out)
        return;
    if (!glyph) {
        out[0] = out[1] = out[2] = out[3] = 0.0f;
        return;
    }
    out[0] = glyph->x;
    out[1] = glyph->y;
    out[2] = glyph->w;
    out[3] = glyph->h;
}

/**
 * The fractional advance of one glyph: its cell width in texels times the text scale, with no rounding.
 * @param cell_width Glyph cell width in texels.
 * @param scale Uniform text scale.
 * @return The pen travel in view pixels.
 */
float R_GlyphAdvance(int32_t cell_width, float scale) { return (float)cell_width * scale; }

/**
 * Expands a 4 bit intensity image to RGBA8.
 * @param texels Packed I4 texels.
 * @param width Image width in texels.
 * @param height Image height in texels.
 * @param out Receives width * height * 4 bytes.
 * @return 1 on success, 0 when a pointer is NULL or the size is empty.
 */
int R_GlyphExpandI4(const uint8_t *texels, int32_t width, int32_t height, uint8_t *out) {
    if (!texels || !out || width <= 0)
        return 0;
    if (height <= 0 || (size_t)width > SIZE_MAX / 4u / (size_t)height)
        return 0;
    for (int32_t y = 0; y < height; ++y)
        for (int32_t x = 0; x < width; ++x) {
            const size_t index = (size_t)y * (size_t)width + (size_t)x;
            const unsigned byte = texels[index >> 1u];
            const unsigned level = (index & 1u) ? byte & 0xfu : byte >> 4u;
            const uint8_t value = (uint8_t)(level * 17u);
            uint8_t *pixel = out + index * 4u;
            pixel[0] = pixel[1] = pixel[2] = pixel[3] = value;
        }
    return 1;
}

/**
 * How dark the drop shadow of a glyph is.
 * @param prim Primitive color red, green and blue bytes.
 * @param env Environment color red, green and blue bytes.
 * @param env_alpha Environment alpha byte.
 * @return Shadow strength in 0 to 0.65.
 */
float R_GlyphShadowStrength(const uint8_t prim[3], const uint8_t env[3], uint8_t env_alpha) {
    if (!prim || !env)
        return 0.0f;
    const bool prim_black = !prim[0] && !prim[1] && !prim[2];
    const bool env_black = !env[0] && !env[1] && !env[2];
    const int black = prim_black && env_black;
    const float fade = (float)env_alpha / 255.0f;
    if (black || fade <= 0.01f)
        return 0.0f;
    const float strength = 0.28f * fade;
    return strength > 0.65f ? 0.65f : strength;
}
