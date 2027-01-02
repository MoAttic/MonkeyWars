/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Tiny benchmark: it builds every frame of the fixed scene with the renderer of the
 * game and draws it on the threads of the processor. It needs no cartridge, no window and no GPU.
 * The measure, its host and its numbers are those of the engine (tiny.h).
 */
#ifndef TINY_BENCH_H
#define TINY_BENCH_H

#include <stdio.h>

#include "tiny.h"
#include "tiny/tiny_scene.h"

/** What a run draws: every frame, the frames before the measure, the size of the picture, the
 * threads that share it, how the scene looks and the processor time that a frame may take. */
typedef struct TinyRun {
    uint32_t frames, warm;
    uint32_t width, height;
    uint32_t threads;
    bool stages; /* measures the stages, which slows the run a little */
    TinySceneSpec scene;
    double cpu_budget_ms; /* the most processor time of an average frame, 0 for no budget */
} TinyRun;

/**
 * Draws a run and measures it.
 * @param run What to draw.
 * @param host The clocks.
 * @param sink Takes the last picture, or nullptr for none.
 * @param out Takes what the run gave.
 * @return False for a run without a frame to measure, a size or a number of threads that is none,
 * and when a frame failed.
 */
[[nodiscard]] bool Tiny_Bench(const TinyRun *run, const MoTechTinyHost *host,
                              const MoTechTinySink *sink, MoTechTinyResult *out);

/**
 * Prints the two lines of a run, and a third one for the stages when it measured them.
 * @param stream Where to.
 * @param run What was drawn.
 * @param result What it gave.
 * @return False when the stream refused them.
 */
[[nodiscard]] bool Tiny_Report(FILE *stream, const TinyRun *run, const MoTechTinyResult *result);

#endif
