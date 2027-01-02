/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Tiny benchmark: it builds every frame of the fixed scene with the renderer of the
 * game and draws it on the threads of the processor. It needs no cartridge, no window and no GPU.
 */
#ifndef TINY_BENCH_H
#define TINY_BENCH_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "tiny/tiny_scene.h"
#include "soft/soft_view.h"

/** What a run draws: every frame, the frames before the measure, the size of the picture, the
 * threads that share it and how the scene looks. */
typedef struct TinyRun {
    uint32_t frames, warm;
    uint32_t width, height;
    uint32_t threads;
    bool stages; /* measures the stages, which slows the run a little */
    TinySceneSpec scene;
} TinyRun;

/** What a run reads of its host, so a test needs none of it. */
typedef struct TinyHost {
    uint64_t (*now_ns)(void);
    uint64_t (*cpu_ns)(void);
    uint64_t (*peak_bytes)(void);
    double (*load)(void);
} TinyHost;

/** The steady clock, the processor time and the largest resident size of the process, and the load
 * of the machine. */
TinyHost Tiny_HostReal(void);

/** What a run measured. Times are in milliseconds. The 1 percent low is the rate over the longest 1
 * percent of the frames. */
typedef struct TinyNumbers {
    size_t frames;
    double least_fps, average_fps, low_fps;
    double p50_ms, p95_ms, p99_ms;
    double cpu_ms; /* processor time of an average frame */
    double peak_mib;
    double load; /* the load of the machine over the last minute, at the end of the run */
    double stage_ms[SOFT_STAGES]; /* processor time of each stage of an average frame */
} TinyNumbers;

/** What a run gave. */
typedef struct TinyResult {
    TinyNumbers numbers;
    uint64_t pictures; /* a hash over the first and the last picture */
    size_t triangles;  /* of the last picture */
} TinyResult;

/** Takes the last picture of a run. Returns false when it could not. */
typedef struct TinySink {
    bool (*take)(void *self, const uint32_t *pixels, uint32_t width, uint32_t height);
    void *self;
} TinySink;

/**
 * Sums up the times of a run.
 * @param frame_ns The time of each frame. The call sorts them.
 * @param count How many frames there are.
 * @param out Takes the rates and the times of the frames. It leaves every other number at 0.
 * @return False without a frame.
 */
[[nodiscard]] bool Tiny_Sum(uint64_t *frame_ns, size_t count, TinyNumbers *out);

/**
 * Draws a run and measures it.
 * @param run What to draw.
 * @param host The clocks.
 * @param sink Takes the last picture, or nullptr for none.
 * @param out Takes what the run gave.
 * @return False for a run without a frame to measure, a size or a number of threads that is none,
 * and when a frame failed.
 */
[[nodiscard]] bool Tiny_Bench(const TinyRun *run, const TinyHost *host, const TinySink *sink,
                              TinyResult *out);

/**
 * Prints the two lines of a run, and a third one for the stages when it measured them.
 * @param stream Where to.
 * @param run What was drawn.
 * @param result What it gave.
 * @return False when the stream refused them.
 */
[[nodiscard]] bool Tiny_Report(FILE *stream, const TinyRun *run, const TinyResult *result);

#endif
