/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The CPU reference of the clean 2D sampling, the half texel bounds and the procedural drop shadow of a menu glyph or
 * sprite: pure float math with no renderer, shader or GL state, so a test reads the pixels a native draw has to match.
 * It lives in N64c::Native, apart from the interpreter's own copy in N64c, so one translation unit may include both. */
#ifndef N64C_NATIVE_2D_ENHANCE_H
#define N64C_NATIVE_2D_ENHANCE_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace N64c::Native {

inline constexpr float k2dMenuTextShadowStrength = 0.42f;
inline constexpr float k2dSpriteShadowStrength = 0.28f;
inline constexpr float k2dShadowOffsetX = 0.85f;
inline constexpr float k2dShadowOffsetY = 0.95f;

// Smooth Hermite ramp for subtle sharp-bilinear upscaling.
// Keeps texel cores crisp while smoothly anti-aliasing texel boundaries across ~1.5 screen pixels
// (bounded to [0.22, 0.50] texel half-width) to visibly reduce staircase blockiness without mushy blur.
inline float CleanUpscaleWeight(float frac, float df)
{
    const float f = std::clamp(frac, 0.0f, 1.0f);
    const float edge = std::clamp(std::max(df, 1e-4f) * 1.5f, 0.22f, 0.50f);
    const float e0 = 0.5f - edge;
    const float e1 = 0.5f + edge;
    const float t = std::clamp((f - e0) / (e1 - e0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

// Compute strict half-texel UV bounds [min, max] for a texture of extent tex_size with active tile_size.
inline std::array<float, 2> HalfTexelBounds(uint32_t tex_size, uint32_t tile_size)
{
    if (tex_size == 0)
        return {0.0f, -1.0f};
    const uint32_t active = (tile_size > 0 && tile_size < tex_size) ? tile_size : tex_size;
    const float inv = 1.0f / (float)tex_size;
    const float lo = 0.5f * inv;
    const float hi = std::max(lo, ((float)active - 0.5f) * inv);
    return {lo, hi};
}

inline float ClampHalfTexelUv(float uv, uint32_t tex_size, uint32_t tile_size)
{
    const auto b = HalfTexelBounds(tex_size, tile_size);
    if (b[1] < b[0])
        return uv;
    return std::clamp(uv, b[0], b[1]);
}

// Premultiplied-alpha sharp-bilinear CPU reference matching n64cSample2DClean in GLSL.
// Texels are RGBA floats in [0, 1], layout stride * height, with valid active area tile_w x tile_h.
inline std::array<float, 4> Sample2DCleanCpu(const float* rgba, uint32_t tex_w, uint32_t tex_h,
                                             uint32_t tile_w, uint32_t tile_h,
                                             float u, float v, float du, float dv)
{
    if (!rgba || !tex_w || !tex_h)
        return {0.0f, 0.0f, 0.0f, 0.0f};
    const auto bx = HalfTexelBounds(tex_w, tile_w);
    const auto by = HalfTexelBounds(tex_h, tile_h);
    const float cu = std::clamp(u, bx[0], bx[1]);
    const float cv = std::clamp(v, by[0], by[1]);
    const float px = cu * (float)tex_w - 0.5f;
    const float py = cv * (float)tex_h - 0.5f;
    const float i0x = std::floor(px);
    const float i0y = std::floor(py);
    const float wx = CleanUpscaleWeight(px - i0x, du * (float)tex_w);
    const float wy = CleanUpscaleWeight(py - i0y, dv * (float)tex_h);

    const auto fetch = [&](float tx, float ty) -> std::array<float, 4> {
        const float su = std::clamp((tx + 0.5f) / (float)tex_w, bx[0], bx[1]);
        const float sv = std::clamp((ty + 0.5f) / (float)tex_h, by[0], by[1]);
        const uint32_t ix = (uint32_t)std::clamp((int)std::floor(su * (float)tex_w), 0, (int)tex_w - 1);
        const uint32_t iy = (uint32_t)std::clamp((int)std::floor(sv * (float)tex_h), 0, (int)tex_h - 1);
        const size_t off = ((size_t)iy * tex_w + ix) * 4u;
        return {rgba[off + 0], rgba[off + 1], rgba[off + 2], rgba[off + 3]};
    };
    const auto c00 = fetch(i0x, i0y);
    const auto c10 = fetch(i0x + 1.0f, i0y);
    const auto c01 = fetch(i0x, i0y + 1.0f);
    const auto c11 = fetch(i0x + 1.0f, i0y + 1.0f);

    auto lerp = [](float a, float b, float t) { return a + (b - a) * t; };
    const float a = lerp(lerp(c00[3], c10[3], wx), lerp(c01[3], c11[3], wx), wy);
    std::array<float, 3> premul{};
    for (int k = 0; k < 3; ++k) {
        const float r0 = lerp(c00[k] * c00[3], c10[k] * c10[3], wx);
        const float r1 = lerp(c01[k] * c01[3], c11[k] * c11[3], wx);
        premul[k] = lerp(r0, r1, wy);
    }
    if (a <= 1e-4f)
        return {0.0f, 0.0f, 0.0f, 0.0f};
    return {std::clamp(premul[0] / a, 0.0f, 1.0f),
            std::clamp(premul[1] / a, 0.0f, 1.0f),
            std::clamp(premul[2] / a, 0.0f, 1.0f),
            std::clamp(a, 0.0f, 1.0f)};
}

// Smooth 2-tap procedural drop shadow alpha CPU reference matching n64cSample2DDropShadow in GLSL on clamped axes.
// A tap above or left of the tile reads the tile's edge, as the clamped texture does: a large image the cartridge
// draws as strips (Combine_DrawTextureRectangleChunks) then shadows its first rows from the edge it continues, never
// from empty space, so no strip starts with a band the strip above it does not have.
inline float DropShadowAlphaCpu(const float* rgba, uint32_t tex_w, uint32_t tex_h,
                                uint32_t tile_w, uint32_t tile_h,
                                float u, float v, float off_x = k2dShadowOffsetX, float off_y = k2dShadowOffsetY)
{
    if (!rgba || !tex_w || !tex_h)
        return 0.0f;
    const auto sample_alpha = [&](float su, float sv) -> float {
        return Sample2DCleanCpu(rgba, tex_w, tex_h, tile_w, tile_h, su, sv, 0.25f / (float)tex_w,
                                0.25f / (float)tex_h)[3];
    };
    const float s1 = sample_alpha(u - off_x / (float)tex_w, v - off_y / (float)tex_h);
    const float s2 = sample_alpha(u - (off_x * 1.55f) / (float)tex_w, v - (off_y * 1.55f) / (float)tex_h);
    return std::clamp(s1 * 0.65f + s2 * 0.35f, 0.0f, 1.0f);
}

// The combined texel (fg, already faded by the combiner) over its dark procedural shadow (0, 0, 0, shadow_a), where
// coverage is the texture's own alpha at the pixel. The sprite hides its shadow where the texture covers it, as a
// layer and its shadow faded together would: an opaque texture drawn at prim alpha 110 keeps exactly its faded
// colour, and only the texture's transparent texels show the shadow. With coverage equal to fg's alpha (an unfaded
// sprite) this is foreground OVER shadow.
inline std::array<float, 4> CompositeOverShadow(const std::array<float, 4>& fg, float shadow_a, float coverage)
{
    const float sa = std::clamp(shadow_a, 0.0f, 1.0f) * (1.0f - std::clamp(coverage, 0.0f, 1.0f));
    const float fa = std::clamp(fg[3], 0.0f, 1.0f);
    const float out_a = std::min(fa + sa, 1.0f);
    if (out_a <= 1e-4f)
        return {0.0f, 0.0f, 0.0f, 0.0f};
    return {std::clamp((fg[0] * fa) / out_a, 0.0f, 1.0f),
            std::clamp((fg[1] * fa) / out_a, 0.0f, 1.0f),
            std::clamp((fg[2] * fa) / out_a, 0.0f, 1.0f),
            std::clamp(out_a, 0.0f, 1.0f)};
}

} // namespace N64c::Native

#endif
