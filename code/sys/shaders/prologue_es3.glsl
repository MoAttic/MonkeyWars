#version 300 es
// SPDX-License-Identifier: GPL-3.0-or-later
// The Android prologue, put in front of every shared stage body by cmake/shaders.cmake and embedded as text for GLES 3.0.
// GLES 3.0 has no descriptor sets, no storage buffers and no explicit locations between stages, so the macros drop the
// placement (the backend binds uniform blocks and sampler units by name). Its clip depth is -1 to 1 and its framebuffer
// origin is the bottom left, so RW_CLIP turns the 0 to 1 depth and the top left origin the bodies write into GL's.
precision highp float;
precision highp int;
precision highp sampler2D;
#define RW_SHADER_SPIRV 0
#define RW_SHADER_ES3 1
#define RW_VERTEX_INDEX gl_VertexID
#define RW_VERTEX_IN(slot) layout(location = slot) in
#define RW_VARYING_OUT(slot) out
#define RW_VARYING_IN(slot) in
#define RW_FRAG_OUT(slot) layout(location = slot) out
#define RW_UNIFORM_BLOCK(set_index, bind_index) layout(std140) uniform
#define RW_SAMPLER(set_index, bind_index) uniform
#define RW_CLIP(clip) vec4((clip).x, -(clip).y, 2.0 * (clip).z - (clip).w, (clip).w)
