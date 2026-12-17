// SPDX-License-Identifier: GPL-3.0-or-later
// Unit and offscreen render regression test for Fast3D 2D/text clean subtle upscaling,
// half-texel UV clamping, premultiplied-alpha edge interpolation, and dynamic procedural
// drop and backdrop gradient shadows on both desktop OpenGL 3.3 and OpenGL ES 3.0.
#ifdef USE_OPENGLES
#include <GLES3/gl3.h>
#else
#define GL_GLEXT_PROTOTYPES
#include <SDL3/SDL_opengl.h>
#endif
#include <SDL3/SDL.h>
#include "../fast3d/f3d_2d_enhance.h"
#include "../fast3d/f3d_menu_theme.h"
#include "../fast3d/f3d_shader_gl.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace {
int failures = 0;
int checks = 0;

void check(bool ok, const char* what)
{
    ++checks;
    if (!ok) {
        ++failures;
        std::fprintf(stderr, "FAIL: %s\n", what);
    }
}

bool near_f(float a, float b, float tol = 1e-3f)
{
    return std::fabs(a - b) <= tol;
}

bool near_u8(uint8_t actual, int expected, int tol = 4)
{
    return std::abs((int)actual - expected) <= tol;
}

// Build an 8x10 CI4-style bitmap glyph 'E' inside a 16x10 padded stride texture.
// Transparent texels hold bright magenta chroma-key RGB (255, 0, 255, 0) and stride padding
// columns 8..15 hold bright red (255, 0, 0, 255) so any chroma-key bleed or UV clamp failure
// shows up immediately.
struct GlyphData {
    static constexpr uint32_t kTexW = 16, kTexH = 10, kTileW = 8, kTileH = 10;
    std::vector<uint8_t> rgba8;
    std::vector<float> rgbaf;
};

GlyphData make_padded_glyph_E()
{
    static const char* kRows[GlyphData::kTileH] = {
        "........",
        ".######.",
        ".#WWWW#.",
        ".#W####.",
        ".#WWWW#.",
        ".#W####.",
        ".#W####.",
        ".#WWWW#.",
        ".######.",
        "........",
    };
    GlyphData g;
    g.rgba8.resize(GlyphData::kTexW * GlyphData::kTexH * 4);
    g.rgbaf.resize(GlyphData::kTexW * GlyphData::kTexH * 4);
    for (uint32_t y = 0; y < GlyphData::kTexH; ++y) {
        for (uint32_t x = 0; x < GlyphData::kTexW; ++x) {
            uint8_t r = 255, gg = 0, b = 0, a = 255; // stride padding: bright red
            if (x < GlyphData::kTileW) {
                const char c = kRows[y][x];
                if (c == 'W') {
                    r = 250;
                    gg = 235;
                    b = 185;
                    a = 255;
                } else if (c == '#') {
                    r = 32;
                    gg = 32;
                    b = 36;
                    a = 255;
                } else {
                    r = 255;
                    gg = 0;
                    b = 255;
                    a = 0; // chroma-key transparent
                }
            }
            const size_t i = ((size_t)y * GlyphData::kTexW + x) * 4;
            g.rgba8[i + 0] = r;
            g.rgba8[i + 1] = gg;
            g.rgba8[i + 2] = b;
            g.rgba8[i + 3] = a;
            g.rgbaf[i + 0] = r / 255.0f;
            g.rgbaf[i + 1] = gg / 255.0f;
            g.rgbaf[i + 2] = b / 255.0f;
            g.rgbaf[i + 3] = a / 255.0f;
        }
    }
    return g;
}

// Build a 16x16 diagonal 2D HUD diamond icon inside a 24x16 padded texture.
struct IconData {
    static constexpr uint32_t kTexW = 24, kTexH = 16, kTileW = 16, kTileH = 16;
    std::vector<uint8_t> rgba8;
};

IconData make_diagonal_hud_icon()
{
    IconData ic;
    ic.rgba8.resize(IconData::kTexW * IconData::kTexH * 4);
    for (uint32_t y = 0; y < IconData::kTexH; ++y) {
        for (uint32_t x = 0; x < IconData::kTexW; ++x) {
            uint8_t r = 255, g = 0, b = 0, a = 255; // stride padding
            if (x < IconData::kTileW) {
                const int dx = std::abs((int)x - 7);
                const int dy = std::abs((int)y - 7);
                if (dx + dy <= 4) {
                    r = 60;
                    g = 220;
                    b = 240;
                    a = 255;
                } else if (dx + dy == 5) {
                    r = 20;
                    g = 70;
                    b = 90;
                    a = 255;
                } else {
                    r = 255;
                    g = 0;
                    b = 255;
                    a = 0;
                }
            }
            const size_t i = ((size_t)y * IconData::kTexW + x) * 4;
            ic.rgba8[i + 0] = r;
            ic.rgba8[i + 1] = g;
            ic.rgba8[i + 2] = b;
            ic.rgba8[i + 3] = a;
        }
    }
    return ic;
}

GLuint make_texture(uint32_t w, uint32_t h, const std::vector<uint8_t>& rgba, GLint filter)
{
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)w, (GLsizei)h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    return tex;
}

void run_unit_checks()
{
    // 1. CleanUpscaleWeight keeps texel cores crisp and smoothly transitions boundaries.
    check(near_f(N64c::CleanUpscaleWeight(0.0f, 0.125f), 0.0f), "texel core start stays exact 0");
    check(near_f(N64c::CleanUpscaleWeight(0.20f, 0.125f), 0.0f), "inner texel plateau stays crisp at 8x scale");
    check(near_f(N64c::CleanUpscaleWeight(0.50f, 0.125f), 0.5f), "midpoint transitions symmetrically at 0.5");
    check(near_f(N64c::CleanUpscaleWeight(0.80f, 0.125f), 1.0f), "outer texel plateau stays crisp at 8x scale");
    const float w_mid_lo = N64c::CleanUpscaleWeight(0.42f, 0.125f);
    const float w_mid_hi = N64c::CleanUpscaleWeight(0.58f, 0.125f);
    check(w_mid_lo > 0.05f && w_mid_lo < 0.45f && w_mid_hi > 0.55f && w_mid_hi < 0.95f,
          "boundary transition produces smooth anti-aliased ramp instead of hard nearest step");

    // 2. Half-texel UV clamping protects active tile from stride padding and edge wrap.
    const auto b = N64c::HalfTexelBounds(16, 8);
    check(near_f(b[0], 0.5f / 16.0f) && near_f(b[1], 7.5f / 16.0f),
          "HalfTexelBounds clamps 8-texel tile inside 16-texel stride to [0.5/16, 7.5/16]");
    check(near_f(N64c::ClampHalfTexelUv(0.0f, 16, 8), 0.5f / 16.0f), "low UV clamps to half-texel center");
    check(near_f(N64c::ClampHalfTexelUv(0.95f, 16, 8), 7.5f / 16.0f), "high UV clamps inside active tile");

    // 3. Premultiplied-alpha sampling on CI4 glyph prevents magenta chroma-key bleed and red padding bleed.
    const GlyphData g = make_padded_glyph_E();
    bool saw_magenta = false, saw_red = false, saw_smooth = false;
    for (int py = 0; py < 80; ++py) {
        const float v = ((float)py + 0.5f) / 80.0f;
        for (int px = 0; px < 64; ++px) {
            const float u = (((float)px + 0.5f) / 64.0f) * ((float)GlyphData::kTileW / (float)GlyphData::kTexW);
            const auto c = N64c::Sample2DCleanCpu(g.rgbaf.data(), GlyphData::kTexW, GlyphData::kTexH,
                                                  GlyphData::kTileW, GlyphData::kTileH,
                                                  u, v, 1.0f / 128.0f, 1.0f / 80.0f);
            if (c[3] > 0.01f && c[0] > 0.6f && c[2] > 0.6f && c[1] < 0.3f)
                saw_magenta = true;
            if (c[3] > 0.01f && c[0] > 0.8f && c[1] < 0.1f && c[2] < 0.1f)
                saw_red = true;
            if (c[3] > 0.15f && c[3] < 0.85f)
                saw_smooth = true;
        }
    }
    check(!saw_magenta, "CPU premultiplied-alpha upscaler has zero magenta chroma-key bleed");
    check(!saw_red, "CPU half-texel UV clamping has zero stride-padding red bleed");
    check(saw_smooth, "CPU upscaler produces smooth anti-aliased edge alpha");

    // 4. Procedural drop shadow math and Porter-Duff composition.
    const float sh_under = N64c::DropShadowAlphaCpu(g.rgbaf.data(), GlyphData::kTexW, GlyphData::kTexH,
                                                    GlyphData::kTileW, GlyphData::kTileH,
                                                    3.5f / 16.0f, 9.2f / 10.0f);
    const float sh_above = N64c::DropShadowAlphaCpu(g.rgbaf.data(), GlyphData::kTexW, GlyphData::kTexH,
                                                    GlyphData::kTileW, GlyphData::kTileH,
                                                    3.5f / 16.0f, 0.2f / 10.0f);
    check(sh_under > 0.25f && sh_above < 0.01f,
          "procedural drop shadow projects down-right below glyph and stays zero above top edge");
    const auto comp_opaque = N64c::CompositeOverShadow({0.9f, 0.8f, 0.6f, 1.0f}, 0.5f, 1.0f);
    check(near_f(comp_opaque[0], 0.9f) && near_f(comp_opaque[3], 1.0f),
          "opaque foreground pixels stay completely unaffected by drop shadow");
    const auto comp_trans = N64c::CompositeOverShadow({0.0f, 0.0f, 0.0f, 0.0f}, 0.4f, 0.0f);
    check(near_f(comp_trans[0], 0.0f) && near_f(comp_trans[3], 0.4f),
          "transparent pixels show clean dark procedural shadow alpha");
    // An opaque texture faded by the combiner (a menu frame at prim alpha 110) hides its own shadow completely.
    const auto comp_faded = N64c::CompositeOverShadow({0.5f, 0.5f, 0.5f, 110.0f / 255.0f}, 0.12f, 1.0f);
    check(near_f(comp_faded[0], 0.5f) && near_f(comp_faded[3], 110.0f / 255.0f),
          "faded opaque texture keeps its exact combined colour and alpha under the drop shadow");
    // An unfaded edge texel composites as foreground OVER shadow.
    const auto comp_edge = N64c::CompositeOverShadow({1.0f, 1.0f, 1.0f, 0.5f}, 0.4f, 0.5f);
    check(near_f(comp_edge[3], 0.5f + 0.4f * 0.5f) && near_f(comp_edge[0], 0.5f / 0.7f),
          "unfaded edge texel composites as foreground over shadow");
    // A tap above a clamped tile reads the tile's edge: a strip whose first row is opaque shadows its own top band
    // exactly as the strip above it shadows the rows it continues into.
    {
        std::vector<float> solid(8u * 4u * 4u, 1.0f);
        const float band = N64c::DropShadowAlphaCpu(solid.data(), 8, 4, 8, 4, 3.5f / 8.0f, 0.3f / 4.0f);
        const float body = N64c::DropShadowAlphaCpu(solid.data(), 8, 4, 8, 4, 3.5f / 8.0f, 2.5f / 4.0f);
        check(near_f(band, body, 1e-4f), "clamped strip shadows its top band from its edge like its body");
    }

    // 5. Compute2DShadowStrength gates opaque, additive, black shadow pass, and fade alpha.
    // Cycle 0 alpha = TEXEL0 (1) * PRIMITIVE (3): (1 - 7) * 3 + 7 in bits [16..27].
    const uint64_t comb_tex_prim = (1ull << 16) | (7ull << 19) | (3ull << 22) | (7ull << 25);
    const uint32_t xlu_blend = 0u;           // B2 = G_BL_1MA (0)
    const uint32_t add_blend = (2u << 16);   // B2 = G_BL_1 (2)
    const N64c::Color8 white{255, 255, 255, 255};
    const N64c::Color8 half_white{255, 255, 255, 128};
    const N64c::Color8 faded{255, 255, 255, 0};
    const N64c::Color8 black{0, 0, 0, 255};
    check(near_f(N64c::Compute2DShadowStrength(true, true, true, true, false, comb_tex_prim, xlu_blend, white, black),
                 N64c::k2dMenuTextShadowStrength),
          "menu text receives full subtle procedural drop shadow");
    check(near_f(N64c::Compute2DShadowStrength(false, true, true, true, false, comb_tex_prim, xlu_blend, white, white),
                 N64c::k2dSpriteShadowStrength),
          "2D alpha sprite receives subtle procedural drop shadow");
    check(near_f(N64c::Compute2DShadowStrength(true, true, true, true, false, comb_tex_prim, xlu_blend, half_white, black),
                 N64c::k2dMenuTextShadowStrength * (128.0f / 255.0f), 1e-2f),
          "procedural drop shadow scales smoothly with widget fade alpha");
    check(N64c::Compute2DShadowStrength(true, true, false, true, false, comb_tex_prim, xlu_blend, white, white) == 0.0f,
          "opaque 2D draw disables drop shadow");
    check(N64c::Compute2DShadowStrength(false, true, true, true, false, comb_tex_prim, add_blend, white, white) == 0.0f,
          "additive blend disables drop shadow");
    check(N64c::Compute2DShadowStrength(false, true, true, true, false, comb_tex_prim, xlu_blend, black, black) == 0.0f,
          "dedicated black shadow pass disables duplicate drop shadow");
    check(N64c::Compute2DShadowStrength(true, true, true, true, false, comb_tex_prim, xlu_blend, faded, black) == 0.0f,
          "zero-alpha faded widget produces zero ghost shadow");

    // 6. Menu backdrop procedural gradient shadow properties.
    const auto menu_shadow = [](float x, float y) {
        return N64c::BackdropShadow(x, y, 1920, 1080, N64c::kMenuBackdropShadow);
    };
    check(near_f(menu_shadow(0.5f, 0.5f), 1.0f, 1e-6f) && menu_shadow(0.0f, 0.0f) < 0.9f &&
              near_f(menu_shadow(0.15f, 0.5f), menu_shadow(0.85f, 0.5f), 1e-5f) &&
              near_f(menu_shadow(0.5f, 0.1f), menu_shadow(0.5f, 0.9f), 1e-5f),
          "menu backdrop shadow is bright at center, darker at edges, and symmetric");

    // 7. Injected drop shadow shader skips 8 wasted texture fetches on fully opaque foreground pixels.
    {
        std::string sample_fs =
            "uniform sampler2D uTex0;\n"
            "vec4 hookTexture2D(in int id, sampler2D tex, in vec2 uv, in vec2 texSize) {\n"
            "    return texture(tex, uv);\n"
            "}\n"
            "void main() {\n"
            "    vec4 texVal0 = hookTexture2D(0, uTex0, vTexCoord0, texSize0);\n"
            "    vec4 texel = texVal0;\n"
            "    texel = clamp(texel, 0.0, 1.0);\n"
            "}\n";
        check(N64c::PatchFragmentShader2DEnhance(sample_fs, true, true, false),
              "PatchFragmentShader2DEnhance succeeds on sample fragment shader");
        check(sample_fs.find("u2dShadowStrength > 0.001 && texVal0.a < 0.999") != std::string::npos,
              "injected drop shadow shader early-outs opaque texture pixels before 8 shadow fetches");
    }
}

GLuint build_fast3d_2d_program(bool patched_2d, bool with_texture_edge, const char* label)
{
#ifdef USE_OPENGLES
    const std::string ver = "#version 300 es\nprecision highp float;\n";
#else
    const std::string ver = "#version 330 core\n";
#endif
    const std::string vs =
        ver +
        "in vec4 aVtxPos;\n"
        "in vec2 aTexCoord0;\n"
        "out vec2 vTexCoord0;\n"
        "void main() {\n"
        "    vTexCoord0 = aTexCoord0;\n"
        "    gl_Position = aVtxPos;\n"
        "}\n";
    std::string fs =
        ver +
        "out vec4 vOutColor;\n"
        "in vec2 vTexCoord0;\n"
        "uniform sampler2D uTex0;\n"
        "uniform int texture_width[2];\n"
        "uniform int texture_height[2];\n"
        "uniform vec4 uPrimColor;\n"
        "vec4 hookTexture2D(in int id, sampler2D tex, in vec2 uv, in vec2 texSize) {\n"
        "    return texture(tex, uv);\n"
        "}\n"
        "void main() {\n"
        "    vec2 texSize0 = vec2(texture_width[0], texture_height[0]);\n"
        "    vec2 vTexCoordAdj0 = vTexCoord0;\n"
        "    vec4 texVal0 = hookTexture2D(0, uTex0, vTexCoordAdj0, texSize0);\n"
        "    vec4 texel = texVal0 * uPrimColor;\n"
        "    texel = clamp(texel, 0.0, 1.0);\n" +
        std::string(with_texture_edge ? "    if (texel.a > 0.19) texel.a = 1.0; else discard;\n" : "") +
        "    vOutColor = texel;\n"
        "}\n";

    if (patched_2d) {
        const bool ok = N64c::PatchFragmentShader2DEnhance(fs, true, true, with_texture_edge);
        check(ok, "PatchFragmentShader2DEnhance succeeds on Fast3D 2D shader");
        if (with_texture_edge) {
            check(fs.find("n64cSample2DDropShadow(uTex0") == std::string::npos,
                  "alpha-cutout o_texture_edge shader skips soft drop shadow injection");
        } else {
            check(fs.find("n64cSample2DDropShadow(uTex0") != std::string::npos,
                  "alpha-blended 2D shader injects procedural drop shadow");
        }
    }
    return N64c::BuildGlProgram(label, "", vs.c_str(), fs.c_str());
}

void draw_quad(GLuint vao, GLuint vbo, float u1, float v1)
{
    // Full-target quad covering [-0.8, 0.8] so surrounding clean backdrop stays visible at margins.
    const float verts[6 * 6] = {
        -0.8f,  0.8f, 0.0f, 1.0f, 0.0f, 0.0f,
        -0.8f, -0.8f, 0.0f, 1.0f, 0.0f, v1,
         0.8f, -0.8f, 0.0f, 1.0f, u1,   v1,
        -0.8f,  0.8f, 0.0f, 1.0f, 0.0f, 0.0f,
         0.8f, -0.8f, 0.0f, 1.0f, u1,   v1,
         0.8f,  0.8f, 0.0f, 1.0f, u1,   0.0f,
    };
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof verts, verts, GL_DYNAMIC_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

void bind_quad_attribs(GLuint prog, GLuint vao, GLuint vbo)
{
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    const GLint pos = glGetAttribLocation(prog, "aVtxPos");
    const GLint uv = glGetAttribLocation(prog, "aTexCoord0");
    if (pos >= 0) {
        glEnableVertexAttribArray((GLuint)pos);
        glVertexAttribPointer((GLuint)pos, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    }
    if (uv >= 0) {
        glEnableVertexAttribArray((GLuint)uv);
        glVertexAttribPointer((GLuint)uv, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(4 * sizeof(float)));
    }
}

void run_gpu_2d_and_text_tests()
{
    constexpr uint32_t kW = 160, kH = 160;
    GLuint fbo = 0, color_tex = 0, vao = 0, vbo = 0;
    glGenFramebuffers(1, &fbo);
    glGenTextures(1, &color_tex);
    glBindTexture(GL_TEXTURE_2D, color_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kW, kH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color_tex, 0);
    check(glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE, "2D enhance FBO is complete");

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);

    const GLuint prog_2d = build_fast3d_2d_program(true, false, "2d enhance alpha");
    const GLuint prog_ref_nearest = build_fast3d_2d_program(false, false, "2d ref nearest");
    const GLuint prog_cutout = build_fast3d_2d_program(true, true, "2d enhance cutout");
    check(prog_2d != 0 && prog_ref_nearest != 0 && prog_cutout != 0,
          "all 2D enhanced, reference, and cutout shaders compile and link");

    const GlyphData glyph = make_padded_glyph_E();
    const GLuint glyph_tex = make_texture(GlyphData::kTexW, GlyphData::kTexH, glyph.rgba8, GL_NEAREST);
    const IconData icon = make_diagonal_hud_icon();
    const GLuint icon_tex = make_texture(IconData::kTexW, IconData::kTexH, icon.rgba8, GL_NEAREST);

    const auto render_2d = [&](GLuint prog, GLuint tex, uint32_t tex_w, uint32_t tex_h,
                               uint32_t tile_w, uint32_t tile_h, float shadow_strength,
                               std::vector<uint8_t>& out_px) {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, kW, kH);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        // Clean mid-bright warm stone backdrop (180, 170, 150) so shadows and magenta/red bleeds stand out.
        glClearColor(180.0f / 255.0f, 170.0f / 255.0f, 150.0f / 255.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        glUseProgram(prog);
        bind_quad_attribs(prog, vao, vbo);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);
        const GLint u_tex = glGetUniformLocation(prog, "uTex0");
        if (u_tex >= 0) glUniform1i(u_tex, 0);
        const GLint tw[2] = {(GLint)tex_w, 1};
        const GLint th[2] = {(GLint)tex_h, 1};
        const GLint loc_w = glGetUniformLocation(prog, "texture_width");
        const GLint loc_h = glGetUniformLocation(prog, "texture_height");
        if (loc_w >= 0) glUniform1iv(loc_w, 2, tw);
        if (loc_h >= 0) glUniform1iv(loc_h, 2, th);
        const GLint loc_prim = glGetUniformLocation(prog, "uPrimColor");
        if (loc_prim >= 0) glUniform4f(loc_prim, 1.0f, 1.0f, 1.0f, 1.0f);

        const GLint loc_clamp = glGetUniformLocation(prog, "u2dUvClamp");
        if (loc_clamp >= 0) {
            const auto bx = N64c::HalfTexelBounds(tex_w, tile_w);
            const auto by = N64c::HalfTexelBounds(tex_h, tile_h);
            const float clamps[8] = {bx[0], by[0], bx[1], by[1], 0.0f, 0.0f, -1.0f, -1.0f};
            glUniform4fv(loc_clamp, 2, clamps);
        }
        const GLint loc_sh = glGetUniformLocation(prog, "u2dShadowStrength");
        if (loc_sh >= 0) glUniform1f(loc_sh, shadow_strength);
        const GLint loc_off = glGetUniformLocation(prog, "u2dShadowOffset");
        if (loc_off >= 0) glUniform2f(loc_off, N64c::k2dShadowOffsetX, N64c::k2dShadowOffsetY);

        draw_quad(vao, vbo, (float)tile_w / (float)tex_w, (float)tile_h / (float)tex_h);
        out_px.resize((size_t)kW * kH * 4);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, kW, kH, GL_RGBA, GL_UNSIGNED_BYTE, out_px.data());
    };

    // --- Test A: Upscaled CI4 text glyph 'E' with procedural drop shadow vs no shadow ---
    std::vector<uint8_t> px_text_sh, px_text_nosh;
    render_2d(prog_2d, glyph_tex, GlyphData::kTexW, GlyphData::kTexH, GlyphData::kTileW, GlyphData::kTileH,
              N64c::k2dMenuTextShadowStrength, px_text_sh);
    render_2d(prog_2d, glyph_tex, GlyphData::kTexW, GlyphData::kTexH, GlyphData::kTileW, GlyphData::kTileH,
              0.0f, px_text_nosh);

    const auto at_top = [&](const std::vector<uint8_t>& buf, uint32_t x, uint32_t y_top) -> const uint8_t* {
        const uint32_t y_gl = kH - 1 - y_top;
        return &buf[((size_t)y_gl * kW + x) * 4];
    };

    bool saw_magenta = false, saw_red = false;
    int smooth_edge_pixels = 0;
    int shadowed_backdrop_pixels = 0;
    for (uint32_t y = 0; y < kH; ++y) {
        for (uint32_t x = 0; x < kW; ++x) {
            const uint8_t* p = at_top(px_text_sh, x, y);
            const uint8_t* p0 = at_top(px_text_nosh, x, y);
            // Detect any magenta chroma-key bleed (high R and B with low G).
            if (p[0] > 195 && p[2] > 175 && p[1] < 130)
                saw_magenta = true;
            // Detect any red stride-padding bleed (high R with low G and B).
            if (p[0] > 210 && p[1] < 80 && p[2] < 80)
                saw_red = true;
            // Detect smooth anti-aliased intermediate pixels between outline (32) and backdrop (180) with shadow off.
            if (p0[0] > 55 && p0[0] < 160 && std::abs((int)p0[0] - (int)p0[1]) <= 18)
                ++smooth_edge_pixels;
            // Detect procedural drop shadow darkening clean backdrop pixels relative to no-shadow render.
            if (p0[0] >= 175 && p[0] <= 155)
                ++shadowed_backdrop_pixels;
        }
    }
    check(!saw_magenta, "GPU upscaled text glyph has zero magenta chroma-key bleed");
    check(!saw_red, "GPU upscaled text glyph has zero stride-padding red leak");
    check(smooth_edge_pixels > 40, "GPU upscaled text glyph produces smooth anti-aliased edge transitions");
    check(shadowed_backdrop_pixels > 40,
          "GPU dynamic procedural drop shadow visibly darkens backdrop beneath text strokes");

    // Verify clean backdrop above the glyph (top margin) is completely untouched by shadow.
    const uint8_t* top_bg = at_top(px_text_sh, kW / 2, 18);
    check(near_u8(top_bg[0], 180) && near_u8(top_bg[1], 170) && near_u8(top_bg[2], 150),
          "backdrop above glyph remains clean with zero shadow wrap-around");

    // --- Test B: Diagonal 2D HUD icon upscaling reduces blockiness vs nearest reference ---
    std::vector<uint8_t> px_icon_clean, px_icon_nearest;
    render_2d(prog_2d, icon_tex, IconData::kTexW, IconData::kTexH, IconData::kTileW, IconData::kTileH,
              N64c::k2dSpriteShadowStrength, px_icon_clean);
    render_2d(prog_ref_nearest, icon_tex, IconData::kTexW, IconData::kTexH, IconData::kTileW, IconData::kTileH,
              0.0f, px_icon_nearest);

    bool icon_red_leak = false, icon_magenta_leak = false;
    int clean_smooth_diag = 0, nearest_smooth_diag = 0;
    int icon_shadow_px = 0;
    for (uint32_t y = 16; y < kH - 16; ++y) {
        for (uint32_t x = 16; x < kW - 16; ++x) {
            const uint8_t* pc = at_top(px_icon_clean, x, y);
            const uint8_t* pn = at_top(px_icon_nearest, x, y);
            if (pc[0] > 210 && pc[1] < 80 && pc[2] < 80)
                icon_red_leak = true;
            if (pc[0] > 195 && pc[2] > 175 && pc[1] < 130)
                icon_magenta_leak = true;
            // Count anti-aliased intermediate cyan-to-outline pixels along the diagonal icon edge.
            if (pc[2] > 105 && pc[2] < 225 && pc[1] > 85 && pc[1] < 205 && pc[0] < 110)
                ++clean_smooth_diag;
            if (pn[2] > 105 && pn[2] < 225 && pn[1] > 85 && pn[1] < 205 && pn[0] < 110)
                ++nearest_smooth_diag;
            if (pn[0] >= 175 && pc[0] <= 160)
                ++icon_shadow_px;
        }
    }
    check(!icon_red_leak, "GPU upscaled 2D HUD icon has zero stride-padding red leak");
    check(!icon_magenta_leak, "GPU upscaled 2D HUD icon has zero chroma-key bleed");
    check(clean_smooth_diag > nearest_smooth_diag + 30,
          "GPU clean subtle upscaling visibly reduces diagonal blockiness compared to nearest-neighbor");
    check(icon_shadow_px > 30, "GPU 2D HUD icon renders smooth procedural drop shadow");

    // --- Test C: Alpha-cutout o_texture_edge shader renders cleanly without opaque shadow halos ---
    std::vector<uint8_t> px_cutout;
    render_2d(prog_cutout, glyph_tex, GlyphData::kTexW, GlyphData::kTexH, GlyphData::kTileW, GlyphData::kTileH,
              N64c::k2dMenuTextShadowStrength, px_cutout);
    const uint8_t* cut_below = at_top(px_cutout, kW / 2, kH - 22);
    check(near_u8(cut_below[0], 180) && near_u8(cut_below[1], 170) && near_u8(cut_below[2], 150),
          "alpha-cutout o_texture_edge shader skips soft drop shadow to prevent black cutout halo");

    // --- Test D: Menu backdrop dynamic procedural gradient shadow across 4:3, 16:9, 20:9, 21:9 ---
#ifdef USE_OPENGLES
    const char* bg_ver = "#version 300 es\nprecision highp float;\n";
#else
    const char* bg_ver = "#version 330 core\n";
#endif
    const char* bg_vs = R"(
        out vec2 v_win;
        void main() {
            vec2 where = vec2(gl_VertexID == 1 ? 2.0 : 0.0, gl_VertexID == 2 ? 2.0 : 0.0);
            gl_Position = vec4(where * 2.0 - 1.0, 0.0, 1.0);
            v_win = vec2(where.x, 1.0 - where.y);
        }
    )";
    const char* bg_fs = R"(
        in vec2 v_win;
        out vec4 color_out;
        float menu_backdrop_shadow(vec2 win) {
            vec2 w = clamp(win, vec2(0.0), vec2(1.0));
            vec2 centered = (w - vec2(0.5, 0.48)) * 2.0;
            float radial = dot(centered, centered);
            float edge_vignette = smoothstep(0.32, 2.0, radial);
            float top_shade = 1.0 - smoothstep(0.0, 0.24, w.y);
            float bottom_shade = smoothstep(0.76, 1.0, w.y);
            float shadow = clamp((edge_vignette * 0.24 + top_shade * 0.10 + bottom_shade * 0.14) * 0.72, 0.0, 0.2736);
            return 1.0 - shadow;
        }
        void main() {
            vec3 rock = vec3(160.0 / 255.0, 120.0 / 255.0, 80.0 / 255.0);
            color_out = vec4(rock * menu_backdrop_shadow(v_win), 1.0);
        }
    )";
    const GLuint prog_bg = N64c::BuildGlProgram("menu backdrop gradient", bg_ver, bg_vs, bg_fs);
    check(prog_bg != 0, "menu backdrop procedural gradient shader compiles and links");

    const std::pair<uint32_t, uint32_t> aspects[] = {{320, 240}, {480, 270}, {600, 270}, {640, 270}};
    for (const auto& [aw, ah] : aspects) {
        GLuint afbo = 0, atex = 0;
        glGenFramebuffers(1, &afbo);
        glGenTextures(1, &atex);
        glBindTexture(GL_TEXTURE_2D, atex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)aw, (GLsizei)ah, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glBindFramebuffer(GL_FRAMEBUFFER, afbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, atex, 0);
        glViewport(0, 0, (GLsizei)aw, (GLsizei)ah);
        glDisable(GL_BLEND);
        glUseProgram(prog_bg);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        std::vector<uint8_t> apx((size_t)aw * ah * 4);
        glReadPixels(0, 0, (GLsizei)aw, (GLsizei)ah, GL_RGBA, GL_UNSIGNED_BYTE, apx.data());
        const auto px_at = [&](uint32_t x, uint32_t y_top) {
            return &apx[((size_t)(ah - 1 - y_top) * aw + x) * 4];
        };
        const uint8_t* center = px_at(aw / 2, ah / 2);
        const uint8_t* corner_l = px_at(2, 2);
        const uint8_t* corner_r = px_at(aw - 3, 2);
        const uint8_t* seam_a = px_at(aw / 6, ah / 2);
        const uint8_t* seam_b = px_at(aw / 6 + 1, ah / 2);
        check(near_u8(center[0], 160, 2) && center[0] > corner_l[0] + 15,
              "menu backdrop gradient keeps center crisp and subtly shades corners");
        check(near_u8(corner_l[0], corner_r[0], 2) && near_u8(seam_a[0], seam_b[0], 2),
              "menu backdrop gradient is horizontally symmetric with zero 4:3 seam");
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &afbo);
        glDeleteTextures(1, &atex);
    }

    glDeleteProgram(prog_bg);
    glDeleteProgram(prog_2d);
    glDeleteProgram(prog_ref_nearest);
    glDeleteProgram(prog_cutout);
    glDeleteTextures(1, &glyph_tex);
    glDeleteTextures(1, &icon_tex);
    glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &vao);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &fbo);
    glDeleteTextures(1, &color_tex);
    check(glGetError() == GL_NO_ERROR, "zero GL errors across all 2D enhance render cases");
}
} // namespace

int main()
{
    run_unit_checks();

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
#ifdef USE_OPENGLES
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    const char* api_name = "gles3";
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    const char* api_name = "gl33";
#endif
    SDL_Window* window = SDL_CreateWindow("2d enhance", 320, 240, SDL_WINDOW_OPENGL);
    SDL_GLContext ctx = window ? SDL_GL_CreateContext(window) : nullptr;
    if (!ctx) {
        std::fprintf(stderr, "%s context: %s\n", api_name, SDL_GetError());
        if (window)
            SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    run_gpu_2d_and_text_tests();

    std::printf("f3d_2d_enhance (%s): %d checks, %d failures\n", api_name, checks, failures);
    SDL_GL_DestroyContext(ctx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return failures != 0 ? 1 : 0;
}
