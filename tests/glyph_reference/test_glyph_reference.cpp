// SPDX-License-Identifier: GPL-3.0-or-later
// A menu glyph as the game draws it (OnScreen_SetupTextRendering and OnScreen_DrawScaledIntensityTexture): a 4 bit
// intensity image drawn by a texture rectangle under combiner 26 and blend preset 21. The picture it makes is the primitive
// colour at a coverage, over its drop shadow, blended over the background and held in the 5 bit surface. This test builds
// that picture on the CPU from the image alone and compares every pixel with the picture the interpreter drew, recorded once
// in glyph_golden.h. It runs no renderer.
#include "render/native_2d_enhance.h"
#include "glyph_golden.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {

// The 16 by 8 intensity image the golden pictures were drawn from: intensity 1 to 15 rising across and down.
constexpr uint32_t kTexW = 16, kTexH = 8;

uint32_t intensity(uint32_t x, uint32_t y)
{
    return std::min(15u, x + y + 1u);
}

// What the game surface returns for an 8 bit channel: the top 5 bits, spread back over 0..255 (RGBA 5551).
int surface_value(float channel)
{
    const int v8 = (int)std::lround(std::clamp(channel, 0.0f, 1.0f) * 255.0f);
    const int v5 = v8 >> 3;
    return v5 << 3 | v5 >> 2;
}

} // namespace

int main()
{
    // The image as the interpreter imports an I4 texel: the intensity in all four channels, as floats.
    std::vector<float> texels((size_t)kTexW * kTexH * 4);
    for (uint32_t y = 0; y < kTexH; ++y)
        for (uint32_t x = 0; x < kTexW; ++x)
            for (int c = 0; c < 4; ++c)
                texels[((size_t)y * kTexW + x) * 4 + c] = (float)(intensity(x, y) * 17u) / 255.0f;

    int failures = 0;
    for (const GlyphGolden& g : kGlyphGoldens) {
        // The picture's region: two pixels around a glyph of 16 by 8 texels drawn at the scale.
        const uint32_t width = kTexW * g.scale, height = kTexH * g.scale;
        const uint32_t cols = width + 4, rows = height + 4;
        if ((uint32_t)g.cols != cols || (uint32_t)g.rows != rows) {
            std::fprintf(stderr, "FAIL: %s golden size\n", g.name);
            ++failures;
            continue;
        }
        const float step = 1.0f / (float)g.scale; // texels a pixel
        const float fade = (float)g.env_alpha / 255.0f;
        // The shadow strength of a menu glyph: none for a black pass, else the sprite value times the fade.
        const bool black = g.prim[0] == 0 && g.prim[1] == 0 && g.prim[2] == 0 && g.env[0] == 0 && g.env[1] == 0 &&
                           g.env[2] == 0;
        const float strength = black || fade <= 0.01f ? 0.0f : std::min(0.65f, N64c::Native::k2dSpriteShadowStrength * fade);
        const float bg[3] = {40.0f / 255.0f, 90.0f / 255.0f, 160.0f / 255.0f};
        unsigned worst = 0, ties = 0, over = 0;
        for (uint32_t row = 0; row < rows; ++row)
            for (uint32_t col = 0; col < cols; ++col) {
                float out[3] = {bg[0], bg[1], bg[2]};
                const int gx = (int)col - 2, gy = (int)row - 2; // pixel inside the glyph when 0..width, 0..height
                if (gx >= 0 && gy >= 0 && (uint32_t)gx < width && (uint32_t)gy < height) {
                    const float u = ((float)gx + 0.5f) * step / (float)kTexW;
                    const float v = ((float)gy + 0.5f) * step / (float)kTexH;
                    const float du = step / (float)kTexW, dv = step / (float)kTexH;
                    const float coverage =
                        N64c::Native::Sample2DCleanCpu(texels.data(), kTexW, kTexH, kTexW, kTexH, u, v, du, dv)[3];
                    float shadow = 0.0f;
                    if (strength > 0.001f && coverage < 0.999f)
                        shadow = N64c::Native::DropShadowAlphaCpu(texels.data(), kTexW, kTexH, kTexW, kTexH, u, v) * strength *
                                 (1.0f - coverage);
                    const float fg = coverage * fade;
                    const float out_a = std::min(fg + shadow, 1.0f);
                    for (int c = 0; c < 3; ++c) {
                        const float prim = (float)g.prim[c] / 255.0f;
                        const float rgb = out_a > 1e-4f ? std::clamp(prim * fg / out_a, 0.0f, 1.0f) : 0.0f;
                        out[c] = bg[c] * (1.0f - out_a) + rgb * out_a;
                    }
                }
                const uint32_t want = g.pixels[(size_t)row * cols + col]; // blue, green, red from the top byte down
                const int want_c[3] = {(int)(want & 0xff), (int)(want >> 8 & 0xff), (int)(want >> 16 & 0xff)};
                for (int c = 0; c < 3; ++c) {
                    const unsigned d = (unsigned)std::abs(surface_value(out[c]) - want_c[c]);
                    worst = std::max(worst, d);
                    ties += d != 0;
                    over += d > 9; // one 5 bit step reads back as 8 or 9 levels (the spread adds 1 on some steps)
                }
            }
        const unsigned total = rows * cols * 3;
        std::printf("glyph reference %s: channels off %u of %u, past one 5 bit step %u, worst %u\n", g.name, ties, total,
                    over, worst);
        // A rounding tie moves a value by one step. Two steps or more is a different picture. The GPU interpreter and this
        // CPU model round float edges differently, so up to 12% of channels may sit one step apart (scale three, with the
        // most blended edge pixels, measures 9.8%).
        if (over != 0 || ties * 100u > total * 12u) {
            std::fprintf(stderr, "FAIL: %s\n", g.name);
            ++failures;
        }
    }
    return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
