// SPDX-License-Identifier: GPL-3.0-or-later
// The Android prologue, put in front of every shared stage body by cmake/shaders.cmake and embedded as text for GLES 3.0.
// The device writes the version line and the choice of the body before it (code/sys/sys_gles3_program.h).
// GLES 3.0 has no descriptor sets, no storage buffers and no explicit locations between stages, so the macros drop the
// placement (the backend binds uniform blocks and sampler units by name). Its clip depth is -1 to 1 and its framebuffer
// origin is the bottom left, so RW_CLIP turns the 0 to 1 depth into GL's, and
// RW_CLIP_TILE turns a shadow tile over as well, so the first row of the atlas is its top.
precision highp float;
precision highp int;
precision highp sampler2D;
#define RW_SHADER_SPIRV 0
#define RW_SHADER_ES3 1
#define RW_SHADER_ES2 0
#define RW_SHADER_LIT 1
#define RW_STATE_FIXED 0
#define RW_VERTEX_INDEX gl_VertexID
#define RW_VERTEX_IN(slot) layout(location = slot) in
#define RW_VARYING_OUT(slot) out
#define RW_VARYING_IN(slot) in
#define RW_FRAG_OUT layout(location = 0) out vec4 output_color;
#define RW_WRITE(color) output_color = (color)
#define RW_SAMPLE(image, at) texture(image, at)
#define RW_SAMPLE_BASE(image, at) textureLod(image, at, 0.0) /* the first level alone */
#define RW_IMAGE_SIZE vec2(textureSize(color_texture, 0))
#define RW_NEXT_SIZE vec2(textureSize(next_texture, 0))
#define RW_UNIFORM_BLOCK(set_index, bind_index) layout(std140) uniform
#define RW_SAMPLER(set_index, bind_index) uniform
#define RW_CLIP(clip) vec4((clip).xy, 2.0 * (clip).z - (clip).w, (clip).w)
#define RW_CLIP_TILE(clip) vec4((clip).x, -(clip).y, 2.0 * (clip).z - (clip).w, (clip).w)
