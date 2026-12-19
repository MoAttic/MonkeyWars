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

/* A per frame series in milliseconds (the CPU or the GPU time of each picture), in a fixed buffer the caller owns. */
typedef struct {
    float *ms;
    size_t count, capacity;
    uint64_t dropped; /* values past the capacity */
} HarnessSeries;

typedef struct {
    size_t frames;
    double max_ms, p99_ms, mean_ms; /* p99 is the nearest rank, as the frame times' */
} HarnessSeriesStats;

void harness_series_init(HarnessSeries *series, float *storage, size_t capacity);
void harness_series_add(HarnessSeries *series, double ms);
/* Sorts the series in place. Answers 0 with no values. */
int harness_series_compute(HarnessSeries *series, HarnessSeriesStats *stats);
/* The series as a JSON object to f: its values in picture order, then max_ms, p99_ms and mean_ms. Sorts the series. */
void harness_json_series(FILE *f, HarnessSeries *series);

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

/* The frozen picture check. A pause shows one world frame for as long as the game runs no tick, so every picture the
 * unlock machinery presents for the same game frame under a pause must read the same pixels, at any rate and any alpha.
 * One note per presented picture, in presentation order. Zero is its initial state. */
typedef struct {
    int have;                /* a paused picture came before this one */
    uint64_t game_frame;     /* the game frame that picture showed */
    uint64_t hash;           /* its pixels */
    uint64_t presents;       /* pictures presented under a pause */
    uint64_t compared;       /* of those, the ones that followed a paused picture of the same game frame */
    uint64_t flickers;       /* of those, the ones whose pixels differ from it */
} HarnessFrozen;

/* Notes one picture: its game frame, whether the pause showed, the hash of its pixels. Answers 1 when it flickers: it
 * follows a paused picture of the same game frame and reads other pixels. */
int harness_frozen_note(HarnessFrozen *frozen, uint64_t game_frame, int paused, uint64_t hash);

/* JSON string body of text (quotes and control characters escaped) to f. */
void harness_json_string(FILE *f, const char *text);
/* The stats as a JSON object to f. */
void harness_json_stats(FILE *f, const HarnessStats *stats);

#ifdef __cplusplus
}
#endif
#endif
