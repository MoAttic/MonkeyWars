/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_PIPELINE_STATES_H
#define SYS_PIPELINE_STATES_H
#include <stdbool.h>
#include <stdint.h>

/* What the draw path decides about GPU pipelines and copies without a device: the states the prewarm builds, the slot of a
 * sampler, and the part of the target the world seal reads.
 *
 * A pipeline differs by fragment body (which the combiner mode picks), depth test, depth write, cull mode and blend mode.
 * A software Vulkan holds megabytes for each one, so the prewarm builds only the states the renderer produces: the HUD and
 * the loading bar, the glyphs, and the opaque and alpha blended world draws in the plain and the whole fragment body.
 * Every other state is built when a draw first asks for it. */

enum {
    SYS_PIPELINE_CULL_MODES = 3,  /* none, front, back */
    SYS_PIPELINE_BLEND_MODES = 7, /* none, alpha, additive, premultiplied, multiply, modulate 2x, screen */
    SYS_PIPELINE_SAMPLERS = 18,   /* 3 wraps across by 3 wraps down by 2 filters */
    SYS_PIPELINE_STATES = 7       /* the states the prewarm builds */
};

/* The values are the renderer's enums (R_COMBINER_*, R_CULL_*, R_BLEND_*), and a test holds them equal. */
typedef struct {
    uint32_t combiner;
    bool depth_test;
    bool depth_write;
    uint32_t cull;
    uint32_t blend;
} SysPipelineState;

/* The prewarm state at `index`, from 0 to SYS_PIPELINE_STATES minus 1, the likeliest first so a prewarm cut short has made
 * the states a game uses most. False past the end, with `out` untouched. */
static inline bool sys_pipeline_state(uint32_t index, SysPipelineState *out) {
    static const SysPipelineState states[SYS_PIPELINE_STATES] = {
        {5, true, true, 0, 0},   /* opaque world, combiner program */
        {5, true, false, 0, 1},  /* alpha blended world, combiner program */
        {0, true, true, 0, 0},   /* opaque world, modulate */
        {0, true, false, 0, 1},  /* alpha blended world, modulate */
        {0, false, false, 0, 1}, /* HUD images and fills */
        {4, false, false, 0, 3}, /* HUD and menu glyphs */
        {0, false, false, 0, 0}, /* the loading bar */
    };
    if (index >= SYS_PIPELINE_STATES)
        return false;
    *out = states[index];
    return true;
}

/* The slot of a sampler among the SYS_PIPELINE_SAMPLERS, from the renderer's wrap values (0 to 2) and filter (0 or 1). */
static inline uint32_t sys_sampler_slot(uint32_t wrap_u, uint32_t wrap_v, uint32_t filter) {
    return (wrap_u * 3u + wrap_v) * 2u + filter;
}

/* How far from a pixel the world seal reads, in pixels (seal.frag, MAX_GAP). */
enum { SYS_SEAL_REACH = 2 };

typedef struct {
    uint32_t x, y, width, height;
} SysCopyRegion;

/* The part of a width by height target the seal of the run from (x0, y0) to (x1, y1) reads: the run grown by the seal's
 * reach and cut to the target. False when nothing of it is on the target. */
static inline bool sys_seal_copy_region(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t width, uint32_t height,
                                        SysCopyRegion *out) {
    const int64_t left = (int64_t)x0 - SYS_SEAL_REACH, top = (int64_t)y0 - SYS_SEAL_REACH;
    const int64_t right = (int64_t)x1 + SYS_SEAL_REACH, foot = (int64_t)y1 + SYS_SEAL_REACH;
    const int64_t cut_left = left > 0 ? left : 0, cut_top = top > 0 ? top : 0;
    const int64_t cut_right = right < (int64_t)width ? right : (int64_t)width;
    const int64_t cut_foot = foot < (int64_t)height ? foot : (int64_t)height;
    if (cut_right <= cut_left || cut_foot <= cut_top)
        return false;
    *out = (SysCopyRegion){(uint32_t)cut_left, (uint32_t)cut_top, (uint32_t)(cut_right - cut_left),
                           (uint32_t)(cut_foot - cut_top)};
    return true;
}

#endif
