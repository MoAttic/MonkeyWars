/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Frame time statistics of one measured window and the minimum FPS floor policy. Pure: a unit test feeds it frame times. */
#ifndef RAGE_HARNESS_STATS_H
#define RAGE_HARNESS_STATS_H
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Frame times in microseconds, one per picture that reached the window, in a fixed buffer the caller owns (nothing is
 * allocated while a run measures). */
typedef struct {
    uint32_t *us;
    size_t count, capacity;
    uint64_t dropped; /* pictures past the capacity */
} HarnessFrames;

void harness_frames_init(HarnessFrames *frames, uint32_t *storage, size_t capacity);
void harness_frames_add(HarnessFrames *frames, uint64_t interval_ns);

typedef struct {
    size_t frames;
    double seconds;     /* sum of the frame times */
    double min_fps;     /* 1 / the longest frame */
    double p1_fps;      /* the FPS the slowest 1 percent of frames stay under: 1 / the 99th percentile frame time */
    double p5_fps;
    double p10_fps;     /* 10 percent low FPS: 1 / the frame time at rank 0.90 */
    double median_fps;
    double mean_fps;    /* frames / seconds */
    double max_fps;
    double p90_ms, p95_ms, p99_ms, max_ms;
} HarnessStats;

/* Sorts the frame times in place. Answers 0 with no frames. */
int harness_stats_compute(HarnessFrames *frames, HarnessStats *stats);

/* The floor policy: one "<scenario> <min_fps> <p1_fps>" line per gated scenario, '#' comments. A scenario's measured
 * min and p1 FPS must be at or above its floors; floors only move up as fixes land. */
typedef struct {
    char scenario[64];
    double min_fps, p1_fps;
} HarnessFloor;

/* Parses the policy text into floors (at most max). Answers the count, or -1 with the line number in *bad_line. */
int harness_floors_parse(const char *text, HarnessFloor *floors, int max, int *bad_line);
const HarnessFloor *harness_floor_find(const HarnessFloor *floors, int count, const char *scenario);
/* 1 when the stats meet the floor. */
int harness_floor_met(const HarnessFloor *floor, const HarnessStats *stats);

/* JSON string body of text (quotes and control characters escaped) to f. */
void harness_json_string(FILE *f, const char *text);
/* The stats as a JSON object to f. */
void harness_json_stats(FILE *f, const HarnessStats *stats);

#ifdef __cplusplus
}
#endif
#endif
