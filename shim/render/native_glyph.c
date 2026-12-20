/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "render/native_glyph.h"

int n64c_native_glyph_mode;
uint64_t (*n64c_glyph_native_submit)(const N64cGlyphSubmit *glyph);

int n64c_glyph_rect_drawable(int32_t xl, int32_t yl, int32_t xh, int32_t yh) {
    return xh > xl && yh > yl;
}

int n64c_glyph_expand_i4(const uint8_t *texels, int32_t width, int32_t height, uint8_t *out) {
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

float n64c_glyph_shadow_strength(const uint8_t prim[3], const uint8_t env[3], uint8_t env_alpha) {
    const int black = !prim[0] && !prim[1] && !prim[2] && !env[0] && !env[1] && !env[2];
    const float fade = (float)env_alpha / 255.0f;
    if (black || fade <= 0.01f)
        return 0.0f;
    const float strength = 0.28f * fade;
    return strength > 0.65f ? 0.65f : strength;
}
