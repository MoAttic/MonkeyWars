// SPDX-License-Identifier: GPL-3.0-or-later
// The OpenGL ES 2.0 prologue, put in front of the shared stage bodies by cmake/shaders.cmake and embedded as text. The device
// (sys_gpu_gles2.c) puts the version line and the lines of the draw state before it, so each state gets a program of its own
// and no pixel runs a branch that its draw cannot take.
// GLSL ES 1.00 has no uniform blocks, so a block is a uniform structure whose members the device sets one by one. It reads no
// single texels, so the light bodies are left out.
precision highp float;
precision highp int;
precision highp sampler2D;
#define RW_SHADER_SPIRV 0
#define RW_SHADER_ES3 0
#define RW_SHADER_ES2 1
#define RW_SHADER_LIT 0
#define RW_STATE_FIXED 1
#define RW_VERTEX_IN(slot) attribute
#define RW_VARYING_OUT(slot) varying
#define RW_VARYING_IN(slot) varying
#define RW_IMAGE_SIZE material.room.zw /* no shader function gives it */
#define RW_NEXT_SIZE material.fade.zw
#define RW_UNIFORM_BLOCK(set_index, bind_index) uniform struct
#define RW_SAMPLER(set_index, bind_index) uniform
#define RW_CLIP(clip) vec4((clip).xy, 2.0 * (clip).z - (clip).w, (clip).w)
#define RW_CLIP_TILE(clip) vec4((clip).x, -(clip).y, 2.0 * (clip).z - (clip).w, (clip).w)
#define RW_FRAG_OUT
#define RW_WRITE(color) gl_FragColor = (color)
#define RW_SAMPLE(image, at) texture2D(image, at)
#define RW_SAMPLE_BASE(image, at) texture2D(image, at) /* the device binds such an image without its smaller levels */
