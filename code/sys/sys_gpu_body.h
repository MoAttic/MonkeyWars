/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module What a batch asks of its fragment body. MoTech picks the smallest body that holds it (motech/fragment_body.h), the same
 * way for every GPU device that builds triangle.frag in more than one size (RW_VARIANT).
 */
#ifndef SYS_GPU_BODY_H
#define SYS_GPU_BODY_H

#include <stdbool.h>
#include <stddef.h>

#include "motech/fragment_body.h"
#include "renderer/r_lights.h"
#include "sys_gpu_material.h"

/**
 * Tells whether a draw keeps every pixel that it covers, whatever its alpha.
 * @param plan Plan of the batch.
 * @return True for a draw without an alpha compare.
 */
static inline bool Sys_GpuKeepsAll(const Sys_GpuBatchPlan *plan) { return plan->state.alpha_compare == R_ALPHA_COMPARE_NONE; }

/**
 * Names how a combiner mode makes its color.
 * @param combiner_mode The mode of a draw state, which R_ValidateDrawState took.
 * @return The color.
 */
static inline MoTechFragmentColor Sys_GpuColorOf(uint32_t combiner_mode) {
    switch (combiner_mode) {
    case R_COMBINER_MODULATE: return MOTECH_FRAGMENT_MODULATES;
    case R_COMBINER_GLYPH: return MOTECH_FRAGMENT_WRITES;
    case R_COMBINER_FXAA: return MOTECH_FRAGMENT_SMOOTHS;
    case R_COMBINER_GUEST: return MOTECH_FRAGMENT_COMBINES;
    default: return MOTECH_FRAGMENT_BLENDS;
    }
}

/**
 * Counts the texels that a shadow edge reads in a shadow tier.
 * @param lights The lights of the pass.
 * @return 9 on High, 4 on Medium and on Low with soft edges, and 1 otherwise.
 */
static inline uint32_t Sys_GpuShadowTexels(const R_LightSet *lights) {
    if (lights->shadow_quality == R_SHADOW_HIGH)
        return 9;
    const bool soft_low = lights->shadow_quality == R_SHADOW_LOW && lights->soft;
    return lights->shadow_quality == R_SHADOW_MEDIUM || soft_low ? 4 : 1;
}

/**
 * Picks the smallest fragment body that holds what a draw asks for.
 * @param plan Plan of the batch.
 * @param lights The lights of the pass, or NULL when it is not lit.
 * @return The body.
 */
static inline MoTechFragmentBody Sys_GpuBodyOf(const Sys_GpuBatchPlan *plan, const R_LightSet *lights) {
    const MoTechFragmentNeeds needs = {.color = Sys_GpuColorOf(plan->state.combiner_mode),
                                       .shadow_texels = lights ? Sys_GpuShadowTexels(lights) : 0,
                                       .lit = lights != NULL,
                                       .drops_pixels = !Sys_GpuKeepsAll(plan),
                                       .filters = plan->three_point > 0.0f,
                                       .fades = plan->images.share > 0.0f,
                                       .soft = plan->state.soft > 0.0f};
    return motech_fragment_body(&needs);
}

#endif
