/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The scene depth that a soft draw reads (R_DrawState.soft), planned the same way for every GPU device. It draws nothing
 * and names no device.
 *
 * No device can read the depth it tests against: a multisampled depth has no single value, and OpenGL ES 2.0 cannot read a
 * depth buffer in use. So a device draws the solid surfaces of the scene once more, depth alone and with one sample, into a
 * texture of the size of the target. Only the passes that share one depth clear with a soft draw make such a scene, so a picture
 * without a soft draw costs nothing.
 *
 * A phone draws in tiles: leaving a target in the middle of its picture stores all of it, and coming back loads all of it again.
 * So an OpenGL ES device draws the scenes of a target before it binds the target (Sys_GpuScenesEnd).
 */
#ifndef SYS_GPU_DEPTH_H
#define SYS_GPU_DEPTH_H

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "renderer/r_present.h"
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
 * Finds the next scene that a soft draw reads.
 * @param passes The passes of the frame.
 * @param at Where to look from, moved to the first pass of the scene, or to end when there is none.
 * @param end The end of the passes of the target.
 * @return The end of the passes of the scene, or end when there is none.
 */
static inline size_t Sys_GpuSceneNext(const R_Pass *passes, size_t *at, size_t end) {
    for (; *at < end; ++*at) {
        /* The first pass of a frame clears the depth of the whole target (R_ResolvePassTarget). */
        const bool clears = *at == 0 || ((uint32_t)passes[*at].clear_flags & (uint32_t)R_CLEAR_DEPTH) != 0;
        const size_t scene_end = clears ? Sys_GpuSceneEnd(passes, *at, end) : *at;
        if (scene_end > *at)
            return scene_end;
    }
    return end;
}

/* A part of a target in pixels from its top left corner. Nothing lies in it while right is not past left. */
typedef struct Sys_GpuSceneBox {
    float left, top, right, bottom;
} Sys_GpuSceneBox;

/**
 * Finds the pixels that the passes of a scene can draw or read.
 * @param passes The passes of the frame.
 * @param from The first pass of the scene.
 * @param end The end of its passes.
 * @param width Target width.
 * @param height Target height.
 * @return A box around them.
 */
static inline Sys_GpuSceneBox Sys_GpuSceneArea(const R_Pass *passes, size_t from, size_t end, uint32_t width, uint32_t height) {
    Sys_GpuSceneBox all = {.left = (float)width, .top = (float)height};
    for (size_t p = from; p < end; ++p) {
        R_PassTarget plan;
        if (!passes[p].has_mesh)
            continue;
        R_ResolvePassTarget(&passes[p], p, width, height, &plan);
        const float left = fmaxf(floorf(plan.viewport_x), (float)plan.scissor_x);
        const float top = fmaxf(floorf(plan.viewport_y), (float)plan.scissor_y);
        const float right = fminf(ceilf(plan.viewport_x + plan.viewport_w), (float)plan.scissor_x + (float)plan.scissor_w);
        const float bottom = fminf(ceilf(plan.viewport_y + plan.viewport_h), (float)plan.scissor_y + (float)plan.scissor_h);
        if (right > left && bottom > top)
            all = (Sys_GpuSceneBox){fminf(all.left, left), fminf(all.top, top), fmaxf(all.right, right), fmaxf(all.bottom, bottom)};
    }
    return all;
}

/**
 * Tells whether two parts of a target share a pixel.
 * @param a One part.
 * @param b The other.
 * @return True when they do.
 */
static inline bool Sys_GpuSceneBoxesMeet(const Sys_GpuSceneBox *a, const Sys_GpuSceneBox *b) {
    const bool across = a->left < b->right && b->left < a->right;
    const bool down = a->top < b->bottom && b->top < a->bottom;
    return across && down;
}

/**
 * Finds how far the scenes of a target fit in one depth picture, as those of the views of a split screen do. Each scene clears the
 * depth, so two that share a pixel need a picture each.
 * @param passes The passes of the frame.
 * @param from The pass to start at.
 * @param end The end of the passes of the target.
 * @param width Target width.
 * @param height Target height.
 * @return The first pass of the first scene that shares a pixel with one before it, or end when all of them fit.
 */
static inline size_t Sys_GpuScenesEnd(const R_Pass *passes, size_t from, size_t end, uint32_t width, uint32_t height) {
    size_t at = from;
    for (size_t scene_end = Sys_GpuSceneNext(passes, &at, end); at < end; scene_end = Sys_GpuSceneNext(passes, &at, end)) {
        const Sys_GpuSceneBox box = Sys_GpuSceneArea(passes, at, scene_end, width, height);
        size_t before = from;
        for (size_t before_end = Sys_GpuSceneNext(passes, &before, at); before < at;
             before_end = Sys_GpuSceneNext(passes, &before, at)) {
            const Sys_GpuSceneBox other = Sys_GpuSceneArea(passes, before, before_end, width, height);
            if (Sys_GpuSceneBoxesMeet(&box, &other))
                return at;
            before = before_end;
        }
        at = scene_end;
    }
    return end;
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
