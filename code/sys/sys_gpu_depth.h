/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The scene depth that a soft draw reads (R_DrawState.soft), planned the same way for every GPU device. It draws nothing
 * and names no device.
 *
 * No device can read the depth it tests against: a multisampled depth has no single value, and OpenGL ES 2.0 cannot read a
 * depth buffer in use. So a device draws the solid surfaces of the scene once more, depth alone and with one sample, into a
 * texture of the size of the target. It does so before the passes that share one depth clear, and only when one of them draws
 * soft, so a picture without a soft draw costs nothing.
 */
#ifndef SYS_GPU_DEPTH_H
#define SYS_GPU_DEPTH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sys_gpu_light.h"

/**
 * Tells whether a pass has a draw that fades near the scene.
 * @param pass The pass.
 * @return True for one or more.
 */
static inline bool Sys_GpuPassSoft(const R_Pass *pass) {
    if (!pass->has_mesh)
        return false;
    for (size_t i = 0; i < pass->mesh.batch_count; ++i)
        if (Sys_GpuBatchState(pass, &pass->mesh.batches[i]).soft > 0.0f)
            return true;
    return false;
}

/**
 * Finds the passes whose surfaces make the scene depth: those from a depth clear to the last soft one before the next clear.
 * @param passes The passes.
 * @param from The pass that clears the depth.
 * @param end The end of the passes of its target.
 * @return The end of the passes to draw, or from when none of them draws soft.
 */
static inline size_t Sys_GpuSceneEnd(const R_Pass *passes, size_t from, size_t end) {
    size_t last = from;
    for (size_t p = from; p < end; ++p) {
        if (p > from && ((uint32_t)passes[p].clear_flags & (uint32_t)R_CLEAR_DEPTH) != 0)
            break;
        if (Sys_GpuPassSoft(&passes[p]))
            last = p + 1;
    }
    return last;
}

/**
 * Finds the passes of a list whose surfaces make the scene depth that a pass starts.
 * @param commands The list.
 * @param at The pass.
 * @param composite_at The pass that starts the second target, the pass count of a list with one.
 * @param clears Whether the pass clears the depth.
 * @return The end of the passes to draw, or at when the pass starts no scene that a soft draw reads.
 */
static inline size_t Sys_GpuSceneFrom(const R_CommandList *commands, size_t at, size_t composite_at, bool clears) {
    const size_t end = at < composite_at ? composite_at : commands->pass_count;
    return clears ? Sys_GpuSceneEnd(commands->passes, at, end) : at;
}

/**
 * Tells whether the surfaces of a pass belong to the scene. What the hand holds goes with the eye and is no wall to fade at.
 * @param pass The pass.
 * @return True when they do.
 */
static inline bool Sys_GpuPassInScene(const R_Pass *pass) { return pass->has_mesh && !pass->held; }

/**
 * Tells whether a batch is a solid surface, which the depth buffer holds.
 * @param state Draw state of the batch.
 * @return True when it is.
 */
static inline bool Sys_GpuBatchSolid(const R_DrawState *state) { return state->depth_test && state->depth_write; }

/**
 * Writes the fade of a soft draw into the material block: one over its range, then what turns a stored depth into a view
 * distance. The clip depth of a perspective is bend * w + shift for every point, however the eye turns or moves, so the stored
 * depth is bend + shift / w. A projection without a perspective, or a viewport of one depth, holds no view distance, and nothing
 * fades under it.
 * @param out The four floats, zero before.
 * @param pass The pass.
 * @param range The range of the fade in world units, 0 for none.
 */
static inline void Sys_GpuSoftUniforms(float *out, const R_Pass *pass, float range) {
    const float *m = pass->projection.matrix;
    double turned = 0.0, length = 0.0;
    for (size_t k = 0; k < 12; k += 4) {
        turned += (double)m[k + 2] * (double)m[k + 3];
        length += (double)m[k + 3] * (double)m[k + 3];
    }
    const double low = pass->viewport.enabled ? (double)pass->viewport.min_depth : 0.0;
    const double high = pass->viewport.enabled ? (double)pass->viewport.max_depth : 1.0;
    if (!(range > 0.0f) || !(length > 0.0) || !(high > low))
        return;
    const double bend = turned / length, shift = (double)m[14] - bend * (double)m[15];
    out[0] = 1.0f / range;
    out[1] = (float)(low + (high - low) * bend);
    out[2] = (float)((high - low) * shift);
}

#endif
