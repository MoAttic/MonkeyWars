// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "f3d_area_blit.h"
#include "f3d_menu_theme.h"
#include "f3d_shader_gl.h"
#include <string>

namespace N64c {
// Composes the Title page over the whole window at every aspect, with no black bars, no mirrored or repeated rock and
// no stretched or cropped logo (f3d_menu_theme.h, The Title page).
//
// The clean rock is copied to a stone texture one texel per menu pixel, so its cover zoom is a smooth bilinear upscale
// of the cartridge's own pixels with no texel stairs. It is softened a little in screen space (kTitleRockSoften),
// graded to calm stone (kTitleRockGrade) and laid under a smooth top, bottom and radial vignette (kTitleVignette). The
// logo and the prompt are lifted out of the splash onto a sheet one texel per menu pixel (PlanTitleSheet): each
// pixel's difference from the aligned clean rock, under the splash's baked ring, gives its coverage. The logo keeps its
// own colours and its baked shadow, graded softly to matte (kTitleLogoGrade). The prompt keeps the game's font, blink
// and fade in a warm stone silver (kTitlePromptTint). The sheet is mipmapped. Each sprite is magnified to its place
// (PlanTitleLayout) by the ringing free Mitchell upscale (kTitleUpscaleGlsl), over a restrained drop shadow blurred
// from its mips.
//
// The fade the cartridge applies over the Title (CoverFade) is undone before the lift and applied again to the whole
// composed scene, so a fade stays uniform and proportional over the window, logo and prompt included. The lift of the
// logo and the prompt is shown by TitleSpriteGain: hidden below kTitleLiftFloor, whole from kTitleLiftFull, so a dark
// fade frame never decides coverage from a few 8-bit steps (the shimmer of the fade in on the phone). A half step of
// ordered dither before the 8-bit store keeps the bands free of steps in dark fade frames. Exact black stays exact black.
struct TitleComposeSource {
    GLuint fb_texture = 0; // the Title surface
    uint32_t fb_width = 0, fb_height = 0;
    MenuArea art;            // the Title art region of the surface: the rows the rock texture was copied from
    GLuint rock_texture = 0; // the clean rock copied from `art`
};

class F3dTitleCompose {
  public:
    bool Warmup() { return Prepare(); }
    bool Draw(const TitleComposeSource& source, uint32_t ww, uint32_t wh, float brightness_gamma,
              const CoverFade& cover_fade = {}, int32_t vx = 0, int32_t vy = 0);
    void Destroy();

  private:
    bool Prepare();
    // Sizes the sheet texture (with its mip chain) to the plan and binds its framebuffer for drawing. Leaves the sheet
    // bound to the active unit.
    void AllocateSheet(uint32_t width, uint32_t height);
    // Lifts one box of the art onto the sheet with the lift program in use and the sheet bound for drawing.
    void Lift(const TitleArtRect& from, const MenuArea& at, int mode, const TitleRingTaps& ring);
    GLuint lift_program = 0, program = 0, vao = 0, sampler = 0, sheet_sampler = 0, sheet = 0, sheet_fb = 0, stone = 0;
    uint32_t sheet_width = 0, sheet_height = 0;
    GLint lift_fb_loc = -1, lift_rock_loc = -1, lift_pitch_loc = -1, lift_art_loc = -1, lift_from_loc = -1;
    GLint lift_mode_loc = -1, lift_mul_loc = -1, lift_add_loc = -1, lift_ring_loc = -1, lift_ink_loc = -1;
    GLint stone_loc = -1, sheet_loc = -1, win_loc = -1, cover_loc = -1, stone_scale_loc = -1, soften_loc = -1;
    GLint fade_loc = -1, radial_loc = -1, rock_grade_loc = -1, rock_tint_loc = -1, logo_grade_loc = -1;
    GLint prompt_tint_loc = -1, logo_dst_loc = -1, logo_at_loc = -1, logo_shadow_loc = -1;
    GLint prompt_dst_loc = -1, prompt_at_loc = -1, prompt_shadow_loc = -1;
    GLint sheet_size_loc = -1, gamma_loc = -1, bg_mul_loc = -1, bg_add_loc = -1,
        gain_loc = -1;
};

inline bool F3dTitleCompose::Prepare()
{
    if (program)
        return true;
#ifdef USE_OPENGLES
    // A fragment shader's sampler2D is lowp by default on ES, and the lift reads 8-bit steps of a dark fade frame and
    // divides them by a small multiplier: lowp (fixed point, or half float on some mobile GPUs) rounds those steps and
    // moves the coverage from frame to frame. Every sampler is highp.
    const char* version =
        "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n";
#else
    const char* version = "#version 330 core\n";
#endif
    // One triangle over the viewport. v_uv runs 0..1 over it with y growing up the framebuffer: on the sheet that is
    // down the sprite, as on the surface. v_win is the window position from the top left.
    const char* vertex = R"(
        uniform vec4 cover;
        out vec2 v_uv;
        out vec2 v_win;
        out vec2 v_cover;
        void main() {
            vec2 p = vec2(gl_VertexID == 1 ? 2.0 : 0.0, gl_VertexID == 2 ? 2.0 : 0.0);
            gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
            v_uv = p;
            v_win = vec2(p.x, 1.0 - p.y);
            v_cover = cover.xy + (v_win - 0.5) * cover.zw;
        }
    )";
    // The lift, one texel per menu pixel. `from` is the box in menu pixels of the art (column, row, columns, rows), `art`
    // the art region on the surface in texels (top left origin) and `pitch` the texels one menu pixel covers
    // (TitleArtPitchOf). Each menu pixel is read at the centre of its block, where the surface holds it exactly. The fade
    // is undone (bg_mul, bg_add) so coverage reads the same in every fade frame. The ring's strength on the row (the
    // splash over the clean rock in the four pure rock columns `ring`) darkens the rock to the ground the cartridge drew
    // on. Mode 0 is the logo: a menu pixel far enough from the ground is logo, in its own colour, and one only darker
    // than it is the logo's baked shadow, kept as black at the darkening's strength. Mode 1 is the prompt: the ink's
    // coverage is how far the pixel rises from the ground toward `ink`, and its colour is the pixel with the ground
    // taken back out. Mode 2 is the stone: the clean rock itself, one texel per menu pixel.
    const char* lift_fragment = R"(
        uniform sampler2D fb_tex;
        uniform sampler2D rock_tex;
        uniform vec4 art;
        uniform vec2 pitch;
        uniform vec4 from;
        uniform int mode;
        uniform float bg_mul;
        uniform vec3 bg_add;
        uniform vec4 ring;
        uniform float ink;
        in vec2 v_uv;
        out vec4 color_out;
        const vec3 kLuma = vec3(0.299, 0.587, 0.114);
        ivec2 block(vec2 menu) {
            return ivec2(floor((menu + 0.5) * pitch));
        }
        vec3 splash(vec2 menu) {
            vec3 c = texelFetch(fb_tex, ivec2(art.xy) + block(menu), 0).rgb;
            return clamp((c - bg_add) / max(bg_mul, 1.0 / 255.0), 0.0, 1.0);
        }
        vec3 rock(vec2 menu) {
            return texelFetch(rock_tex, clamp(block(menu), ivec2(0), ivec2(art.zw) - 1), 0).rgb;
        }
        void main() {
            vec2 menu = from.xy + floor(v_uv * from.zw);
            if (mode == 2) {
                color_out = vec4(rock(menu), 1.0);
                return;
            }
            vec3 f = splash(menu);
            float lit = 0.0, bare = 0.0;
            for (int i = 0; i < 4; ++i) {
                vec2 q = vec2(ring[i], menu.y);
                lit += dot(splash(q), kLuma);
                bare += dot(rock(q), kLuma);
            }
            vec3 ground = rock(menu) * clamp(lit / max(bare, 1e-3), 0.0, 1.0);
            if (mode == 0) {
                float a = clamp((length(f - ground) * 255.0 - 18.0) / 26.0, 0.0, 1.0);
                float lr = dot(ground, kLuma);
                if (all(lessThanEqual(f, ground + 6.0 / 255.0)) && lr > 20.0 / 255.0) {
                    color_out = vec4(0.0, 0.0, 0.0, clamp(1.0 - dot(f, kLuma) / lr, 0.0, 1.0) * a);
                } else {
                    color_out = vec4(f * a, a);
                }
                return;
            }
            float lg = dot(ground, kLuma);
            float a = clamp((dot(f, kLuma) - lg - 4.0 / 255.0) / max(ink - lg, 0.08), 0.0, 1.0);
            vec3 c = clamp(ground + (f - ground) / max(a, 1.0 / 32.0), 0.0, 1.0);
            color_out = vec4(c * a, a);
        }
    )";
    // The compose. The stone is sampled at the cover position scaled onto it (`stone_scale`), softened by a 1-2-1 tap
    // kernel whose taps lie `soften` apart in stone UVs, graded (`rock_grade` is saturation, luminance and contrast,
    // with `rock_tint`) and shaded by the vignette (`fade`, `radial`). A sprite's `dst` is where it lands in window
    // pixels (x, y, w, h from the top left) and `at` its box on the sheet in sheet UVs. Its shadow is (dx, dy,
    // radius in window pixels, strength).
    const char* fragment = R"(
        uniform sampler2D stone_tex;
        uniform sampler2D sheet;
        uniform vec2 window_size;
        uniform vec2 sheet_size;
        uniform vec2 stone_scale;
        uniform vec2 soften;
        uniform vec4 fade;
        uniform vec3 radial;
        uniform vec3 rock_grade;
        uniform vec3 rock_tint;
        uniform vec3 logo_grade;
        uniform vec3 prompt_tint;
        uniform vec4 logo_dst;
        uniform vec4 logo_at;
        uniform vec4 logo_shadow;
        uniform vec4 prompt_dst;
        uniform vec4 prompt_at;
        uniform vec4 prompt_shadow;
        uniform float brightness_gamma;
        uniform float bg_mul;
        uniform vec3 bg_add;
        uniform float sprite_gain;
        in vec2 v_win;
        in vec2 v_cover;
        out vec4 color_out;
        vec2 sheet_uv(vec2 p, vec4 dst, vec4 at) {
            return at.xy + (p - dst.xy) / dst.zw * at.zw;
        }
        bool near_sprite(vec2 p, vec4 dst, float reach) {
            return all(greaterThanEqual(p, dst.xy - reach)) && all(lessThanEqual(p, dst.xy + dst.zw + reach));
        }
        // The sprite at window pixel p, premultiplied, magnified by the ringing free upscale.
        vec4 sprite(vec2 p, vec4 dst, vec4 at) {
            if (!near_sprite(p, dst, 2.0))
                return vec4(0.0);
            vec4 c = title_upscale(sheet, sheet_uv(p, dst, at), sheet_size);
            return vec4(min(c.rgb, vec3(c.a)), c.a);
        }
        // The stone at uv, bilinear between its menu pixels and softened by the 1-2-1 kernel on both axes.
        vec3 stone(vec2 uv) {
            vec3 c = vec3(0.0);
            for (int j = -1; j <= 1; ++j)
                for (int i = -1; i <= 1; ++i)
                    c += textureLod(stone_tex, uv + vec2(i, j) * soften, 0.0).rgb *
                         (float(2 - abs(i)) * float(2 - abs(j)) / 16.0);
            return c;
        }
        // How much of the sprite's shadow darkens window pixel p: its coverage offset by (dx, dy) and blurred over the
        // radius by a 4x4 cubic B-spline of taps on the mip whose texels are a tap apart.
        float shadow(vec2 p, vec4 dst, vec4 at, vec4 s) {
            if (!near_sprite(p - s.xy, dst, 2.5 * s.z + 2.0))
                return 0.0;
            vec2 uv = sheet_uv(p - s.xy, dst, at);
            vec2 step_px = vec2(max(s.z * 0.5, 0.5));
            vec2 step_uv = step_px / dst.zw * at.zw;
            float lod = max(log2(step_px.y * at.w * sheet_size.y / dst.w), 0.0);
            const vec4 w = vec4(1.0, 3.0, 3.0, 1.0) / 8.0;
            float sum = 0.0;
            for (int j = 0; j < 4; ++j)
                for (int i = 0; i < 4; ++i)
                    sum += w[i] * w[j] * textureLod(sheet, uv + (vec2(i, j) - 1.5) * step_uv, lod).a;
            return sum * s.w;
        }
        void main() {
            vec2 p = v_win * window_size;
            vec3 scene = title_grade(stone(v_cover * stone_scale), rock_grade, rock_tint) *
                         title_shade(v_win, window_size, fade, radial);
            scene *= 1.0 - sprite_gain * shadow(p, logo_dst, logo_at, logo_shadow);
            vec4 logo = sprite(p, logo_dst, logo_at) * sprite_gain;
            if (logo.a > 0.0)
                logo.rgb = title_grade(logo.rgb / logo.a, logo_grade, vec3(1.0)) * logo.a;
            scene = scene * (1.0 - logo.a) + logo.rgb;
            scene *= 1.0 - sprite_gain * shadow(p, prompt_dst, prompt_at, prompt_shadow);
            vec4 prompt = sprite(p, prompt_dst, prompt_at) * sprite_gain;
            scene = scene * (1.0 - prompt.a) + prompt.rgb * prompt_tint;
            vec3 rgb = clamp(scene * bg_mul + bg_add, 0.0, 1.0);
            if (brightness_gamma != 1.0)
                rgb = mix(vec3(0.0), pow(max(rgb, vec3(1e-6)), vec3(brightness_gamma)), greaterThan(rgb, vec3(0.0)));
            float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
            vec3 lit = vec3(greaterThan(rgb, vec3(0.0)));
            color_out = vec4(clamp(rgb + (n - 0.5) * (1.0 / 255.0) * lit, 0.0, 1.0), 1.0);
        }
    )";
    lift_program = BuildGlProgram("title lift", version, vertex, lift_fragment);
    const std::string fragment_source =
        std::string(kTitleVignetteGlsl) + kTitleGradeGlsl + kTitleUpscaleGlsl + fragment;
    program = lift_program ? BuildGlProgram("title compose", version, vertex, fragment_source.c_str()) : 0;
    if (!program) {
        if (lift_program)
            glDeleteProgram(lift_program);
        lift_program = 0;
        return false;
    }
    lift_fb_loc = glGetUniformLocation(lift_program, "fb_tex");
    lift_rock_loc = glGetUniformLocation(lift_program, "rock_tex");
    lift_pitch_loc = glGetUniformLocation(lift_program, "pitch");
    lift_art_loc = glGetUniformLocation(lift_program, "art");
    lift_from_loc = glGetUniformLocation(lift_program, "from");
    lift_mode_loc = glGetUniformLocation(lift_program, "mode");
    lift_mul_loc = glGetUniformLocation(lift_program, "bg_mul");
    lift_add_loc = glGetUniformLocation(lift_program, "bg_add");
    lift_ring_loc = glGetUniformLocation(lift_program, "ring");
    lift_ink_loc = glGetUniformLocation(lift_program, "ink");
    stone_loc = glGetUniformLocation(program, "stone_tex");
    sheet_loc = glGetUniformLocation(program, "sheet");
    win_loc = glGetUniformLocation(program, "window_size");
    sheet_size_loc = glGetUniformLocation(program, "sheet_size");
    cover_loc = glGetUniformLocation(program, "cover");
    stone_scale_loc = glGetUniformLocation(program, "stone_scale");
    soften_loc = glGetUniformLocation(program, "soften");
    fade_loc = glGetUniformLocation(program, "fade");
    radial_loc = glGetUniformLocation(program, "radial");
    rock_grade_loc = glGetUniformLocation(program, "rock_grade");
    rock_tint_loc = glGetUniformLocation(program, "rock_tint");
    logo_grade_loc = glGetUniformLocation(program, "logo_grade");
    prompt_tint_loc = glGetUniformLocation(program, "prompt_tint");
    logo_dst_loc = glGetUniformLocation(program, "logo_dst");
    logo_at_loc = glGetUniformLocation(program, "logo_at");
    logo_shadow_loc = glGetUniformLocation(program, "logo_shadow");
    prompt_dst_loc = glGetUniformLocation(program, "prompt_dst");
    prompt_at_loc = glGetUniformLocation(program, "prompt_at");
    prompt_shadow_loc = glGetUniformLocation(program, "prompt_shadow");
    gamma_loc = glGetUniformLocation(program, "brightness_gamma");
    bg_mul_loc = glGetUniformLocation(program, "bg_mul");
    bg_add_loc = glGetUniformLocation(program, "bg_add");
    gain_loc = glGetUniformLocation(program, "sprite_gain");
    glGenVertexArrays(1, std::addressof(vao));
    glGenSamplers(1, std::addressof(sampler));
    glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glSamplerParameteri(sampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(sampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenSamplers(1, std::addressof(sheet_sampler));
    glSamplerParameteri(sheet_sampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glSamplerParameteri(sheet_sampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glSamplerParameteri(sheet_sampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(sheet_sampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenTextures(1, std::addressof(sheet));
    glGenFramebuffers(1, std::addressof(sheet_fb));
    GLint prior_tex = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, std::addressof(prior_tex));
    glGenTextures(1, std::addressof(stone));
    glBindTexture(GL_TEXTURE_2D, stone);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)kTitleArtColumns, (GLsizei)kTitleArtRows, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
    glBindTexture(GL_TEXTURE_2D, (GLuint)prior_tex);
    return true;
}

inline void F3dTitleCompose::AllocateSheet(uint32_t width, uint32_t height)
{
    glBindTexture(GL_TEXTURE_2D, sheet);
    if (width != sheet_width || height != sheet_height) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)width, (GLsizei)height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
        glGenerateMipmap(GL_TEXTURE_2D);
        sheet_width = width;
        sheet_height = height;
    }
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, sheet_fb);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sheet, 0);
}

inline void F3dTitleCompose::Lift(const TitleArtRect& from, const MenuArea& at, int mode, const TitleRingTaps& ring)
{
    glViewport((GLint)at.x, (GLint)at.y, (GLsizei)at.width, (GLsizei)at.height);
    glUniform4f(lift_from_loc, (float)from.x0, (float)from.y0, (float)from.Width(), (float)from.Height());
    glUniform1i(lift_mode_loc, mode);
    glUniform4f(lift_ring_loc, (float)ring.c0, (float)ring.c1, (float)ring.c2, (float)ring.c3);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

inline bool F3dTitleCompose::Draw(const TitleComposeSource& source, uint32_t ww, uint32_t wh, float brightness_gamma,
                                  const CoverFade& cover_fade, int32_t vx, int32_t vy)
{
    const MenuArea& art = source.art;
    if (!source.fb_texture || !source.rock_texture || !art.width || !art.height || art.x + art.width > source.fb_width ||
        art.y + art.height > source.fb_height || !ww || !wh || !Prepare())
        return false;
    // The art must hold every menu pixel the lift reads, the ring columns included.
    const TitleArtPitch pitch = TitleArtPitchOf(art);
    if (pitch.x < 1.0f || pitch.y < 1.0f)
        return false;
    constexpr TitleSheet plan = PlanTitleSheet();
    const TitleLayout layout = PlanTitleLayout(ww, wh);
    const bool blend = glIsEnabled(GL_BLEND), depth = glIsEnabled(GL_DEPTH_TEST);
    const bool cull = glIsEnabled(GL_CULL_FACE), scissor = glIsEnabled(GL_SCISSOR_TEST);
    GLint prior_program, prior_vao, prior_unit, prior_tex0, prior_sampler0, prior_tex1, prior_sampler1, prior_fb;
    GLint prior_viewport[4];
    GLfloat prior_clear[4];
    glGetIntegerv(GL_CURRENT_PROGRAM, std::addressof(prior_program));
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, std::addressof(prior_vao));
    glGetIntegerv(GL_ACTIVE_TEXTURE, std::addressof(prior_unit));
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, std::addressof(prior_fb));
    glGetIntegerv(GL_VIEWPORT, prior_viewport);
    glGetFloatv(GL_COLOR_CLEAR_VALUE, prior_clear);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, std::addressof(prior_tex0));
    glGetIntegerv(GL_SAMPLER_BINDING, std::addressof(prior_sampler0));
    glActiveTexture(GL_TEXTURE1);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, std::addressof(prior_tex1));
    glGetIntegerv(GL_SAMPLER_BINDING, std::addressof(prior_sampler1));
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glBindVertexArray(vao);

    // Lift the logo and the prompt onto a cleared sheet, then build its mips.
    glActiveTexture(GL_TEXTURE1);
    AllocateSheet(plan.width, plan.height);
    glViewport(0, 0, (GLsizei)plan.width, (GLsizei)plan.height);
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glActiveTexture(GL_TEXTURE0);
    glBindSampler(0, sampler);
    glBindTexture(GL_TEXTURE_2D, source.fb_texture);
    glActiveTexture(GL_TEXTURE1);
    glBindSampler(1, sampler);
    glBindTexture(GL_TEXTURE_2D, source.rock_texture);
    glUseProgram(lift_program);
    glUniform1i(lift_fb_loc, 0);
    glUniform1i(lift_rock_loc, 1);
    glUniform4f(lift_art_loc, (float)art.x, (float)art.y, (float)art.width, (float)art.height);
    glUniform2f(lift_pitch_loc, pitch.x, pitch.y);
    glUniform1f(lift_mul_loc, cover_fade.mul);
    glUniform3f(lift_add_loc, cover_fade.add_r, cover_fade.add_g, cover_fade.add_b);
    glUniform1f(lift_ink_loc, kTitlePromptInkLevel);
    Lift(kTitleLogoBox, plan.logo, 0, kTitleLogoRingTaps);
    Lift(kTitlePromptBox, plan.prompt, 1, kTitlePromptRingTaps);
    glBindTexture(GL_TEXTURE_2D, sheet);
    glGenerateMipmap(GL_TEXTURE_2D);
    // The stone: the clean rock one texel per menu pixel. The sheet is bound on unit 1 for its mips, so the rock is
    // bound back there for the copy.
    glBindTexture(GL_TEXTURE_2D, source.rock_texture);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, stone, 0);
    constexpr TitleArtRect whole{0, 0, kTitleArtColumns, kTitleArtRows};
    Lift(whole, {0, 0, kTitleArtColumns, kTitleArtRows}, 2, kTitleLogoRingTaps);

    // Compose into the caller's framebuffer.
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)prior_fb);
    glViewport(vx, vy, (GLsizei)ww, (GLsizei)wh);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, stone);
    glActiveTexture(GL_TEXTURE1);
    glBindSampler(1, sheet_sampler);
    glBindTexture(GL_TEXTURE_2D, sheet);
    glUseProgram(program);
    glUniform1i(stone_loc, 0);
    glUniform1i(sheet_loc, 1);
    glUniform2f(win_loc, (float)ww, (float)wh);
    glUniform2f(sheet_size_loc, (float)plan.width, (float)plan.height);
    const MenuCoverWindow cover = WallpaperCoverWindow({0, 0, art.width, art.height}, ww, wh);
    glUniform4f(cover_loc, cover.center.x, cover.center.y, cover.visible.x, cover.visible.y);
    // The cover runs over the rock texture. The stone holds the same menu pixels one texel each.
    const float stone_x = (float)art.width / pitch.x / (float)kTitleArtColumns;
    const float stone_y = (float)art.height / pitch.y / (float)kTitleArtRows;
    glUniform2f(stone_scale_loc, stone_x, stone_y);
    const float soften = TitleRockSoftenStep(ww, wh);
    glUniform2f(soften_loc, soften * cover.visible.x / (float)ww * stone_x,
                soften * cover.visible.y / (float)wh * stone_y);
    const TitleVignette& v = kTitleVignette;
    glUniform4f(fade_loc, v.top_end, v.top_max, v.bottom_start, v.bottom_max);
    glUniform3f(radial_loc, v.radial_inner, v.radial_outer, v.radial_max);
    const TitleGrade& rock = kTitleRockGrade;
    glUniform3f(rock_grade_loc, rock.saturation, rock.luminance, rock.contrast);
    glUniform3f(rock_tint_loc, rock.tint_r, rock.tint_g, rock.tint_b);
    glUniform3f(logo_grade_loc, kTitleLogoGrade.saturation, kTitleLogoGrade.luminance, kTitleLogoGrade.contrast);
    glUniform3f(prompt_tint_loc, kTitlePromptTint[0], kTitlePromptTint[1], kTitlePromptTint[2]);
    // The shadows are given in window pixels at 1080p and scale with the logo.
    const float sw = (float)plan.width, sh = (float)plan.height, s = layout.scale / kTitleScaleAt1080;
    const auto sprite = [&](GLint dst_loc, GLint at_loc, GLint shadow_loc, const TitleSprite& dst, const MenuArea& at,
                            const TitleShadow& shadow) {
        glUniform4f(dst_loc, dst.x, dst.y, dst.w, dst.h);
        glUniform4f(at_loc, at.x / sw, at.y / sh, at.width / sw, at.height / sh);
        glUniform4f(shadow_loc, shadow.dx * s, shadow.dy * s, shadow.radius * s, shadow.strength);
    };
    sprite(logo_dst_loc, logo_at_loc, logo_shadow_loc, layout.logo, plan.logo, kTitleLogoShadow);
    sprite(prompt_dst_loc, prompt_at_loc, prompt_shadow_loc, layout.prompt, plan.prompt, kTitlePromptShadow);
    glUniform1f(gamma_loc, brightness_gamma);
    glUniform1f(bg_mul_loc, cover_fade.mul);
    glUniform3f(bg_add_loc, cover_fade.add_r, cover_fade.add_g, cover_fade.add_b);
    glUniform1f(gain_loc, TitleSpriteGain(cover_fade.mul));
    glDrawArrays(GL_TRIANGLES, 0, 3);

    glUseProgram(prior_program);
    glBindVertexArray(prior_vao);
    glViewport(prior_viewport[0], prior_viewport[1], prior_viewport[2], prior_viewport[3]);
    glClearColor(prior_clear[0], prior_clear[1], prior_clear[2], prior_clear[3]);
    if (scissor)
        glEnable(GL_SCISSOR_TEST);
    if (blend)
        glEnable(GL_BLEND);
    if (depth)
        glEnable(GL_DEPTH_TEST);
    if (cull)
        glEnable(GL_CULL_FACE);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, prior_tex1);
    glBindSampler(1, prior_sampler1);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, prior_tex0);
    glBindSampler(0, prior_sampler0);
    glActiveTexture(prior_unit);
    return true;
}

inline void F3dTitleCompose::Destroy()
{
    if (stone)
        glDeleteTextures(1, std::addressof(stone));
    if (sheet_fb)
        glDeleteFramebuffers(1, std::addressof(sheet_fb));
    if (sheet)
        glDeleteTextures(1, std::addressof(sheet));
    if (sheet_sampler)
        glDeleteSamplers(1, std::addressof(sheet_sampler));
    if (sampler)
        glDeleteSamplers(1, std::addressof(sampler));
    if (vao)
        glDeleteVertexArrays(1, std::addressof(vao));
    if (program)
        glDeleteProgram(program);
    if (lift_program)
        glDeleteProgram(lift_program);
    stone = sheet_fb = sheet = sheet_sampler = sampler = vao = program = lift_program = 0;
    sheet_width = sheet_height = 0;
}
} // namespace N64c
