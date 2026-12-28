/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The runner's seam to the renderer. cl_runner.c reads the renderer's diagnostics only through the hook here, so it
 * links no renderer and no window: the frame owner that has them calls runner_render_install once before the run, and
 * a run without it reports "render": {"available": 0}. */
#ifndef RAGE_RUNNER_RENDER_H
#define RAGE_RUNNER_RENDER_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* What the renderer did with the last graphics task. */
typedef struct {
    size_t items, fills, texrects, draws, passes;
    size_t skipped_unsupported; /* draws the renderer could not express */
    size_t skipped_missing;     /* draws, textures or materials that were not there or were refused */
} RunnerRenderFrame;

/* The sums of the frames over the measured window, and the pictures that held a frame. */
typedef struct {
    unsigned long long pictures;
    struct {
        unsigned long long items, fills, texrects, draws, passes, skipped_unsupported, skipped_missing;
    } frame;
} RunnerRenderTotals;

/* What was made since the program started, and the bytes of the scene textures the GPU holds now. */
typedef struct {
    unsigned long long pictures, textures, pipelines, models;
    unsigned long long texture_bytes;
} RunnerRenderWork;

typedef struct {
    /* Fills *out with what the renderer drew last. False before its first task. */
    bool (*last)(RunnerRenderFrame *out);
    /* Fills *out with what was made so far. False before the first picture. */
    bool (*work)(RunnerRenderWork *out);
} RunnerRenderHooks;

/* Before the run. The hooks are copied; NULL removes them. */
void runner_render_install(const RunnerRenderHooks *hooks);
#endif
