/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The draw state that an OpenGL ES 2.0 program is made for. VideoCore IV has few shader cycles for a pixel of a 1080p
 * picture, so a program holds its state as constants and runs no branch. A state is what triangle.frag branches on, read
 * from the material block, and its text is the lines that stand before the shader body (RW_STATE_FIXED).
 */
#ifndef SYS_GLES2_STATE_H
#define SYS_GLES2_STATE_H

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "renderer/r_public.h"
#include "sys_gpu_material.h"

/* The bodies of triangle.frag (RW_VARIANT). */
enum { SYS_GLES2_PLAIN = 1, SYS_GLES2_GLYPH = 2, SYS_GLES2_PROGRAM = 4, SYS_GLES2_FXAA = 5 };
enum { SYS_GLES2_TEXT_BYTES = 1024 };

/** One state. All bytes, so two states are equal when their memory is. */
typedef struct SysGles2State {
    uint8_t body, combiner, compare, hard;
    uint8_t fog, fog_mix, two_cycle;
    uint8_t tint;  /* the draw mixes its tint in */
    uint8_t shift; /* the draw scales its texture coordinates */
    uint8_t fade;  /* the image fades into the next one */
    uint8_t soft;  /* the draw fades near the scene */
    uint8_t combine[R_COMBINE_SLOTS];
} SysGles2State;

/**
 * Reads the state of a draw. What the draw cannot show stays zero, so draws that look for the same program find it.
 * @param block Its material block (Sys_GpuMaterialUniforms).
 * @return The state.
 */
static inline SysGles2State Sys_Gles2StateOf(const float *block) {
    SysGles2State state = {.combiner = (uint8_t)block[8]};
    if (state.combiner == R_COMBINER_GLYPH) {
        state.body = SYS_GLES2_GLYPH;
        return state;
    }
    state.hard = block[9] > 0.5f;
    if (state.combiner == R_COMBINER_FXAA) {
        state.body = SYS_GLES2_FXAA;
        return state;
    }
    state.body = state.combiner == R_COMBINER_GUEST ? SYS_GLES2_PROGRAM : SYS_GLES2_PLAIN;
    state.compare = (uint8_t)block[1];
    state.fog = (uint8_t)block[7];
    state.fog_mix = state.fog ? (uint8_t)block[24] : 0u;
    state.tint = block[55] > 0.0f;
    state.shift = fabsf(block[26] - 1.0f) + fabsf(block[27] - 1.0f) > 0.0f;
    state.fade = block[SYS_MATERIAL_FADE] > 0.0f;
    state.soft = block[SYS_MATERIAL_SOFT] > 0.0f;
    if (state.combiner == R_COMBINER_UNTEXTURED)
        state.hard = state.shift = state.fade = 0;
    if (state.body != SYS_GLES2_PROGRAM)
        return state;
    state.two_cycle = block[25] > 0.5f;
    const size_t slots = state.two_cycle ? (size_t)R_COMBINE_SLOTS : (size_t)R_COMBINE_SLOTS / 2;
    for (size_t slot = 0; slot < slots; ++slot)
        state.combine[slot] = (uint8_t)block[36 + slot];
    return state;
}

/**
 * Writes the size of the image of a batch, which a shader of OpenGL ES 2.0 cannot ask for. Only a draw whose shader places its
 * own taps between the texels gets it: the three point filter, a glyph and the edge smoothing.
 * @param out The two floats of the size.
 * @param pass The pass.
 * @param texture The image of the batch, R_TEXTURE_NONE for none.
 * @param plan Plan of the batch.
 * @param picture The picture.
 */
static inline void Sys_Gles2ImageSize(float *out, const R_Pass *pass, uint32_t texture,
                                      const Sys_GpuBatchPlan *plan, const Sys_GpuPicture *picture) {
    const uint32_t combiner = plan->state.combiner_mode;
    if (plan->three_point < 0.5f && combiner != R_COMBINER_GLYPH && combiner != R_COMBINER_FXAA)
        return;
    out[0] = out[1] = 1.0f; /* the white image of a draw without one */
    if (pass->composite) {
        out[0] = (float)picture->world_width;
        out[1] = (float)picture->world_height;
    } else if (texture != R_TEXTURE_NONE) {
        out[0] = (float)pass->mesh.textures[texture].width;
        out[1] = (float)pass->mesh.textures[texture].height;
    }
}

/**
 * Works out how many texels of its image a pixel of a glyph spans, across and down, from the first triangle of its batch. A
 * glyph is a rectangle that lies along the screen, so the span is the same all over it.
 * @param out Receives the two spans, 0 for a triangle without an extent.
 * @param corners The three corners of the triangle.
 * @param to_clip The matrix that takes them to clip space, whose w is 1 for the 2D draws.
 * @param pixels The size of the viewport in pixels.
 * @param image The size of the image in texels.
 */
static inline void Sys_Gles2GlyphSpan(float out[2], const R_Vertex *const corners[3], const float to_clip[16],
                                      const float pixels[2], const float image[2]) {
    for (size_t axis = 0; axis < 2; ++axis) {
        float low = 0.0f, high = 0.0f, from = 0.0f, to = 0.0f;
        for (size_t k = 0; k < 3; ++k) {
            const float *p = corners[k]->position;
            const float at = to_clip[axis] * p[0] + to_clip[4 + axis] * p[1] + to_clip[8 + axis] * p[2] + to_clip[12 + axis];
            const float uv = corners[k]->uv[axis];
            low = k && low < at ? low : at;
            high = k && high > at ? high : at;
            from = k && from < uv ? from : uv;
            to = k && to > uv ? to : uv;
        }
        const float across = (high - low) * 0.5f * pixels[axis];
        out[axis] = across > 0.0f ? (to - from) * image[axis] / across : 0.0f;
    }
}

/**
 * Writes the lines of a state, the version line first.
 * @param text Receives the text.
 * @param size Size of the buffer, SYS_GLES2_TEXT_BYTES is enough for every state.
 * @param state The state.
 * @return True when the text fits.
 */
static inline bool Sys_Gles2StateText(char *text, size_t size, const SysGles2State *state) {
    const uint8_t *c = state->combine;
    const char *tint = state->tint ? "material.tint.a" : "0.0";
    const char *shift = state->shift ? "material.extra.zw" : "vec2(1.0)";
    const char *fade = state->fade ? "material.fade.x" : "0.0";
    const char *soft = state->soft ? "material.soft.x" : "0.0";
    const int written = snprintf(
        text, size,
        "#version 100\n#define RW_VARIANT %d\n#define RW_STATE_COMBINER %d.0\n#define RW_STATE_COMPARE %d.0\n"
        "#define RW_STATE_HARD %d.0\n#define RW_STATE_FOG %d.0\n#define RW_STATE_FOG_MIX %d.0\n"
        "#define RW_STATE_TWO_CYCLE %d.0\n#define RW_STATE_TINT %s\n#define RW_STATE_SHIFT %s\n"
        "#define RW_STATE_FADE %s\n#define RW_STATE_SOFT %s\n"
        "#define RW_STATE_COLOR_1 vec4(%d.0, %d.0, %d.0, %d.0)\n#define RW_STATE_ALPHA_1 vec4(%d.0, %d.0, %d.0, %d.0)\n"
        "#define RW_STATE_COLOR_2 vec4(%d.0, %d.0, %d.0, %d.0)\n#define RW_STATE_ALPHA_2 vec4(%d.0, %d.0, %d.0, %d.0)\n",
        state->body, state->combiner, state->compare, state->hard, state->fog, state->fog_mix, state->two_cycle,
        tint, shift, fade, soft, c[0], c[1], c[2], c[3], c[4], c[5], c[6], c[7], c[8], c[9], c[10], c[11], c[12], c[13], c[14], c[15]);
    return written > 0 && (size_t)written < size;
}

#endif
