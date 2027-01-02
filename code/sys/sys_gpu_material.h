/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The uniform blocks of the mesh stages, which every GPU device fills from a pass and one of its batches in the same
 * way: Camera of triangle.vert and Material of triangle.frag. It draws nothing and names no device.
 */
#ifndef SYS_GPU_MATERIAL_H
#define SYS_GPU_MATERIAL_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "sys_gpu_depth.h"
#include "sys_gpu_light.h"
#include "sys_gpu_reach.h"
#include "sys_video_policy.h"

/* The floats of the camera block of triangle.vert. */
enum { SYS_CAMERA_FLOATS = 40 };

/** What a whole picture gives each of its material blocks. */
typedef struct Sys_GpuPicture {
    float noise_seed; /* one seed for every pass, so all of them show the same static */
    float brightness;
    Sys_TextureFilter texture_filter; /* the filter the player chose */
    bool world_smooth;
    uint32_t world_width, world_height; /* the picture that the composite draws, 0 without one */
    float clock_passed; /* of the list (R_CommandList), by which animated images fade */
} Sys_GpuPicture;

/** How a batch draws: its state, its images, their sampler and whether the shader blends three texels over it. */
typedef struct Sys_GpuBatchPlan {
    R_DrawState state;
    R_MaterialImages images; /* what this picture shows of its material */
    uint32_t sampler_filter; /* of the plan's pipeline: R_FILTER_NEAREST or R_FILTER_LINEAR */
    uint32_t shown_filter;   /* of the image that is bound, which the composite may turn */
    float three_point;
    /* Of a lit batch, as Sys_GpuPlansMake adds them. Both rows are of the light stream, four floats each. */
    Sys_GpuRole role;        /* what it is, for a device with a program for each */
    uint32_t reaching_count; /* the lights that can change it */
    uint32_t reaching_row;   /* the first row of their numbers, four a row. A Sys_GpuListedLight for each follows */
    uint32_t shares_row;     /* the first row of what of each light of the level reaches it */
} Sys_GpuBatchPlan;

/**
 * Plans a batch. A material that asks for the linear filter is sampled as the pass says: by the hardware filter, by the three
 * point filter in the shader over a point sample, or by point. The lights are not in it (Sys_GpuPlansMake).
 * @param pass The pass, which has a mesh.
 * @param batch A batch of its mesh.
 * @param picture The picture.
 * @return The plan.
 */
static inline Sys_GpuBatchPlan Sys_GpuPlanBatch(const R_Pass *pass, const R_Batch *batch, const Sys_GpuPicture *picture) {
    const R_Material *material = &pass->mesh.materials[batch->material_index];
    Sys_GpuBatchPlan plan = {.state = Sys_GpuBatchState(pass, batch),
                             .images = R_MaterialShown(material, picture->clock_passed)};
    /* The edge smoothing reads between the pixels of the world picture whatever filter the player chose. */
    const bool edge_smoothing = plan.state.combiner_mode == R_COMBINER_FXAA;
    const uint32_t pass_filter = edge_smoothing ? (uint32_t)R_TEXFILTER_HARDWARE
                                                : Sys_EffectiveTextureFilter(picture->texture_filter, pass->texture_filter);
    plan.sampler_filter = Sys_SampleFilter(plan.state.sampler.filter, pass_filter, &plan.three_point);
    plan.shown_filter = Sys_DrawFilter(pass->composite && !edge_smoothing, plan.sampler_filter, picture->world_smooth);
    return plan;
}

/**
 * Fills the camera block: projection, fog mode, model and whether the pass is lit. The two floats of the first normal stay zero.
 * @param out The block, SYS_CAMERA_FLOATS floats.
 * @param pass The pass.
 * @param set Light set of the pass, or NULL when it is not lit.
 */
static inline void Sys_GpuCameraUniforms(float *out, const R_Pass *pass, const R_LightSet *set) {
    memset(out, 0, SYS_CAMERA_FLOATS * sizeof *out);
    memcpy(out, pass->projection.matrix, sizeof pass->projection.matrix);
    out[18] = Sys_GpuCameraFog(pass);
    out[19] = pass->fog.enabled ? 1.0f : 0.0f;
    memcpy(out + 20, pass->model, sizeof pass->model);
    out[36] = set ? 1.0f : 0.0f;
}

static_assert((uint32_t)R_CI_COMBINED == MOTECH_COMBINE_LAST && (uint32_t)R_CI_TEXEL == MOTECH_COMBINE_TEXEL);
static_assert((uint32_t)R_CI_PRIM == MOTECH_COMBINE_PRIMARY && (uint32_t)R_CI_SHADE == MOTECH_COMBINE_SHADE);
static_assert((uint32_t)R_CI_ENV == MOTECH_COMBINE_ENVIRONMENT && (uint32_t)R_CI_ONE == MOTECH_COMBINE_ONE);
static_assert((uint32_t)R_CI_ZERO == MOTECH_COMBINE_ZERO && (uint32_t)R_CI_TEXEL_ALPHA == MOTECH_COMBINE_TEXEL_ALPHA);
static_assert((uint32_t)R_CI_SHADE_ALPHA == MOTECH_COMBINE_SHADE_ALPHA);
static_assert((uint32_t)R_CI_PRIM_ALPHA == MOTECH_COMBINE_PRIMARY_ALPHA);
static_assert((uint32_t)R_CI_ENV_ALPHA == MOTECH_COMBINE_ENVIRONMENT_ALPHA);
static_assert((uint32_t)R_CI_COMBINED_ALPHA == MOTECH_COMBINE_LAST_ALPHA && (uint32_t)R_CI_COUNT == MOTECH_COMBINE_SOURCES);

/**
 * Resolves the selectors of both combiner cycles of a draw for the shader. Any other combiner than a program reads none.
 * @param out Receives the forms, 80 floats.
 * @param state Draw state of the batch, which R_ValidateDrawState took, so every selector has a name.
 */
static inline void Sys_GpuCombineForms(float *out, const R_DrawState *state) {
    if (state->combiner_mode != R_COMBINER_GUEST)
        return;
    for (uint32_t cycle = 0; cycle < 2; ++cycle) {
        MoTechCombineCycle named;
        for (uint32_t slot = 0; slot < MOTECH_COMBINE_INPUTS; ++slot) {
            named.color[slot] = (MoTechCombineSource)state->combine[R_COMBINE_SLOT(cycle, 0u, slot)];
            named.alpha[slot] = (MoTechCombineSource)state->combine[R_COMBINE_SLOT(cycle, 1u, slot)];
        }
        MoTechCombineForms forms;
        if (motech_combine_pack(&named, state->prim_color, state->env_color, &forms) == MOTECH_OK)
            memcpy(out + cycle * (sizeof forms / sizeof *out), &forms, sizeof forms);
    }
}

/**
 * Fills the material block of a batch.
 * @param out The block, SYS_MATERIAL_FLOATS floats.
 * @param pass The pass.
 * @param batch The batch.
 * @param plan Plan of the batch.
 * @param set Light set of the pass, or NULL when it is not lit.
 * @param picture The picture.
 */
static inline void Sys_GpuMaterialUniforms(float *out, const R_Pass *pass, const R_Batch *batch,
                                           const Sys_GpuBatchPlan *plan, const R_LightSet *set, const Sys_GpuPicture *picture) {
    const R_DrawState *state = &plan->state;
    const uint32_t lights_used = Sys_GpuLightsUsed(set, pass);
    memset(out, 0, SYS_MATERIAL_FLOATS * sizeof *out);
    out[0] = state->alpha_cutoff;
    out[1] = (float)state->alpha_compare;
    Sys_GpuFogUniforms(out, pass); /* 2 to 7 */
    out[8] = (float)state->combiner_mode;
    out[9] = Sys_DrawHard(state->combiner_mode == R_COMBINER_FXAA, plan->three_point, picture->world_smooth);
    out[10] = state->glyph_shadow_strength;
    out[11] = pass->composite ? 1.0f : picture->brightness;
    out[12] = set ? 1.0f : 0.0f;
    out[13] = picture->noise_seed;
    out[14] = set ? Sys_GpuBodyMark(pass) : 0.0f;
    out[15] = set && pass->weapon_pass ? 1.0f : 0.0f;
    if (set)
        memcpy(out + 16, set->camera, sizeof set->camera);
    out[19] = state->blend_mode == R_BLEND_ADDITIVE || state->blend_mode == R_BLEND_SCREEN ||
                      state->blend_mode == R_BLEND_PREMULTIPLIED
                  ? 1.0f
                  : 0.0f;
    out[20] = (float)(lights_used & 0xFFFFu);
    out[21] = (float)(lights_used >> 16u);
    out[24] = (float)pass->fog.mix;
    out[25] = state->two_cycle ? 1.0f : 0.0f;
    out[26] = Sys_GpuTileScale(state->tile_shift_s);
    out[27] = Sys_GpuTileScale(state->tile_shift_t);
    memcpy(out + 28, state->prim_color, sizeof state->prim_color);
    memcpy(out + 32, state->env_color, sizeof state->env_color);
    for (size_t k = 0; k < R_COMBINE_SLOTS; ++k)
        out[36 + k] = (float)state->combine[k];
    Sys_GpuCombineForms(out + SYS_MATERIAL_FORMS, state);
    memcpy(out + 52, state->tint_color, sizeof state->tint_color);
    out[55] = state->tint_amount;
    out[SYS_MATERIAL_FADE] = plan->images.share;
    Sys_GpuSoftUniforms(out + SYS_MATERIAL_SOFT, pass, state->soft);
    if (!set)
        return;
    Sys_GpuRigUniforms(out, set, pass);
    out[SYS_MATERIAL_RIG + 4] = (float)plan->reaching_row;
    out[SYS_MATERIAL_RIG + 5] = (float)plan->shares_row;
    out[SYS_MATERIAL_RIG + 11] = (float)plan->reaching_count;
    Sys_GpuOwnLightUniforms(out, pass, &pass->mesh.materials[batch->material_index]);
    Sys_GpuBehindUniforms(out, pass->lights, pass);
}

#endif
