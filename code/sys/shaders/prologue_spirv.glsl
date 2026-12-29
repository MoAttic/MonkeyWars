#version 450
// SPDX-License-Identifier: GPL-3.0-or-later
// The desktop prologue, put in front of every shared stage body by cmake/shaders.cmake and compiled to SPIR-V for SDL_GPU.
// SDL_GPU fixes the descriptor sets: vertex storage buffers and uniforms sit in sets 0 and 1, fragment samplers, storage
// buffers and uniforms in sets 2 and 3. The macros below carry the placement, so a body never names a set.
#define RW_SHADER_SPIRV 1
#define RW_SHADER_ES3 0
#define RW_SHADER_ES2 0
#define RW_SHADER_LIT 1
#define RW_STATE_FIXED 0
#define RW_VERTEX_INDEX int(gl_VertexIndex)
#define RW_VERTEX_IN(slot) layout(location = slot) in
#define RW_VARYING_OUT(slot) layout(location = slot) out
#define RW_VARYING_IN(slot) layout(location = slot) in
#define RW_FRAG_OUT layout(location = 0) out vec4 output_color;
#define RW_WRITE(color) output_color = (color)
#define RW_SAMPLE(image, at) texture(image, at)
#define RW_SAMPLE_BASE(image, at) textureLod(image, at, 0.0) /* the first level alone */
#define RW_IMAGE_SIZE vec2(textureSize(color_texture, 0))
#define RW_NEXT_SIZE vec2(textureSize(next_texture, 0))
#define RW_UNIFORM_BLOCK(set_index, bind_index) layout(set = set_index, binding = bind_index, std140) uniform
#define RW_SAMPLER(set_index, bind_index) layout(set = set_index, binding = bind_index) uniform
#define RW_CLIP(clip) (clip)
#define RW_CLIP_TILE(clip) (clip)
