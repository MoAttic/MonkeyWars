// SPDX-License-Identifier: GPL-3.0-or-later
// The rock cover of a frontend page. The cartridge's rock fills only the centred 4:3 frame and the rows between the VI
// margins, so on its own the pillars and the margins would be bars. The cover copies the rock layer out of the surface
// and draws it back at one uniform scale that covers every pixel, cropped evenly where the surface is the narrower fit.
// The widgets the cartridge draws next stay where they are, over the zoomed rock. On a page framed by the metal console
// whose rock covers everything before it, the cover then paints the console's lower left pane in its opening.
// The includer has the GL entry points in scope.
#pragma once
#include "f3d_menu_theme.h"
#include "f3d_shader_gl.h"
#include <algorithm>
#include <cstdint>
#include <string>

namespace N64c {
// Caller-tracked GL state to save/restore around F3dMenuCover::Draw without synchronous glGet* readbacks.
struct F3dMenuCoverState {
    GLuint draw_fbo = 0;
    GLuint read_fbo = 0;
    GLuint program = 0;
    GLuint vao = 0;
    GLuint tex0 = 0;
    GLuint sampler0 = 0;
    GLenum active_unit = GL_TEXTURE0;
    GLint viewport[4] = {0, 0, 0, 0};
    GLint scissor[4] = {0, 0, 0, 0};
    bool blend = false;
    bool depth = false;
    bool cull = false;
    bool scissor_enabled = false;
    int samples = 1; // the draw framebuffer's sample count: above 1 it resolves before the area is moved
};

// Draws a planned cover (PlanMenuCover in f3d_menu_theme.h).
class F3dMenuCover {
  public:
    bool Warmup() { return Prepare(); }
    // Copies pass.area out of the bound draw framebuffer (or reuses the cached rock texture when cache_key != 0
    // matches the last capture of the same area and seam parameters). With capture_only (the Title's clean rock) the
    // surface is then cleared to black. Otherwise the copy is drawn back over the whole surface at the cover zoom,
    // around the kept panel, and the console pane is painted over it. When tracked_state is non-null, GL state is
    // restored from it with zero glGet*/glIsEnabled readbacks.
    void Draw(const MenuCoverPass& pass, bool capture_only, uint64_t cache_key = 0,
              const F3dMenuCoverState* tracked_state = nullptr);
    // The copied rock, for the Title compose. 0 until a cover was drawn.
    GLuint Texture() const { return copy_width && copy_height ? texture : 0; }
    void InvalidateCache() { cached_key = 0; }
    // Whether Draw would reuse the kept copy for this pass and key without reading the surface.
    bool WouldHit(const MenuCoverPass& pass, uint64_t cache_key) const
    {
        if (!pass || !program)
            return false;
        const bool bridge = !pass.seam.Empty() && pass.seam_band > 0;
        return cache_key != 0 && cache_key == cached_key && copy_width == pass.area.width &&
               copy_height == pass.area.height && cached_bridge == bridge &&
               (!bridge || (cached_seam_x0 == pass.seam.x0 && cached_seam_y0 == pass.seam.y0 &&
                            cached_seam_x1 == pass.seam.x1 && cached_seam_y1 == pass.seam.y1 &&
                            cached_seam_band == pass.seam_band));
    }
    uint64_t CachedKey() const { return cached_key; }
    // Called once for every picture shown. The cover images hold memory the size of the rock area only while a page
    // that draws the cover is up: after kIdleFrames pictures without one they are given back, and the next cover
    // draw allocates them again at the size it needs.
    void EndFrame();
    void Destroy();

  private:
    bool Prepare();
    // Allocates the RGBA8 image of `name` at w x h behind `framebuffer` when its size changes. Leaves the framebuffer
    // bound for drawing and the texture bound to the active unit.
    static void Allocate(GLuint name, GLuint framebuffer, uint32_t w, uint32_t h, uint32_t& width, uint32_t& height);
    GLuint program = 0, simple_program = 0, pane_program = 0, seam_program = 0, vao = 0, texture = 0, target = 0;
    GLuint raw = 0, raw_target = 0; // the copy as drawn, before the seam bridge writes `texture`
    // A multisampled surface resolves into this image first: a resolve blit takes equal source and destination
    // rectangles, so the area cannot be resolved and moved to the origin in one blit (GL_INVALID_OPERATION).
    GLuint resolved = 0, resolved_target = 0;
    uint32_t resolved_width = 0, resolved_height = 0;
    GLint visible_loc = -1, center_loc = -1, hole_loc = -1, simple_visible_loc = -1, simple_center_loc = -1;
    GLint shadow_extent_loc = -1, shadow_shape_loc = -1, simple_shadow_extent_loc = -1, simple_shadow_shape_loc = -1;
    GLint pane_rows_loc = -1, pane_lit_loc = -1, pane_dark_loc = -1, seam_box_loc = -1, seam_band_loc = -1;
    uint32_t copy_width = 0, copy_height = 0, raw_width = 0, raw_height = 0;
    static constexpr uint32_t kIdleFrames = 30;
    void Release();
    uint32_t idle_frames = 0;
    bool drawn_this_frame = false;
    uint64_t cached_key = 0;
    bool cached_bridge = false;
    int32_t cached_seam_x0 = 0, cached_seam_y0 = 0, cached_seam_x1 = 0, cached_seam_y1 = 0, cached_seam_band = 0;
};

inline bool F3dMenuCover::Prepare()
{
    if (program)
        return true;
#ifdef USE_OPENGLES
    const char* version = "#version 300 es\nprecision highp float;\nprecision highp int;\n";
#else
    const char* version = "#version 330 core\n";
#endif
    const char* vertex = R"(
        uniform vec2 visible;
        uniform vec2 center;
        out vec2 v_uv;
        out vec2 v_win;
        void main() {
            vec2 where = vec2(gl_VertexID == 1 ? 2.0 : 0.0, gl_VertexID == 2 ? 2.0 : 0.0);
            gl_Position = vec4(where * 2.0 - 1.0, 0.0, 1.0);
            v_uv = center + (where - 0.5) * visible;
            v_win = vec2(where.x, 1.0 - where.y);
        }
    )";
    // The rock texture holds the cartridge's rock as drawn. visible is the part of it one cover zoom shows,
    // centred. hole (u0, v0, u1, v1 in rock UVs) is a 3D panel inside the copied rock texture so zoomed samples
    // never copy 3D preview pixels into the pillars. The procedural backdrop shadow (kMenuBackdropShadow over the
    // presented size, shadow_extent) darkens the window's own edges equally at every aspect.
    const std::string simple_fragment = std::string(kBackdropShadowGlsl) + R"(
        uniform sampler2D rock;
        uniform vec2 shadow_extent;
        uniform vec2 shadow_shape;
        in vec2 v_uv;
        in vec2 v_win;
        out vec4 color_out;
        void main() {
            vec4 c = texture(rock, v_uv);
            color_out = vec4(c.rgb * backdrop_shadow(v_win, shadow_extent, shadow_shape), c.a);
        }
    )";
    const std::string fragment = std::string(kBackdropShadowGlsl) + R"(
        uniform sampler2D rock;
        uniform vec4 hole;
        uniform vec2 shadow_extent;
        uniform vec2 shadow_shape;
        in vec2 v_uv;
        in vec2 v_win;
        out vec4 color_out;
        void main() {
            vec2 uv = v_uv;
            float sh = backdrop_shadow(v_win, shadow_extent, shadow_shape);
            if (uv.x >= hole.x && uv.x <= hole.z &&
                uv.y >= hole.y && uv.y <= hole.w) {
                vec4 accum = vec4(0.0);
                float sum_w = 0.0;
                float u_l = 2.0 * hole.x - uv.x;
                if (hole.x > 1e-4 && u_l > 0.0) {
                    float d = max(uv.x - hole.x, 0.0);
                    float w = clamp(u_l / hole.x, 0.0, 1.0) / (d * d + 1e-6);
                    accum += texture(rock, vec2(clamp(u_l, 0.0, hole.x), uv.y)) * w;
                    sum_w += w;
                }
                float u_r = 2.0 * hole.z - uv.x;
                if (1.0 - hole.z > 1e-4 && 1.0 - u_r > 0.0) {
                    float d = max(hole.z - uv.x, 0.0);
                    float w = clamp((1.0 - u_r) / (1.0 - hole.z), 0.0, 1.0) / (d * d + 1e-6);
                    accum += texture(rock, vec2(clamp(u_r, hole.z, 1.0), uv.y)) * w;
                    sum_w += w;
                }
                float v_b = 2.0 * hole.y - uv.y;
                if (hole.y > 1e-4 && v_b > 0.0) {
                    float d = max(uv.y - hole.y, 0.0);
                    float w = clamp(v_b / hole.y, 0.0, 1.0) / (d * d + 1e-6);
                    accum += texture(rock, vec2(uv.x, clamp(v_b, 0.0, hole.y))) * w;
                    sum_w += w;
                }
                float v_t = 2.0 * hole.w - uv.y;
                if (1.0 - hole.w > 1e-4 && 1.0 - v_t > 0.0) {
                    float d = max(hole.w - uv.y, 0.0);
                    float w = clamp((1.0 - v_t) / (1.0 - hole.w), 0.0, 1.0) / (d * d + 1e-6);
                    accum += texture(rock, vec2(uv.x, clamp(v_t, hole.w, 1.0))) * w;
                    sum_w += w;
                }
                if (sum_w > 0.0) {
                    vec4 avg = accum / sum_w;
                    color_out = vec4(avg.rgb * sh, avg.a);
                    return;
                }
                float top = 1.0 - hole.w;
                float bottom = hole.y;
                float right = 1.0 - hole.z;
                float left = hole.x;
                if (top >= bottom && top >= hole.w - hole.y)
                    uv.y = min(1.0, 2.0 * hole.w - uv.y);
                else if (bottom >= hole.w - hole.y)
                    uv.y = max(0.0, 2.0 * hole.y - uv.y);
                else if (right >= left)
                    uv.x = min(1.0, 2.0 * hole.z - uv.x);
                else
                    uv.x = max(0.0, 2.0 * hole.x - uv.x);
            }
            vec4 c = texture(rock, uv);
            color_out = vec4(c.rgb * sh, c.a);
        }
    )";
    // The console pane (MenuConsolePaneArea): opaque glass of one menu row of dark amber over one of near black, the
    // scanlines of the console's upper left pane. rows = (origin, pitch) of the surface's menu rows in pixels.
    const char* pane_vertex = R"(
        void main() {
            gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0, 0.0, 1.0);
        }
    )";
    const char* pane_fragment = R"(
        uniform vec2 rows;
        uniform vec3 lit;
        uniform vec3 dark;
        out vec4 color_out;
        void main() {
            float row = floor((gl_FragCoord.y - rows.x) / rows.y);
            color_out = vec4(mod(row, 2.0) >= 1.0 ? lit : dark, 1.0);
        }
    )";
    // The seam bridge (MenuInsetSeam): across each edge of the inset's box, the 2 * band texels around the edge take the
    // straight line between the texels just past them. At a corner, where both bands meet, the texel is interpolated
    // between the four texels diagonally past the corner square, none of which lies in either band.
    const char* seam_fragment = R"(
        uniform sampler2D raw;
        uniform ivec4 box;
        uniform int band;
        out vec4 color_out;
        vec4 at(ivec2 p) { return texelFetch(raw, clamp(p, ivec2(0), textureSize(raw, 0) - 1), 0); }
        // Where p lies across the band of edge, 0 at the texel before it to 1 at the texel after it.
        float across(int p, int edge) { return float(p - (edge - band - 1)) / float(2 * band + 1); }
        bool in_band(int p, int edge) { return p >= edge - band && p < edge + band; }
        void main() {
            ivec2 p = ivec2(gl_FragCoord.xy);
            bool rows = p.y >= box.y - band && p.y < box.w + band, columns = p.x >= box.x - band && p.x < box.z + band;
            int ex = !rows ? -1 : in_band(p.x, box.x) ? box.x : in_band(p.x, box.z) ? box.z : -1;
            int ey = !columns ? -1 : in_band(p.y, box.y) ? box.y : in_band(p.y, box.w) ? box.w : -1;
            ivec2 lo = ivec2(ex, ey) - band - 1, hi = ivec2(ex, ey) + band;
            if (ex >= 0 && ey >= 0) {
                vec2 t = vec2(across(p.x, ex), across(p.y, ey));
                color_out = mix(mix(at(lo), at(ivec2(hi.x, lo.y)), t.x), mix(at(ivec2(lo.x, hi.y)), at(hi), t.x), t.y);
            } else if (ex >= 0) {
                color_out = mix(at(ivec2(lo.x, p.y)), at(ivec2(hi.x, p.y)), across(p.x, ex));
            } else if (ey >= 0) {
                color_out = mix(at(ivec2(p.x, lo.y)), at(ivec2(p.x, hi.y)), across(p.y, ey));
            } else {
                color_out = at(p);
            }
        }
    )";
    program = BuildGlProgram("menu cover", version, vertex, fragment.c_str());
    simple_program = program ? BuildGlProgram("menu cover simple", version, vertex, simple_fragment.c_str()) : 0;
    pane_program = simple_program ? BuildGlProgram("menu console pane", version, pane_vertex, pane_fragment) : 0;
    seam_program = pane_program ? BuildGlProgram("menu cover seam", version, pane_vertex, seam_fragment) : 0;
    if (!seam_program) {
        Destroy();
        return false;
    }
    GLint prior_texture, unit;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prior_texture);
    for (GLuint* name : {&texture, &raw, &resolved}) {
        glGenTextures(1, name);
        glBindTexture(GL_TEXTURE_2D, *name);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    glBindTexture(GL_TEXTURE_2D, (GLuint)prior_texture);
    glActiveTexture((GLenum)unit);
    glGenFramebuffers(1, &target);
    glGenFramebuffers(1, &raw_target);
    glGenFramebuffers(1, &resolved_target);
    glGenVertexArrays(1, &vao);
    visible_loc = glGetUniformLocation(program, "visible");
    center_loc = glGetUniformLocation(program, "center");
    hole_loc = glGetUniformLocation(program, "hole");
    simple_visible_loc = glGetUniformLocation(simple_program, "visible");
    simple_center_loc = glGetUniformLocation(simple_program, "center");
    shadow_extent_loc = glGetUniformLocation(program, "shadow_extent");
    shadow_shape_loc = glGetUniformLocation(program, "shadow_shape");
    simple_shadow_extent_loc = glGetUniformLocation(simple_program, "shadow_extent");
    simple_shadow_shape_loc = glGetUniformLocation(simple_program, "shadow_shape");
    pane_rows_loc = glGetUniformLocation(pane_program, "rows");
    pane_lit_loc = glGetUniformLocation(pane_program, "lit");
    pane_dark_loc = glGetUniformLocation(pane_program, "dark");
    seam_box_loc = glGetUniformLocation(seam_program, "box");
    seam_band_loc = glGetUniformLocation(seam_program, "band");
    return true;
}

inline void F3dMenuCover::Allocate(GLuint name, GLuint framebuffer, uint32_t w, uint32_t h, uint32_t& width,
                                   uint32_t& height)
{
    glBindTexture(GL_TEXTURE_2D, name);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, framebuffer);
    if (width == w && height == h)
        return;
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)w, (GLsizei)h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, name, 0);
    width = w;
    height = h;
}

inline void F3dMenuCover::Draw(const MenuCoverPass& pass, bool capture_only, uint64_t cache_key,
                               const F3dMenuCoverState* tracked_state)
{
    if (!pass || !Prepare())
        return;
    drawn_this_frame = true;
    const MenuArea& area = pass.area;
    GLint prior_program = 0, prior_vao = 0, read_target = 0, draw_target = 0;
    GLint viewport[4] = {0, 0, 0, 0}, scissor_box[4] = {0, 0, 0, 0};
    GLint unit = GL_TEXTURE0, prior_texture = 0, sampler = 0;
    bool blend = false, depth = false, cull = false, clipped = false;
    GLint samples = 1;
    if (tracked_state) {
        samples = tracked_state->samples;
        prior_program = (GLint)tracked_state->program;
        prior_vao = (GLint)tracked_state->vao;
        read_target = (GLint)tracked_state->read_fbo;
        draw_target = (GLint)tracked_state->draw_fbo;
        for (int i = 0; i < 4; ++i) {
            viewport[i] = tracked_state->viewport[i];
            scissor_box[i] = tracked_state->scissor[i];
        }
        unit = (GLint)tracked_state->active_unit;
        prior_texture = (GLint)tracked_state->tex0;
        sampler = (GLint)tracked_state->sampler0;
        blend = tracked_state->blend;
        depth = tracked_state->depth;
        cull = tracked_state->cull;
        clipped = tracked_state->scissor_enabled;
        glActiveTexture(GL_TEXTURE0);
    } else {
        glGetIntegerv(GL_CURRENT_PROGRAM, &prior_program);
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &prior_vao);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read_target);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw_target);
        glGetIntegerv(GL_SAMPLES, &samples);
        glGetIntegerv(GL_VIEWPORT, viewport);
        glGetIntegerv(GL_SCISSOR_BOX, scissor_box);
        glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &prior_texture);
        glGetIntegerv(GL_SAMPLER_BINDING, &sampler);
        blend = glIsEnabled(GL_BLEND);
        depth = glIsEnabled(GL_DEPTH_TEST);
        cull = glIsEnabled(GL_CULL_FACE);
        clipped = glIsEnabled(GL_SCISSOR_TEST);
    }
    if (blend || !tracked_state)
        glDisable(GL_BLEND);
    if (depth || !tracked_state)
        glDisable(GL_DEPTH_TEST);
    if (cull || !tracked_state)
        glDisable(GL_CULL_FACE);
    // Always off, whatever the caller's tracked state says: the scissor clips glBlitFramebuffer too, and a tracked state
    // that is not yet known (a backend that has not set the scissor) reads as off while the test is on. The one clip
    // that stays on is the console pane strips below, which set their own.
    glDisable(GL_SCISSOR_TEST);

    // A blit between equal rectangles also resolves a multisampled surface. With a seam to bridge the copy lands in
    // `raw` and the bridge draws it into `texture`. When the caller supplies a matching non-zero cache_key for the
    // same area and seam parameters, reuse `texture` in place and avoid breaking the active FBO render pass.
    const bool bridge = !pass.seam.Empty() && pass.seam_band > 0;
    const bool cache_hit = cache_key != 0 && cache_key == cached_key && copy_width == area.width &&
                           copy_height == area.height && cached_bridge == bridge &&
                           (!bridge || (cached_seam_x0 == pass.seam.x0 && cached_seam_y0 == pass.seam.y0 &&
                                        cached_seam_x1 == pass.seam.x1 && cached_seam_y1 == pass.seam.y1 &&
                                        cached_seam_band == pass.seam_band));
    if (!cache_hit) {
        // A multisampled surface (the caller's tracked sample count) is resolved first, into an image the area's
        // rectangle lies in, by a blit of equal rectangles: the one blit it allows, since it may not move or scale. The
        // copy to the origin then reads that image. Moving the area straight out of a multisampled surface raised
        // GL_INVALID_OPERATION on OpenGL ES and left the cover holding stale memory. A single sampled surface is
        // copied straight, with no query of the GL and no second blit.
        GLuint source = (GLuint)draw_target;
        if (samples > 1) {
            const uint32_t extent_w = area.x + area.width, extent_h = area.y + area.height;
            Allocate(resolved, resolved_target, extent_w, extent_h, resolved_width, resolved_height);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)draw_target);
            glBlitFramebuffer((GLint)area.x, (GLint)area.y, (GLint)extent_w, (GLint)extent_h, (GLint)area.x,
                              (GLint)area.y, (GLint)extent_w, (GLint)extent_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
            source = resolved_target;
        }
        if (bridge)
            Allocate(raw, raw_target, area.width, area.height, raw_width, raw_height);
        else
            Allocate(texture, target, area.width, area.height, copy_width, copy_height);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, source);
        glBlitFramebuffer((GLint)area.x, (GLint)area.y, (GLint)(area.x + area.width), (GLint)(area.y + area.height), 0,
                          0, (GLint)area.width, (GLint)area.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        if (bridge) {
            Allocate(texture, target, area.width, area.height, copy_width, copy_height);
            glBindTexture(GL_TEXTURE_2D, raw);
            glBindSampler(0, 0);
            glViewport(0, 0, (GLsizei)area.width, (GLsizei)area.height);
            glUseProgram(seam_program);
            glUniform4i(seam_box_loc, pass.seam.x0, pass.seam.y0, pass.seam.x1, pass.seam.y1);
            glUniform1i(seam_band_loc, pass.seam_band);
            glBindVertexArray(vao);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            // The raw copy keeps its size for the next bridge of the same area: shrinking it after each bridge made
            // every frame of a moving page allocate it anew. EndFrame gives it back once no cover is drawn.
            glBindTexture(GL_TEXTURE_2D, texture);
        }
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)draw_target);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)read_target);
        glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
        cached_key = cache_key;
        cached_bridge = bridge;
        cached_seam_x0 = pass.seam.x0;
        cached_seam_y0 = pass.seam.y0;
        cached_seam_x1 = pass.seam.x1;
        cached_seam_y1 = pass.seam.y1;
        cached_seam_band = pass.seam_band;
    } else if (!capture_only) {
        glBindTexture(GL_TEXTURE_2D, texture);
    }

    if (capture_only) {
        // Clear the synthetic full-opacity rock capture from the Title framebuffer so the Title image widget
        // blends against black (matching original N64 and avoiding double-blend against zoomed rock when fading).
        if (tracked_state) {
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
        } else {
            GLfloat clear_color[4];
            glGetFloatv(GL_COLOR_CLEAR_VALUE, clear_color);
            glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT);
            glClearColor(clear_color[0], clear_color[1], clear_color[2], clear_color[3]);
        }
    } else {
        const MenuCover& visible = pass.window.visible;
        const MenuCover& center = pass.window.center;
        const PanelArea& keep = pass.cut.keep;
        const MenuUvRect& hole = pass.cut.hole;
        glBindSampler(0, 0);
        glViewport(0, 0, (GLsizei)pass.width, (GLsizei)pass.height);
        const float shadow_w = (float)(pass.target.width ? pass.target.width : pass.width);
        const float shadow_h = (float)(pass.target.height ? pass.target.height : pass.height);
        if (!hole.Empty()) {
            glUseProgram(program);
            glUniform2f(visible_loc, visible.x, visible.y);
            glUniform2f(center_loc, center.x, center.y);
            glUniform4f(hole_loc, hole.u0, hole.v0, hole.u1, hole.v1);
            glUniform2f(shadow_extent_loc, shadow_w, shadow_h);
            glUniform2f(shadow_shape_loc, kMenuBackdropShadow.strength, kMenuBackdropShadow.band);
        } else {
            glUseProgram(simple_program);
            glUniform2f(simple_visible_loc, visible.x, visible.y);
            glUniform2f(simple_center_loc, center.x, center.y);
            glUniform2f(simple_shadow_extent_loc, shadow_w, shadow_h);
            glUniform2f(simple_shadow_shape_loc, kMenuBackdropShadow.strength, kMenuBackdropShadow.band);
        }
        glBindVertexArray(vao);
        const int iw = (int)pass.width, ih = (int)pass.height;
        if (keep.Empty()) {
            glDrawArrays(GL_TRIANGLES, 0, 3);
        } else {
            // Draw up to four non-overlapping scissor strips around the kept 3D panel to avoid per-pixel discard.
            const int kx0 = std::clamp(keep.x0, 0, iw);
            const int ky0 = std::clamp(keep.y0, 0, ih);
            const int kx1 = std::clamp(keep.x1, kx0, iw);
            const int ky1 = std::clamp(keep.y1, ky0, ih);
            glEnable(GL_SCISSOR_TEST);
            if (ky0 > 0) {
                glScissor(0, 0, iw, ky0);
                glDrawArrays(GL_TRIANGLES, 0, 3);
            }
            if (ky1 < ih) {
                glScissor(0, ky1, iw, ih - ky1);
                glDrawArrays(GL_TRIANGLES, 0, 3);
            }
            if (ky1 > ky0) {
                if (kx0 > 0) {
                    glScissor(0, ky0, kx0, ky1 - ky0);
                    glDrawArrays(GL_TRIANGLES, 0, 3);
                }
                if (kx1 < iw) {
                    glScissor(kx1, ky0, iw - kx1, ky1 - ky0);
                    glDrawArrays(GL_TRIANGLES, 0, 3);
                }
            }
        }
        const PanelArea& pane = pass.pane;
        const int px0 = std::clamp(pane.x0, 0, iw), py0 = std::clamp(pane.y0, 0, ih);
        const int px1 = std::clamp(pane.x1, px0, iw), py1 = std::clamp(pane.y1, py0, ih);
        if (px1 > px0 && py1 > py0 && pass.rows.pitch > 0.0f) {
            glEnable(GL_SCISSOR_TEST);
            glScissor(px0, py0, px1 - px0, py1 - py0);
            glUseProgram(pane_program);
            glUniform2f(pane_rows_loc, pass.rows.origin, pass.rows.pitch);
            glUniform3f(pane_lit_loc, kConsolePaneLit[0], kConsolePaneLit[1], kConsolePaneLit[2]);
            glUniform3f(pane_dark_loc, kConsolePaneDark[0], kConsolePaneDark[1], kConsolePaneDark[2]);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
    }

    glBindVertexArray((GLuint)prior_vao);
    glUseProgram((GLuint)prior_program);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    glScissor(scissor_box[0], scissor_box[1], scissor_box[2], scissor_box[3]);
    if (!cache_hit)
        glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)read_target);
    if (sampler != 0 || !tracked_state)
        glBindSampler(0, (GLuint)sampler);
    glBindTexture(GL_TEXTURE_2D, (GLuint)prior_texture);
    glActiveTexture((GLenum)unit);
    if (clipped)
        glEnable(GL_SCISSOR_TEST);
    else
        glDisable(GL_SCISSOR_TEST);
    if (blend)
        glEnable(GL_BLEND);
    if (depth)
        glEnable(GL_DEPTH_TEST);
    if (cull)
        glEnable(GL_CULL_FACE);
}

inline void F3dMenuCover::EndFrame()
{
    if (drawn_this_frame) {
        drawn_this_frame = false;
        idle_frames = 0;
        return;
    }
    if (!copy_width && !copy_height && !raw_width && !raw_height && !resolved_width && !resolved_height)
        return;
    if (++idle_frames >= kIdleFrames)
        Release();
}

// Gives the memory of both cover images back to the GL, leaving their names and framebuffers to be filled again.
inline void F3dMenuCover::Release()
{
    GLint prior_texture = 0, unit = GL_TEXTURE0;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prior_texture);
    for (GLuint name : {texture, raw, resolved}) {
        if (!name)
            continue;
        glBindTexture(GL_TEXTURE_2D, name);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    }
    glBindTexture(GL_TEXTURE_2D, (GLuint)prior_texture);
    glActiveTexture((GLenum)unit);
    copy_width = copy_height = raw_width = raw_height = resolved_width = resolved_height = 0;
    cached_key = 0;
    idle_frames = 0;
}

inline void F3dMenuCover::Destroy()
{
    if (vao)
        glDeleteVertexArrays(1, &vao);
    if (program)
        glDeleteProgram(program);
    if (simple_program)
        glDeleteProgram(simple_program);
    if (pane_program)
        glDeleteProgram(pane_program);
    if (seam_program)
        glDeleteProgram(seam_program);
    for (GLuint* framebuffer : {&target, &raw_target, &resolved_target})
        if (*framebuffer)
            glDeleteFramebuffers(1, framebuffer);
    for (GLuint* name : {&texture, &raw, &resolved})
        if (*name)
            glDeleteTextures(1, name);
    program = simple_program = pane_program = seam_program = vao = texture = target = raw = raw_target = 0;
    resolved = resolved_target = 0;
    copy_width = copy_height = raw_width = raw_height = resolved_width = resolved_height = 0;
    cached_key = 0;
    cached_bridge = false;
    cached_seam_x0 = cached_seam_y0 = cached_seam_x1 = cached_seam_y1 = cached_seam_band = 0;
}
} // namespace N64c
