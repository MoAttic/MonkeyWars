// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "f3d_shader_gl.h"
#include <array>
#include <memory>

namespace N64c {
struct F3dBlitRect {
    GLint x, y, width, height;
};

struct F3dBlitGlState {
    GLuint program = 0;
    GLuint vao = 0;
    GLenum active_unit = GL_TEXTURE0;
    GLuint tex0 = 0;
    GLuint sampler0 = 0;
    GLint viewport[4] = {};
    bool blend = false;
    bool depth = false;
    bool cull = false;
};

// Area-weighted colour copy. The caller owns the target framebuffer and source texture.
class F3dAreaBlit {
  public:
    bool Warmup() { return Prepare(); }
    bool Draw(GLuint texture, F3dBlitRect source, F3dBlitRect target, bool reverse_y,
              bool restore = false, GLint step_x = 1, GLint step_y = 1,
              const std::array<float, 4>* nearest_bounds = nullptr, float brightness_gamma = 1.0f,
              const F3dBlitGlState* tracked = nullptr);
    void Destroy();

  private:
    bool Prepare();
    GLuint program = 0, vao = 0;
    GLint source_rect = -1, target_rect = -1, flip_y = -1;
    GLint restore_step = -1, nearest_rect = -1, gamma_loc = -1;
};

inline bool F3dAreaBlit::Prepare()
{
    if (program) return true;
#ifdef USE_OPENGLES
    const char* version = "#version 300 es\nprecision highp float;\nprecision highp int;\n";
#else
    const char* version = "#version 330 core\n";
#endif
    const char* vertex = R"(
        void main() {
            gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0,
                               gl_VertexID == 2 ? 3.0 : -1.0, 0.0, 1.0);
        }
    )";
    // As in the world target's area filter, count overlaps in integer units
    // of one destination pixel per axis.
    const char* fragment = R"(
        uniform sampler2D source_pixels;
        uniform ivec4 source_rect;
        uniform ivec4 target_rect;
        uniform bool flip_y;
        uniform ivec2 restore_step;
        uniform vec4 nearest_rect;
        uniform float brightness_gamma;
        out vec4 color_out;
        vec4 apply_gamma(vec4 color) {
            vec3 rgb = clamp(color.rgb, 0.0, 1.0);
            if (brightness_gamma != 1.0) {
                rgb = mix(vec3(0.0), pow(max(rgb, vec3(1e-6)), vec3(brightness_gamma)), greaterThan(rgb, vec3(0.0)));
            }
            return vec4(rgb, 1.0);
        }
        vec4 fetch_color(ivec2 point) {
            vec4 pixel = texelFetch(source_pixels, point, 0);
            if (restore_step.x == 0) return pixel;
            ivec3 center = ivec3(round(pixel.rgb * 255.0)) >> 3;
            ivec3 adjustment = ivec3(0);
            ivec2 last = textureSize(source_pixels, 0) - 1;
            for (int y = -1; y <= 1; ++y) {
                for (int x = -1; x <= 1; ++x) {
                    if (x == 0 && y == 0) continue;
                    ivec2 neighbor = clamp(point + ivec2(x, y) * restore_step, ivec2(0), last);
                    ivec3 sample5 = ivec3(round(texelFetch(source_pixels, neighbor, 0).rgb * 255.0)) >> 3;
                    adjustment += sign(sample5 - center);
                }
            }
            return vec4(vec3(((center << 3) + adjustment) & 255) / 255.0, pixel.a);
        }
        void main() {
            if (nearest_rect.z > nearest_rect.x) {
                vec2 position = (gl_FragCoord.xy - nearest_rect.xy) / (nearest_rect.zw - nearest_rect.xy);
                if (any(lessThan(position, vec2(0.0))) || any(greaterThanEqual(position, vec2(1.0))))
                    discard;
                ivec2 size = source_rect.zw;
                ivec2 sample_pos = min(ivec2(position * vec2(size)), size - 1);
                if (flip_y) sample_pos.y = size.y - 1 - sample_pos.y;
                color_out = apply_gamma(texelFetch(source_pixels, source_rect.xy + sample_pos, 0));
                return;
            }
            ivec2 pixel = ivec2(gl_FragCoord.xy) - target_rect.xy;
            if (flip_y) pixel.y = target_rect.w - 1 - pixel.y;
            ivec2 source_size = source_rect.zw;
            ivec2 target_size = target_rect.zw;
            if (restore_step.x != 0 && source_size.y == target_size.y) {
                ivec2 nearest = ((2 * pixel + 1) * source_size) / (2 * target_size);
                color_out = apply_gamma(fetch_color(source_rect.xy + nearest));
                return;
            }
            ivec2 begin = pixel * source_size;
            ivec2 end = begin + source_size;
            ivec2 first = begin / target_size;
            ivec2 last = (end - 1) / target_size;
            vec4 sum = vec4(0.0);
            for (int y = first.y; y <= last.y; ++y) {
                int wy = min((y + 1) * target_size.y, end.y) - max(y * target_size.y, begin.y);
                for (int x = first.x; x <= last.x; ++x) {
                    int wx = min((x + 1) * target_size.x, end.x) - max(x * target_size.x, begin.x);
                    sum += fetch_color(source_rect.xy + ivec2(x, y)) * (float(wx) * float(wy));
                }
            }
            color_out = apply_gamma(sum / (float(source_size.x) * float(source_size.y)));
        }
    )";
    program = BuildGlProgram("area blit", version, vertex, fragment);
    if (!program) return false;
    source_rect = glGetUniformLocation(program, "source_rect");
    target_rect = glGetUniformLocation(program, "target_rect");
    flip_y = glGetUniformLocation(program, "flip_y");
    restore_step = glGetUniformLocation(program, "restore_step");
    nearest_rect = glGetUniformLocation(program, "nearest_rect");
    gamma_loc = glGetUniformLocation(program, "brightness_gamma");
    glGenVertexArrays(1, std::addressof(vao));
    return true;
}

inline bool F3dAreaBlit::Draw(GLuint texture, F3dBlitRect source, F3dBlitRect target, bool reverse_y,
                             bool restore, GLint step_x, GLint step_y, const std::array<float, 4>* nearest_bounds,
                             float brightness_gamma, const F3dBlitGlState* tracked)
{
    if (!texture || source.width <= 0 || source.height <= 0 || target.width <= 0 || target.height <= 0 || !Prepare())
        return false;
    bool blend = false, depth = false, cull = false;
    GLint prior_program = 0, prior_vao = 0, prior_unit = GL_TEXTURE0, prior_texture = 0, prior_sampler = 0;
    GLint prior_viewport[4] = {};
    if (tracked) {
        blend = tracked->blend;
        depth = tracked->depth;
        cull = tracked->cull;
        prior_program = (GLint)tracked->program;
        prior_vao = (GLint)tracked->vao;
        prior_unit = (GLint)tracked->active_unit;
        prior_texture = (GLint)tracked->tex0;
        prior_sampler = (GLint)tracked->sampler0;
        for (int i = 0; i < 4; ++i) prior_viewport[i] = tracked->viewport[i];
        glActiveTexture(GL_TEXTURE0);
    } else {
        blend = glIsEnabled(GL_BLEND);
        depth = glIsEnabled(GL_DEPTH_TEST);
        cull = glIsEnabled(GL_CULL_FACE);
        glGetIntegerv(GL_CURRENT_PROGRAM, std::addressof(prior_program));
        glGetIntegerv(GL_VERTEX_ARRAY_BINDING, std::addressof(prior_vao));
        glGetIntegerv(GL_ACTIVE_TEXTURE, std::addressof(prior_unit));
        glGetIntegerv(GL_VIEWPORT, prior_viewport);
        glActiveTexture(GL_TEXTURE0);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, std::addressof(prior_texture));
        glGetIntegerv(GL_SAMPLER_BINDING, std::addressof(prior_sampler));
    }
    glBindSampler(0, 0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glViewport(target.x, target.y, target.width, target.height);
    glBindVertexArray(vao);
    glUseProgram(program);
    glUniform4i(source_rect, source.x, source.y, source.width, source.height);
    glUniform4i(target_rect, target.x, target.y, target.width, target.height);
    glUniform1i(flip_y, reverse_y);
    glUniform2i(restore_step, restore ? step_x : 0, restore ? step_y : 0);
    static constexpr std::array<float, 4> no_nearest{};
    glUniform4fv(nearest_rect, 1, nearest_bounds ? nearest_bounds->data() : no_nearest.data());
    glUniform1f(gamma_loc, brightness_gamma);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glUseProgram(prior_program);
    glBindVertexArray(prior_vao);
    glViewport(prior_viewport[0], prior_viewport[1], prior_viewport[2], prior_viewport[3]);
    if (blend) glEnable(GL_BLEND);
    if (depth) glEnable(GL_DEPTH_TEST);
    if (cull) glEnable(GL_CULL_FACE);
    glBindTexture(GL_TEXTURE_2D, prior_texture);
    glBindSampler(0, prior_sampler);
    glActiveTexture(prior_unit);
    return true;
}

inline void F3dAreaBlit::Destroy()
{
    if (vao) glDeleteVertexArrays(1, std::addressof(vao));
    if (program) glDeleteProgram(program);
    vao = program = 0;
}
}
