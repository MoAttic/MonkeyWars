/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "harness_stats.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

void harness_frames_init(HarnessFrames *frames, uint32_t *storage, size_t capacity)
{
    frames->us = storage;
    frames->count = 0;
    frames->capacity = capacity;
    frames->dropped = 0;
}

void harness_frames_add(HarnessFrames *frames, uint64_t interval_ns)
{
    if (frames->count >= frames->capacity) {
        ++frames->dropped;
        return;
    }
    const uint64_t us = (interval_ns + 500) / 1000;
    frames->us[frames->count++] = us > UINT32_MAX ? UINT32_MAX : us ? (uint32_t)us : 1;
}

void harness_series_init(HarnessSeries *series, float *storage, size_t capacity)
{
    series->ms = storage;
    series->count = 0;
    series->capacity = capacity;
    series->dropped = 0;
}

void harness_series_add(HarnessSeries *series, double ms)
{
    if (series->count >= series->capacity) {
        ++series->dropped;
        return;
    }
    series->ms[series->count++] = ms > 0.0 ? (float)ms : 0.0f;
}

static int by_float(const void *a, const void *b)
{
    const float x = *(const float *)a, y = *(const float *)b;
    return x < y ? -1 : x > y;
}

int harness_series_compute(HarnessSeries *series, HarnessSeriesStats *stats)
{
    memset(stats, 0, sizeof *stats);
    if (!series->count) return 0;
    qsort(series->ms, series->count, sizeof *series->ms, by_float);
    double total = 0.0;
    for (size_t i = 0; i < series->count; ++i) total += series->ms[i];
    size_t at = (size_t)(0.99 * (double)series->count);
    if (at >= series->count) at = series->count - 1;
    stats->frames = series->count;
    stats->max_ms = series->ms[series->count - 1];
    stats->p99_ms = series->ms[at];
    stats->mean_ms = total / (double)series->count;
    return 1;
}

void harness_json_series(FILE *f, HarnessSeries *series)
{
    fputs("{\"values\": [", f);
    for (size_t i = 0; i < series->count; ++i) fprintf(f, "%s%.3f", i ? ", " : "", (double)series->ms[i]);
    HarnessSeriesStats stats;
    (void)harness_series_compute(series, &stats);
    fprintf(f, "], \"frames\": %zu, \"max_ms\": %.3f, \"p99_ms\": %.3f, \"mean_ms\": %.3f}", stats.frames, stats.max_ms,
            stats.p99_ms, stats.mean_ms);
}

static int by_value(const void *a, const void *b)
{
    const uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

/* The frame time at fraction q of the sorted times (nearest rank). */
static uint32_t rank(const HarnessFrames *frames, double q)
{
    size_t i = (size_t)(q * (double)frames->count);
    if (i >= frames->count) i = frames->count - 1;
    return frames->us[i];
}

static double fps_of(uint32_t us) { return us ? 1e6 / (double)us : 0.0; }

int harness_stats_compute(HarnessFrames *frames, HarnessStats *stats)
{
    memset(stats, 0, sizeof *stats);
    if (!frames->count) return 0;
    qsort(frames->us, frames->count, sizeof *frames->us, by_value);
    uint64_t total = 0;
    for (size_t i = 0; i < frames->count; ++i) total += frames->us[i];
    stats->frames = frames->count;
    stats->seconds = (double)total / 1e6;
    stats->max_ms = frames->us[frames->count - 1] / 1000.0;
    stats->min_fps = fps_of(frames->us[frames->count - 1]);
    stats->max_fps = fps_of(frames->us[0]);
    stats->p99_ms = rank(frames, 0.99) / 1000.0;
    stats->p95_ms = rank(frames, 0.95) / 1000.0;
    stats->p90_ms = rank(frames, 0.90) / 1000.0;
    stats->p10_fps = fps_of(rank(frames, 0.90));
    stats->p1_fps = fps_of(rank(frames, 0.99));
    stats->p5_fps = fps_of(rank(frames, 0.95));
    stats->median_fps = fps_of(rank(frames, 0.50));
    stats->mean_fps = stats->seconds > 0 ? (double)frames->count / stats->seconds : 0.0;
    return 1;
}

int harness_floors_parse(const char *text, HarnessFloor *floors, int max, int *bad_line)
{
    int count = 0, line = 0;
    while (text && *text) {
        const char *end = strchr(text, '\n');
        const size_t length = end ? (size_t)(end - text) : strlen(text);
        char row[256];
        ++line;
        if (length >= sizeof row) goto bad;
        memcpy(row, text, length);
        row[length] = 0;
        text = end ? end + 1 : text + length;
        char *p = row;
        while (isspace((unsigned char)*p)) ++p;
        if (!*p || *p == '#') continue;
        HarnessFloor floor;
        char tail;
        if (count >= max || sscanf(p, "%63s %lf %lf %c", floor.scenario, &floor.min_fps, &floor.p1_fps, &tail) != 3 ||
            floor.min_fps < 0 || floor.p1_fps < floor.min_fps)
            goto bad;
        floors[count++] = floor;
    }
    return count;
bad:
    if (bad_line) *bad_line = line;
    return -1;
}

const HarnessFloor *harness_floor_find(const HarnessFloor *floors, int count, const char *scenario)
{
    for (int i = 0; i < count; ++i)
        if (!strcmp(floors[i].scenario, scenario)) return &floors[i];
    return NULL;
}

int harness_floor_met(const HarnessFloor *floor, const HarnessStats *stats)
{
    return stats->frames > 0 && stats->min_fps >= floor->min_fps && stats->p1_fps >= floor->p1_fps;
}

int harness_frozen_note(HarnessFrozen *frozen, uint64_t game_frame, int paused, uint64_t hash)
{
    if (!paused) {
        frozen->have = 0;
        return 0;
    }
    ++frozen->presents;
    int flicker = 0;
    if (frozen->have && frozen->game_frame == game_frame) {
        ++frozen->compared;
        if (frozen->hash != hash) {
            ++frozen->flickers;
            flicker = 1;
        }
    }
    frozen->have = 1;
    frozen->game_frame = game_frame;
    frozen->hash = hash;
    return flicker;
}

void harness_json_string(FILE *f, const char *text)
{
    fputc('"', f);
    for (const unsigned char *p = (const unsigned char *)(text ? text : ""); *p; ++p) {
        if (*p == '"' || *p == '\\') fprintf(f, "\\%c", *p);
        else if (*p < 0x20) fprintf(f, "\\u%04x", *p);
        else fputc(*p, f);
    }
    fputc('"', f);
}

void harness_json_stats(FILE *f, const HarnessStats *s)
{
    fprintf(f,
            "{\"frames\": %zu, \"seconds\": %.3f, \"min_fps\": %.2f, \"p1_fps\": %.2f, \"p5_fps\": %.2f, "
            "\"p10_fps\": %.2f, \"median_fps\": %.2f, \"mean_fps\": %.2f, \"max_fps\": %.2f, \"p90_ms\": %.3f, "
            "\"p95_ms\": %.3f, \"p99_ms\": %.3f, \"max_ms\": %.3f}",
            s->frames, s->seconds, s->min_fps, s->p1_fps, s->p5_fps, s->p10_fps, s->median_fps, s->mean_fps,
            s->max_fps, s->p90_ms, s->p95_ms, s->p99_ms, s->max_ms);
}
