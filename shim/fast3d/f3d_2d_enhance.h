/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Fast3D OpenGL/GLES3 clean subtle 2D/text upscaling with half-texel UV clamping,
 * premultiplied-alpha edge interpolation, and dynamic procedural drop shadow pass.
 * Used for runtime Fast3D rendering; pure math and
 * shader-patching helpers remain available for unit and offscreen GPU tests. */
#ifndef N64C_F3D_2D_ENHANCE_H
#define N64C_F3D_2D_ENHANCE_H

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace N64c {

inline constexpr float k2dMenuTextShadowStrength = 0.42f;
inline constexpr float k2dSpriteShadowStrength = 0.28f;
inline constexpr float k2dShadowOffsetX = 0.85f;
inline constexpr float k2dShadowOffsetY = 0.95f;

struct Color8 {
    uint8_t r = 255, g = 255, b = 255, a = 255;
};

struct Draw2DState {
    // Per texture slot (0, 1): (u_min, v_min, u_max, v_max).
    // When u_max < u_min (or v_max < v_min), that axis wraps instead of clamping.
    float uv_clamp[8] = {0.0f, 0.0f, -1.0f, -1.0f, 0.0f, 0.0f, -1.0f, -1.0f};
    float shadow_strength = 0.0f;
    float shadow_offset[2] = {k2dShadowOffsetX, k2dShadowOffsetY};
};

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

// Evaluate effective 2D combiner fade alpha assuming TEXEL0.a = 1 and TEXEL1.a = 1.
inline float Eval2DCombinerAlpha(uint64_t combine_mode, bool is_2cyc, Color8 prim, Color8 env)
{
    float comb_a = 1.0f;
    const auto eval_a = [&](uint32_t mux, bool is_c) -> float {
        switch (mux) {
        case 0u:
            return is_c ? 1.0f : comb_a;
        case 1u:
        case 2u:
        case 4u:
            return 1.0f;
        case 3u:
            return prim.a / 255.0f;
        case 5u:
            return env.a / 255.0f;
        case 6u:
            return 1.0f;
        default:
            return 0.0f;
        }
    };
    const uint32_t cycles = is_2cyc ? 2u : 1u;
    for (uint32_t i = 0; i < cycles; ++i) {
        uint32_t aA = (uint32_t)((combine_mode >> (i * 28 + 16)) & 7u);
        uint32_t aB = (uint32_t)((combine_mode >> (i * 28 + 19)) & 7u);
        uint32_t aC = (uint32_t)((combine_mode >> (i * 28 + 22)) & 7u);
        uint32_t aD = (uint32_t)((combine_mode >> (i * 28 + 25)) & 7u);
        if (aA == aB || aC == 7u)
            aA = aB = aC = 7u;
        comb_a = (eval_a(aA, false) - eval_a(aB, false)) * eval_a(aC, true) + eval_a(aD, false);
        comb_a = std::clamp(comb_a, 0.0f, 1.0f);
    }
    return comb_a;
}

// True when the RDP blender mode is additive (B2 == G_BL_1 == 2 in either active cycle).
inline bool IsAdditiveBlendMode(uint32_t other_mode_l, bool is_2cyc)
{
    const uint32_t b2_c1 = (other_mode_l >> 16) & 3u;
    const uint32_t b2_c2 = (other_mode_l >> 18) & 3u;
    return is_2cyc ? (b2_c2 == 2u) : (b2_c1 == 2u);
}

// Compute dynamic procedural drop shadow strength for a 2D textured draw.
// Returns 0 for opaque draws, additive blends, black shadow passes, or fully faded widgets.
inline float Compute2DShadowStrength(bool menu_font, bool is_rect, bool use_alpha, bool has_tex0,
                                     bool is_2cyc, uint64_t combine_mode, uint32_t other_mode_l,
                                     Color8 prim, Color8 env)
{
    if (!use_alpha || !has_tex0 || !is_rect)
        return 0.0f;
    if (IsAdditiveBlendMode(other_mode_l, is_2cyc))
        return 0.0f;
    // Skip dedicated black shadow passes (e.g. OnScreen_DrawTextGlyphs shadow=1 sets prim=0, env=0).
    const bool black_prim = prim.r == 0 && prim.g == 0 && prim.b == 0;
    const bool black_env = env.r == 0 && env.g == 0 && env.b == 0;
    if (!menu_font && black_prim && black_env)
        return 0.0f;
    const float fade_alpha = Eval2DCombinerAlpha(combine_mode, is_2cyc, prim, env);
    if (fade_alpha <= 0.01f)
        return 0.0f;
    const float base = menu_font ? k2dMenuTextShadowStrength : k2dSpriteShadowStrength;
    return std::clamp(base * fade_alpha, 0.0f, 0.65f);
}

// Runtime thread-local state shared between Fast3D Interpreter and GfxRenderingAPIOGL.
inline thread_local bool g_2d_enhance_active = false;
inline thread_local Draw2DState g_2d_state = {};

inline void ResetDraw2DState()
{
    g_2d_enhance_active = false;
    g_2d_state = {};
}

inline bool Draw2DStateChanged(const Draw2DState& next)
{
    for (int i = 0; i < 8; ++i) {
        if (std::fabs(g_2d_state.uv_clamp[i] - next.uv_clamp[i]) > 1e-6f)
            return true;
    }
    if (std::fabs(g_2d_state.shadow_strength - next.shadow_strength) > 1e-4f)
        return true;
    if (std::fabs(g_2d_state.shadow_offset[0] - next.shadow_offset[0]) > 1e-4f ||
        std::fabs(g_2d_state.shadow_offset[1] - next.shadow_offset[1]) > 1e-4f)
        return true;
    return false;
}

inline void ApplyDraw2DState(bool active, const Draw2DState& next)
{
    g_2d_enhance_active = active;
    g_2d_state = active ? next : Draw2DState{};
}

template <class TileArray>
inline Draw2DState MakeDraw2DState(const bool used_textures[2], const uint32_t tex_w[2], const uint32_t tex_h[2],
                                   const uint32_t tile_w[2], const uint32_t tile_h[2],
                                   const TileArray& tiles, const uint32_t effective_tile[2],
                                   bool menu_font, bool is_rect, bool use_alpha, bool is_2cyc,
                                   uint64_t combine_mode, uint32_t other_mode_l,
                                   Color8 prim, Color8 env, bool rect_uv_in_tile_s = true,
                                   bool rect_uv_in_tile_t = true)
{
    Draw2DState state{};
    for (int i = 0; i < 2; ++i) {
        if (!used_textures[i] || tex_w[i] == 0 || tex_h[i] == 0) {
            state.uv_clamp[i * 4 + 0] = 0.0f;
            state.uv_clamp[i * 4 + 1] = 0.0f;
            state.uv_clamp[i * 4 + 2] = -1.0f;
            state.uv_clamp[i * 4 + 3] = -1.0f;
            continue;
        }
        const auto& tile = tiles[effective_tile[i]];
        // Clamp when G_TX_CLAMP is set, when drawing menu fonts, or for single-tile 2D rects
        // whose UVs remain inside the active tile (prevents stride-padding and wrap-edge bleed).
        const bool clamp_s = ((tile.cms & 2u) != 0) || menu_font || (is_rect && rect_uv_in_tile_s);
        const bool clamp_t = ((tile.cmt & 2u) != 0) || menu_font || (is_rect && rect_uv_in_tile_t);
        const auto bx = HalfTexelBounds(tex_w[i], tile_w[i]);
        const auto by = HalfTexelBounds(tex_h[i], tile_h[i]);
        state.uv_clamp[i * 4 + 0] = clamp_s ? bx[0] : 0.0f;
        state.uv_clamp[i * 4 + 1] = clamp_t ? by[0] : 0.0f;
        state.uv_clamp[i * 4 + 2] = clamp_s ? bx[1] : -1.0f;
        state.uv_clamp[i * 4 + 3] = clamp_t ? by[1] : -1.0f;
    }
    state.shadow_strength = Compute2DShadowStrength(menu_font, is_rect, use_alpha, used_textures[0], is_2cyc,
                                                    combine_mode, other_mode_l, prim, env);
    state.shadow_offset[0] = k2dShadowOffsetX;
    state.shadow_offset[1] = k2dShadowOffsetY;
    return state;
}

// Fail fast if Fast3D's shader template changes under the 2D enhancement patch.
[[noreturn]] inline void Enhance2DAnchorMissing(const char* stage)
{
    std::fprintf(stderr, "boot-gl: 2d enhance: the %s shader text has no patch anchor, Fast3D changed under the patch\n",
                 stage);
    std::abort();
}

// Patch a Fast3D fragment shader (GL 1.30 / GL 3.30 / GL 4.10 / GLES 3.00) with:
//   1. Clean subtle sharp-bilinear 2D upscaling with half-texel UV clamping and premultiplied-alpha
//      edge interpolation (n64cSample2DClean), eliminating blockiness, chroma-key bleed, and edge bleed.
//   2. Dynamic procedural soft gradient drop shadow (n64cSample2DDropShadow) for alpha-blended 2D text
//      and UI overlays (skipped on opaque or 1-bit alpha-cutout o_texture_edge shaders).
// Returns false and leaves `fs` untouched if any required anchor is absent.
inline bool PatchFragmentShader2DEnhance(std::string& fs, bool has_tex0, bool has_alpha, bool has_texture_edge)
{
    const std::string hook_sig = "vec4 hookTexture2D(in int id, sampler2D tex, in vec2 uv, in vec2 texSize) {";
    const size_t hook_pos = fs.find(hook_sig);
    const size_t main_pos = fs.find("void main()");
    const std::string clamp_anchor = "texel = clamp(texel, 0.0, 1.0);";
    const size_t clamp_pos = fs.find(clamp_anchor);
    if (hook_pos == std::string::npos || main_pos == std::string::npos || hook_pos > main_pos)
        return false;
    // Locate the closing brace of hookTexture2D before main().
    size_t depth = 0;
    size_t hook_end = std::string::npos;
    for (size_t i = hook_pos + hook_sig.size() - 1; i < main_pos; ++i) {
        if (fs[i] == '{')
            ++depth;
        else if (fs[i] == '}') {
            if (--depth == 0) {
                hook_end = i;
                break;
            }
        }
    }
    if (hook_end == std::string::npos)
        return false;

    const bool inject_shadow = has_tex0 && has_alpha && !has_texture_edge &&
                               fs.find("if (texel.a > 0.19) texel.a = 1.0; else discard;") == std::string::npos;
    // The shadow reads the texture's own coverage (texVal0, before the combiner fades it).
    if (inject_shadow && (clamp_pos == std::string::npos || clamp_pos < main_pos ||
                          fs.find("vec4 texVal0 = ", main_pos) == std::string::npos))
        return false;

    const bool uses_texture2d = fs.find("texture2D(") != std::string::npos;
    const char* tex_fn = uses_texture2d ? "texture2D" : "texture";
    const std::string uv0_var = (fs.find("vTexCoordAdj0") != std::string::npos) ? "vTexCoordAdj0" : "vTexCoord0";

    const std::string helpers =
        "uniform vec4 u2dUvClamp[2];\n"
        "uniform float u2dShadowStrength;\n"
        "uniform vec2 u2dShadowOffset;\n"
        "vec4 n64cSample2DClean(in int id, sampler2D tex, in vec2 uv, in vec2 texSize) {\n"
        "    vec2 safeSize = max(texSize, vec2(1.0));\n"
        "    vec4 b = (id == 0) ? u2dUvClamp[0] : u2dUvClamp[1];\n"
        "    vec2 cuv = uv;\n"
        "    if (b.z >= b.x) cuv.x = clamp(cuv.x, b.x, b.z);\n"
        "    if (b.w >= b.y) cuv.y = clamp(cuv.y, b.y, b.w);\n"
        "    vec2 p = cuv * safeSize - vec2(0.5);\n"
        "    vec2 i0 = floor(p);\n"
        "    vec2 f = p - i0;\n"
        "    vec2 fw = max(fwidth(p), vec2(1e-4));\n"
        "    vec2 edge = clamp(fw * 1.5, vec2(0.22), vec2(0.50));\n"
        "    vec2 w = smoothstep(vec2(0.5) - edge, vec2(0.5) + edge, f);\n"
        "    vec2 t00 = (i0 + vec2(0.5)) / safeSize;\n"
        "    vec2 t11 = (i0 + vec2(1.5)) / safeSize;\n"
        "    if (b.z >= b.x) { t00.x = clamp(t00.x, b.x, b.z); t11.x = clamp(t11.x, b.x, b.z); }\n"
        "    if (b.w >= b.y) { t00.y = clamp(t00.y, b.y, b.w); t11.y = clamp(t11.y, b.y, b.w); }\n"
        // Where both blend weights are 0 or 1 (inside a texel the picture magnifies, the most of a menu at 4K and up) the
        // four reads weigh 0 or 1 and the mixes below pick one of them whole: one read of that texel gives the same
        // colour and coverage. The read is explicit (textureLod 0) because the branch is not uniform and the texture has
        // one filter for both magnification and minification and no mip levels, so the level changes no value.
        "    if ((w.x == 0.0 || w.x == 1.0) && (w.y == 0.0 || w.y == 1.0)) {\n"
        "        vec4 one = textureLod(tex, vec2(w.x == 0.0 ? t00.x : t11.x, w.y == 0.0 ? t00.y : t11.y), 0.0);\n"
        "        float one_a = one.a;\n"
        "        vec3 one_rgb = (one_a > 1e-4) ? clamp((one.rgb * one.a) / one_a, 0.0, 1.0) : vec3(0.0);\n"
        "        return vec4(one_rgb, clamp(one_a, 0.0, 1.0));\n"
        "    }\n"
        "    vec4 c00 = " + std::string(tex_fn) + "(tex, vec2(t00.x, t00.y));\n"
        "    vec4 c10 = " + std::string(tex_fn) + "(tex, vec2(t11.x, t00.y));\n"
        "    vec4 c01 = " + std::string(tex_fn) + "(tex, vec2(t00.x, t11.y));\n"
        "    vec4 c11 = " + std::string(tex_fn) + "(tex, vec2(t11.x, t11.y));\n"
        "    float a0 = mix(c00.a, c10.a, w.x);\n"
        "    float a1 = mix(c01.a, c11.a, w.x);\n"
        "    float a = mix(a0, a1, w.y);\n"
        "    vec3 rgb0 = mix(c00.rgb * c00.a, c10.rgb * c10.a, w.x);\n"
        "    vec3 rgb1 = mix(c01.rgb * c01.a, c11.rgb * c11.a, w.x);\n"
        "    vec3 premul = mix(rgb0, rgb1, w.y);\n"
        "    vec3 rgb = (a > 1e-4) ? clamp(premul / a, 0.0, 1.0) : vec3(0.0);\n"
        "    return vec4(rgb, clamp(a, 0.0, 1.0));\n"
        "}\n"
        "float n64cSample2DAlphaSmooth(sampler2D tex, in vec2 uv, in vec2 texSize, in vec4 b) {\n"
        "    vec2 cuv = uv;\n"
        "    if (b.z >= b.x) cuv.x = clamp(cuv.x, b.x, b.z);\n"
        "    if (b.w >= b.y) cuv.y = clamp(cuv.y, b.y, b.w);\n"
        "    vec2 p = cuv * texSize - vec2(0.5);\n"
        "    vec2 i0 = floor(p);\n"
        "    vec2 f = p - i0;\n"
        "    vec2 w = smoothstep(vec2(0.16), vec2(0.84), f);\n"
        "    vec2 t00 = (i0 + vec2(0.5)) / texSize;\n"
        "    vec2 t11 = (i0 + vec2(1.5)) / texSize;\n"
        "    if (b.z >= b.x) { t00.x = clamp(t00.x, b.x, b.z); t11.x = clamp(t11.x, b.x, b.z); }\n"
        "    if (b.w >= b.y) { t00.y = clamp(t00.y, b.y, b.w); t11.y = clamp(t11.y, b.y, b.w); }\n"
        // As in n64cSample2DClean: where both weights are 0 or 1 the four coverage reads weigh 0 or 1 and the mixes pick one,
        // so that one read at level 0 gives the same coverage. A shadow has two taps, so this saves up to six reads.
        "    if ((w.x == 0.0 || w.x == 1.0) && (w.y == 0.0 || w.y == 1.0))\n"
        "        return textureLod(tex, vec2(w.x == 0.0 ? t00.x : t11.x, w.y == 0.0 ? t00.y : t11.y), 0.0).a;\n"
        "    float a00 = " + std::string(tex_fn) + "(tex, vec2(t00.x, t00.y)).a;\n"
        "    float a10 = " + std::string(tex_fn) + "(tex, vec2(t11.x, t00.y)).a;\n"
        "    float a01 = " + std::string(tex_fn) + "(tex, vec2(t00.x, t11.y)).a;\n"
        "    float a11 = " + std::string(tex_fn) + "(tex, vec2(t11.x, t11.y)).a;\n"
        "    return mix(mix(a00, a10, w.x), mix(a01, a11, w.x), w.y);\n"
        "}\n"
        "float n64cSample2DDropShadow(sampler2D tex, in vec2 uv, in vec2 texSize, in vec4 b, in vec2 offPx) {\n"
        "    vec2 safeSize = max(texSize, vec2(1.0));\n"
        "    // A clamped axis reads its edge for taps outside the tile (n64cSample2DAlphaSmooth clamps them), so strips\n"
        "    // of one image shadow continuously across their joins. A wrapping axis keeps taps inside [0, 1].\n"
        "    vec2 lo = vec2(b.z >= b.x ? -1.0e9 : 0.0, b.w >= b.y ? -1.0e9 : 0.0);\n"
        "    vec2 hi = vec2(b.z >= b.x ? 1.0e9 : 1.0, b.w >= b.y ? 1.0e9 : 1.0);\n"
        "    vec2 uv1 = uv - offPx / safeSize;\n"
        "    vec2 uv2 = uv - (offPx * 1.55) / safeSize;\n"
        "    float s1 = 0.0;\n"
        "    if (all(greaterThanEqual(uv1, lo)) && all(lessThanEqual(uv1, hi))) {\n"
        "        s1 = n64cSample2DAlphaSmooth(tex, uv1, safeSize, b);\n"
        "    }\n"
        "    float s2 = 0.0;\n"
        "    if (all(greaterThanEqual(uv2, lo)) && all(lessThanEqual(uv2, hi))) {\n"
        "        s2 = n64cSample2DAlphaSmooth(tex, uv2, safeSize, b);\n"
        "    }\n"
        "    return clamp(s1 * 0.65 + s2 * 0.35, 0.0, 1.0);\n"
        "}\n";

    std::string out = fs;
    // Patch later anchor (drop shadow inside main()) first so earlier positions stay valid.
    // The texture's own coverage (texVal0.a) hides the shadow beneath it (CompositeOverShadow): an opaque texture
    // faded by prim or env alpha, such as a menu frame at alpha 110, is drawn exactly as the combiner made it.
    if (inject_shadow) {
        const std::string shadow_block =
            "\n        if (u2dShadowStrength > 0.001 && texVal0.a < 0.999) {\n"
            "            float n64c_sh = n64cSample2DDropShadow(uTex0, " + uv0_var + ", texSize0, u2dUvClamp[0], u2dShadowOffset) * u2dShadowStrength * (1.0 - texVal0.a);\n"
            "            float n64c_out_a = min(texel.a + n64c_sh, 1.0);\n"
            "            texel.rgb = (n64c_out_a > 1e-4) ? clamp((texel.rgb * texel.a) / n64c_out_a, 0.0, 1.0) : vec3(0.0);\n"
            "            texel.a = clamp(n64c_out_a, 0.0, 1.0);\n"
            "        }";
        out.insert(clamp_pos + clamp_anchor.size(), shadow_block);
    }
    const std::string hook_replacement =
        helpers +
        "vec4 hookTexture2D(in int id, sampler2D tex, in vec2 uv, in vec2 texSize) {\n"
        "    return n64cSample2DClean(id, tex, uv, texSize);\n"
        "}";
    out.replace(hook_pos, (hook_end - hook_pos) + 1u, hook_replacement);
    fs = std::move(out);
    return true;
}

} // namespace N64c

#endif /* N64C_F3D_2D_ENHANCE_H */
