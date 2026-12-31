/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cl_runner_stats.h"
#include <ctype.h>
#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void runner_frames_init(RunnerFrames *frames, uint32_t *storage, size_t capacity)
{
    frames->us = storage;
    frames->count = 0;
    frames->capacity = capacity;
    frames->dropped = 0;
}

void runner_frames_add(RunnerFrames *frames, uint64_t interval_ns)
{
    if (frames->count >= frames->capacity) {
        ++frames->dropped;
        return;
    }
    /* Rounded without adding first, which would wrap at the top of the range. */
    const uint64_t us = interval_ns / 1000 + (interval_ns % 1000 >= 500);
    const uint32_t stored = us ? (uint32_t)us : 1;
    frames->us[frames->count++] = us > UINT32_MAX ? UINT32_MAX : stored;
}

void runner_series_init(RunnerSeries *series, float *storage, size_t capacity)
{
    series->ms = storage;
    series->count = 0;
    series->capacity = capacity;
    series->dropped = 0;
}

void runner_series_add(RunnerSeries *series, double ms)
{
    if (series->count >= series->capacity) {
        ++series->dropped;
        return;
    }
    /* A value that is no time counts as 0, so the report stays JSON and the pictures stay aligned. */
    const double kept = isfinite(ms) && ms > 0.0 ? ms : 0.0;
    series->ms[series->count++] = kept > (double)FLT_MAX ? FLT_MAX : (float)kept;
}

static int by_float(const void *a, const void *b)
{
    const float x = *(const float *)a, y = *(const float *)b;
    return x < y ? -1 : x > y;
}

int runner_series_compute(RunnerSeries *series, RunnerSeriesStats *stats)
{
    memset(stats, 0, sizeof *stats);
    if (!series->count) return 0;
    qsort(series->ms, series->count, sizeof *series->ms, by_float);
    double total = 0.0;
    for (size_t i = 0; i < series->count; ++i) total += (double)series->ms[i];
    size_t at = (size_t)(0.99 * (double)series->count);
    if (at >= series->count) at = series->count - 1;
    stats->frames = series->count;
    stats->max_ms = (double)series->ms[series->count - 1];
    stats->p99_ms = (double)series->ms[at];
    stats->mean_ms = total / (double)series->count;
    return 1;
}

void runner_json_series(FILE *f, RunnerSeries *series)
{
    /* Write errors stay on the stream: the caller checks it once, at the end of the report. */
    (void)fputs("{\"values\": [", f);
    for (size_t i = 0; i < series->count; ++i)
        (void)fprintf(f, "%s%.3f", i ? ", " : "", (double)series->ms[i]);
    RunnerSeriesStats stats;
    (void)runner_series_compute(series, &stats);
    (void)fprintf(f, "], \"frames\": %zu, \"max_ms\": %.3f, \"p99_ms\": %.3f, \"mean_ms\": %.3f}",
                  stats.frames, stats.max_ms, stats.p99_ms, stats.mean_ms);
}

static int by_value(const void *a, const void *b)
{
    const uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

/* The frame time at fraction q of the sorted times (nearest rank). */
static uint32_t rank(const RunnerFrames *frames, double q)
{
    size_t i = (size_t)(q * (double)frames->count);
    if (i >= frames->count) i = frames->count - 1;
    return frames->us[i];
}

static double fps_of(uint32_t us) { return us ? 1e6 / (double)us : 0.0; }

int runner_stats_compute(RunnerFrames *frames, RunnerStats *stats)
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

static const char *skip_blanks(const char *at)
{
    while (isspace((unsigned char)*at)) ++at;
    return at;
}

/* A finite decimal at *at that ends at a blank or the end of the row, which moves *at past it. */
static int floor_number(const char **at, double *value)
{
    const char *from = skip_blanks(*at);
    char *end = NULL;
    *value = strtod(from, &end);
    if (end == from || !isfinite(*value)) return 0;
    if (*end && !isspace((unsigned char)*end)) return 0;
    *at = end;
    return 1;
}

/* One policy row, which starts at its scenario id: the id, the minimum FPS and the 1 percent low FPS. */
static int floor_row(const char *row, RunnerFloor *floor)
{
    size_t n = 0;
    while (row[n] && !isspace((unsigned char)row[n])) ++n;
    if (n >= sizeof floor->scenario) return 0;
    memcpy(floor->scenario, row, n);
    floor->scenario[n] = 0;
    const char *at = row + n;
    const bool numbers = floor_number(&at, &floor->min_fps) && floor_number(&at, &floor->p1_fps);
    if (!numbers || *skip_blanks(at)) return 0;
    return floor->min_fps >= 0 && floor->p1_fps >= floor->min_fps;
}

int runner_floors_parse(const char *text, RunnerFloor *floors, int max, int *bad_line)
{
    int count = 0, line = 0;
    while (text && *text) {
        const char *end = strchr(text, '\n');
        const char *stop = end ? end : text + strlen(text);
        const char *start = text;
        char row[256];
        ++line;
        text = end ? end + 1 : stop;
        while (start < stop && isspace((unsigned char)*start)) ++start;
        if (start == stop || *start == '#') continue; /* a comment may be any length */
        const size_t kept = (size_t)(stop - start);
        if (kept >= sizeof row) goto bad;
        memcpy(row, start, kept);
        row[kept] = 0;
        RunnerFloor floor;
        /* Two lines for one scenario leave it open which floor holds. */
        if (count >= max || !floor_row(row, &floor) || runner_floor_find(floors, count, floor.scenario))
            goto bad;
        floors[count++] = floor;
    }
    return count;
bad:
    if (bad_line) *bad_line = line;
    return -1;
}

const RunnerFloor *runner_floor_find(const RunnerFloor *floors, int count, const char *scenario)
{
    for (int i = 0; i < count; ++i)
        if (!strcmp(floors[i].scenario, scenario)) return &floors[i];
    return NULL;
}

int runner_floor_met(const RunnerFloor *floor, const RunnerStats *stats)
{
    return stats->frames > 0 && stats->min_fps >= floor->min_fps && stats->p1_fps >= floor->p1_fps;
}

void runner_json_string(FILE *f, const char *text)
{
    (void)fputc('"', f);
    for (size_t i = 0; text && text[i]; ++i) {
        const unsigned char c = (unsigned char)text[i];
        if (c == '"' || c == '\\') (void)fprintf(f, "\\%c", c);
        else if (c < 0x20) (void)fprintf(f, "\\u%04x", (unsigned)c);
        else (void)fputc(c, f);
    }
    (void)fputc('"', f);
}

void runner_json_stats(FILE *f, const RunnerStats *s)
{
    (void)fprintf(f,
                  "{\"frames\": %zu, \"seconds\": %.3f, \"min_fps\": %.2f, \"p1_fps\": %.2f, \"p5_fps\": %.2f, "
                  "\"p10_fps\": %.2f, \"median_fps\": %.2f, \"mean_fps\": %.2f, \"max_fps\": %.2f, \"p90_ms\": %.3f, "
                  "\"p95_ms\": %.3f, \"p99_ms\": %.3f, \"max_ms\": %.3f}",
                  s->frames, s->seconds, s->min_fps, s->p1_fps, s->p5_fps, s->p10_fps, s->median_fps, s->mean_fps,
                  s->max_fps, s->p90_ms, s->p95_ms, s->p99_ms, s->max_ms);
}
