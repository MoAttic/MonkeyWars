/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The fragment body that a draw runs, chosen the same way for every GPU device that holds triangle.frag in more than
 * one size (RW_VARIANT). It names no device. The smallest body that holds what a draw asks for draws it, so no pixel steps a
 * branch that its draw cannot take.
 */
#ifndef SYS_GPU_BODY_H
#define SYS_GPU_BODY_H

#include <stdbool.h>
#include <stddef.h>

#include "renderer/r_lights.h"
#include "sys_gpu_material.h"

/**
 * The sizes of triangle.frag: the lit program body (lights, their shadows and a combiner program), the plain body, the
 * combiner program body, the glyph body, the edge smoothing body of the composite, the lit bodies (lights and their shadows),
 * one for each count of texels a shadow edge reads, and the flat body. None holds the parts of all the others.
 */
typedef enum Sys_GpuBody {
    SYS_BODY_LIT_PROGRAM = 0,
    SYS_BODY_PLAIN,
    SYS_BODY_PROGRAM,
    SYS_BODY_GLYPH,
    SYS_BODY_FXAA,
    SYS_BODY_LIT_LOW,
    SYS_BODY_LIT_MEDIUM,
    SYS_BODY_LIT_HIGH,
    SYS_BODY_FLAT,
    SYS_BODY_COUNT
} Sys_GpuBody;

/**
 * Tells whether a draw keeps every pixel that it covers, whatever its alpha.
 * @param plan Plan of the batch.
 * @return True for a draw without an alpha compare.
 */
static inline bool Sys_GpuKeepsAll(const Sys_GpuBatchPlan *plan) { return plan->state.alpha_compare == R_ALPHA_COMPARE_NONE; }

/**
 * Tells whether the flat body draws a batch as the plain body would: it modulates, keeps every pixel, and reads one texel by
 * the hardware filter with no fade and no soft edge.
 * @param plan Plan of the batch.
 * @return True when it does.
 */
static inline bool Sys_GpuDrawsFlat(const Sys_GpuBatchPlan *plan) {
    const bool modulates = plan->state.combiner_mode == R_COMBINER_MODULATE;
    const bool hardware_filtered = plan->three_point <= 0.0f;
    const bool still = plan->images.share <= 0.0f;
    const bool hard_edged = plan->state.soft <= 0.0f;
    const bool plain_surface = modulates && Sys_GpuKeepsAll(plan);
    const bool plain_texel = hardware_filtered && still;
    return plain_surface && plain_texel && hard_edged;
}

/**
 * Picks the lit body of a shadow tier.
 * @param lights The lights of the pass.
 * @return The body.
 */
static inline Sys_GpuBody Sys_GpuLitBody(const R_LightSet *lights) {
    if (lights->shadow_quality == R_SHADOW_HIGH)
        return SYS_BODY_LIT_HIGH;
    const bool soft_low = lights->shadow_quality == R_SHADOW_LOW && lights->soft;
    return lights->shadow_quality == R_SHADOW_MEDIUM || soft_low ? SYS_BODY_LIT_MEDIUM : SYS_BODY_LIT_LOW;
}

/**
 * Picks the smallest fragment body that holds what a draw asks for: the glyph body for a glyph, the edge smoothing body for
 * its composite, the flat body for a draw that Sys_GpuDrawsFlat names, the plain body for any other draw with no combiner
 * program and no lights, the program body for a combiner program with no lights, the lit body of the shadow tier for a draw
 * with lights and no program, and the lit program body for a draw with both.
 * @param plan Plan of the batch.
 * @param lights The lights of the pass, or NULL when it is not lit.
 * @return The body.
 */
static inline Sys_GpuBody Sys_GpuBodyOf(const Sys_GpuBatchPlan *plan, const R_LightSet *lights) {
    const R_DrawState *state = &plan->state;
    if (state->combiner_mode == R_COMBINER_GLYPH)
        return SYS_BODY_GLYPH;
    if (state->combiner_mode == R_COMBINER_FXAA)
        return SYS_BODY_FXAA;
    const bool program = state->combiner_mode > R_COMBINER_DECAL;
    if (program)
        return lights ? SYS_BODY_LIT_PROGRAM : SYS_BODY_PROGRAM;
    if (lights)
        return Sys_GpuLitBody(lights);
    return Sys_GpuDrawsFlat(plan) ? SYS_BODY_FLAT : SYS_BODY_PLAIN;
}

#endif
