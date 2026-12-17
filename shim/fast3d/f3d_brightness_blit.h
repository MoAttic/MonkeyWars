// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "f3d_area_blit.h"
#include "f3d_shader_gl.h"

namespace N64c {
// Presentation blit with display gamma adjustment. Used when brightness differs from the
// 50 percent neutral default so darkening and brightening apply cleanly at scanout without
// mutating source texture state or touching the Fast3D backend cache.
class F3dBrightnessBlit {
  public:
    bool Warmup() { return Prepare(); }
    bool Draw(GLuint texture, uint32_t tex_width, uint32_t tex_height, F3dBlitRect source, F3dBlitRect target,
              bool reverse_y, bool filtered, float brightness_gamma, const F3dBlitGlState* tracked = nullptr);
    void Destroy();

  private:
    bool Prepare();
    GLuint program = 0, vao = 0;
    GLuint linear_sampler = 0, nearest_sampler = 0;
    GLint src_uv_loc = -1, src_bounds_loc = -1, flip_y = -1, gamma_loc = -1;
};

inline bool F3dBrightnessBlit::Prepare()
{
    if (program)
        return true;
#ifdef USE_OPENGLES
    const char* version = "#version 300 es\nprecision highp float;\nprecision highp int;\n";
#else
    const char* version = "#version 330 core\n";
#endif
    const char* vertex = R"(
        uniform vec4 src_rect_uv;
        uniform bool flip_y;
        out vec2 v_uv;
        void main() {
            vec2 norm = vec2(gl_VertexID == 1 ? 2.0 : 0.0, gl_VertexID == 2 ? 2.0 : 0.0);
            gl_Position = vec4(norm * 2.0 - 1.0, 0.0, 1.0);
            if (flip_y) norm.y = 1.0 - norm.y;
            v_uv = src_rect_uv.xy + norm * src_rect_uv.zw;
        }
    )";
    const char* fragment = R"(
        uniform sampler2D source_pixels;
        uniform vec4 src_uv_bounds;
        uniform float brightness_gamma;
        in vec2 v_uv;
        out vec4 color_out;
        void main() {
            vec4 pixel = texture(source_pixels, clamp(v_uv, src_uv_bounds.xy, src_uv_bounds.zw));
            vec3 rgb = clamp(pixel.rgb, 0.0, 1.0);
            if (brightness_gamma != 1.0) {
                rgb = mix(vec3(0.0), pow(max(rgb, vec3(1e-6)), vec3(brightness_gamma)), greaterThan(rgb, vec3(0.0)));
            }
            color_out = vec4(rgb, pixel.a);
        }
    )";
    program = BuildGlProgram("brightness blit", version, vertex, fragment);
    if (!program)
        return false;
    src_uv_loc = glGetUniformLocation(program, "src_rect_uv");
    src_bounds_loc = glGetUniformLocation(program, "src_uv_bounds");
    flip_y = glGetUniformLocation(program, "flip_y");
    gamma_loc = glGetUniformLocation(program, "brightness_gamma");
    glGenVertexArrays(1, std::addressof(vao));
    glGenSamplers(1, std::addressof(linear_sampler));
    glSamplerParameteri(linear_sampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glSamplerParameteri(linear_sampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glSamplerParameteri(linear_sampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(linear_sampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenSamplers(1, std::addressof(nearest_sampler));
    glSamplerParameteri(nearest_sampler, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glSamplerParameteri(nearest_sampler, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glSamplerParameteri(nearest_sampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glSamplerParameteri(nearest_sampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return true;
}

inline bool F3dBrightnessBlit::Draw(GLuint texture, uint32_t tex_width, uint32_t tex_height, F3dBlitRect source,
                                    F3dBlitRect target, bool reverse_y, bool filtered, float brightness_gamma,
                                    const F3dBlitGlState* tracked)
{
    if (!texture || !tex_width || !tex_height || source.width <= 0 || source.height <= 0 || target.width <= 0 ||
        target.height <= 0 || !Prepare())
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
    glBindSampler(0, filtered ? linear_sampler : nearest_sampler);
    glBindTexture(GL_TEXTURE_2D, texture);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glViewport(target.x, target.y, target.width, target.height);
    glBindVertexArray(vao);
    glUseProgram(program);
    const float inv_w = 1.0f / (float)tex_width;
    const float inv_h = 1.0f / (float)tex_height;
    glUniform4f(src_uv_loc, source.x * inv_w, source.y * inv_h, source.width * inv_w, source.height * inv_h);
    glUniform4f(src_bounds_loc, (source.x + 0.5f) * inv_w, (source.y + 0.5f) * inv_h,
                (source.x + source.width - 0.5f) * inv_w, (source.y + source.height - 0.5f) * inv_h);
    glUniform1i(flip_y, reverse_y);
    glUniform1f(gamma_loc, brightness_gamma);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glUseProgram(prior_program);
    glBindVertexArray(prior_vao);
    glViewport(prior_viewport[0], prior_viewport[1], prior_viewport[2], prior_viewport[3]);
    if (blend)
        glEnable(GL_BLEND);
    if (depth)
        glEnable(GL_DEPTH_TEST);
    if (cull)
        glEnable(GL_CULL_FACE);
    glBindTexture(GL_TEXTURE_2D, prior_texture);
    glBindSampler(0, prior_sampler);
    glActiveTexture(prior_unit);
    return true;
}

inline void F3dBrightnessBlit::Destroy()
{
    if (linear_sampler)
        glDeleteSamplers(1, std::addressof(linear_sampler));
    if (nearest_sampler)
        glDeleteSamplers(1, std::addressof(nearest_sampler));
    if (vao)
        glDeleteVertexArrays(1, std::addressof(vao));
    if (program)
        glDeleteProgram(program);
    linear_sampler = nearest_sampler = vao = program = 0;
}
} // namespace N64c
