/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_PIPELINE_STATES_H
#define SYS_PIPELINE_STATES_H
#include <stdbool.h>
#include <stdint.h>

/* Every GPU pipeline the draw path can ask for, as a table known at build time. A pipeline differs by depth test, depth
 * write, cull mode and blend mode (sample count is the target's, one per run). The combiner mode, the lighting, the
 * texture filter, the alpha compare and the tile shifts are data the one shader reads, so a mod that asks for any of
 * them draws through one of these pipelines. The prewarm walks this table in order, so the same states are made in the
 * same order on every run. The counts are the renderer's enums (R_CULL_*, R_BLEND_*), and a test holds them equal. */

enum {
    SYS_PIPELINE_DEPTH_MODES = 4, /* test and write, test only, write only, neither */
    SYS_PIPELINE_CULL_MODES = 3,  /* none, front, back */
    SYS_PIPELINE_BLEND_MODES = 7, /* none, alpha, additive, premultiplied, multiply, modulate 2x, screen */
    SYS_PIPELINE_STATES = SYS_PIPELINE_DEPTH_MODES * SYS_PIPELINE_CULL_MODES * SYS_PIPELINE_BLEND_MODES
};

typedef struct {
    bool depth_test;
    bool depth_write;
    uint32_t cull;
    uint32_t blend;
} SysPipelineState;

/* The state at `index`, from 0 to SYS_PIPELINE_STATES minus 1, the likeliest first so a prewarm cut short by memory has
 * made the states a game uses most: the depth mode runs fastest (test and write, neither, test only, write only), then
 * the blend mode (none first), then the cull mode (none, back, front). False past the end, with `out` untouched. The
 * cull values are the renderer's R_CULL_NONE 0, R_CULL_FRONT 1 and R_CULL_BACK 2. */
static inline bool sys_pipeline_state(uint32_t index, SysPipelineState *out) {
    if (index >= SYS_PIPELINE_STATES)
        return false;
    static const uint32_t cull_order[SYS_PIPELINE_CULL_MODES] = {0, 2, 1};
    const uint32_t depth = index % SYS_PIPELINE_DEPTH_MODES;
    out->depth_test = depth == 0 || depth == 2;
    out->depth_write = depth == 0 || depth == 3;
    out->blend = index / SYS_PIPELINE_DEPTH_MODES % SYS_PIPELINE_BLEND_MODES;
    out->cull = cull_order[index / (SYS_PIPELINE_DEPTH_MODES * SYS_PIPELINE_BLEND_MODES)];
    return true;
}

#endif
