/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The runner's frame statistics at 984 Hz and 37 Hz, values that are no time, the floor policy's refusals and the JSON
 * string escapes. */
#include "client/cl_runner_stats.h"
#include "qcommon/com_format.h"
#include "test_check.h"
#include <float.h>
#include <math.h>
#include <string.h>

/* Frame intervals in nanoseconds: 1016 and 27027 microseconds after rounding. */
#define HZ_984 (UINT64_C(1000000000) / 984)
#define HZ_37 (UINT64_C(1000000000) / 37)

/**
 * Compares two figures to a thousandth.
 *
 * @param a One figure.
 * @param b The other.
 * @return True when they agree.
 */
static bool near(double a, double b) {
    return fabs(a - b) < 0.001;
}

/** 98 frames at 984 Hz and 2 at 37 Hz: the slow ones set the minimum and the 1 percent low. */
static void frame_rates(void) {
    uint32_t storage[100];
    RunnerFrames frames;
    runner_frames_init(&frames, storage, 100);
    for (int i = 0; i < 100; ++i)
        runner_frames_add(&frames, i % 50 == 7 ? HZ_37 : HZ_984);
    runner_frames_add(&frames, HZ_984);
    RunnerStats stats;
    Test_Check(runner_stats_compute(&frames, &stats) == 1 && stats.frames == 100 && frames.dropped == 1,
               "a full buffer counts what it drops");
    Test_Check(near(stats.max_fps, 1e6 / 1016) && near(stats.median_fps, 1e6 / 1016) &&
                   near(stats.p5_fps, 1e6 / 1016),
               "984 Hz frames");
    Test_Check(near(stats.min_fps, 1e6 / 27027) && near(stats.p1_fps, 1e6 / 27027), "37 Hz frames");
    Test_Check(near(stats.seconds, (98 * 1016 + 2 * 27027) / 1e6) && near(stats.mean_fps, 100 / stats.seconds),
               "the sum and the mean");

    runner_frames_init(&frames, storage, 3);
    runner_frames_add(&frames, 0);
    runner_frames_add(&frames, 1500);
    runner_frames_add(&frames, UINT64_MAX);
    Test_Check(storage[0] == 1 && storage[1] == 2 && storage[2] == UINT32_MAX,
               "an interval is at least 1 us, rounds, and saturates without wrapping");
    runner_frames_init(&frames, storage, 3);
    Test_Check(!runner_stats_compute(&frames, &stats) && stats.frames == 0, "no frames, no figures");
}

/** A value that is no time counts as 0 and the report stays JSON. */
static void series_values(void) {
    float storage[5];
    RunnerSeries series;
    runner_series_init(&series, storage, 5);
    static const double values[] = {NAN, INFINITY, -5.0, 1e300, 27.027, 1.016};
    for (size_t i = 0; i < sizeof values / sizeof values[0]; ++i)
        runner_series_add(&series, values[i]);
    Test_Check(series.dropped == 1 && storage[0] == 0.0f && storage[1] == 0.0f && storage[2] == 0.0f &&
                   storage[3] == FLT_MAX,
               "not a time is 0, too large is the largest float");
    RunnerSeriesStats stats;
    Test_Check(runner_series_compute(&series, &stats) == 1 && isfinite(stats.mean_ms) && isfinite(stats.max_ms),
               "every figure is a number");
}

/** A good policy, then every malformed line with the number of the line that is wrong. */
static void floor_policy(void) {
    RunnerFloor floors[2];
    int bad = 0;
    char text[1024];
    memset(text, '#', 600);
    Com_Text(text + 600, sizeof text - 600, "\r\n\r\n  menus 37 984\r\n1p-hopeless\t0 0");
    Test_Check(runner_floors_parse(text, floors, 2, &bad) == 2 && near(floors[0].min_fps, 37) &&
                   near(floors[0].p1_fps, 984) && strcmp(floors[1].scenario, "1p-hopeless") == 0,
               "comments of any length, blank lines and CRLF");
    static const char *const refused[] = {
        "a nan 1",   "a 1 nan",     "a inf inf", "a 1 inf",   "a 1e999 1e999", "a -1 2",
        "a 5 4",     "a 1",         "a",         "a 1 2 3",   "a 1x 2",        "a 1,2 3",
        "a 1 2#",    "menus 1 2",   "b 1 2",     "0123456789012345678901234567890123456789012345678901234567890123 1 2",
    };
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i) {
        Com_Text(text, sizeof text, "menus 1 2\n%s\n", refused[i]);
        bad = 0;
        /* "b 1 2" is good alone, and one floor too many for a table of one. */
        Test_Check(runner_floors_parse(text, floors, i == 14 ? 1 : 2, &bad) == -1 && bad == 2, refused[i]);
    }
}

/** Quotes, backslashes and control bytes are escaped, and no text is the empty string. */
static void json_strings(void) {
    FILE *f = tmpfile();
    Test_Check(f != NULL, "a scratch stream");
    runner_json_string(f, "a\"b\\c\n\x01");
    runner_json_string(f, NULL);
    char read[64] = {0};
    Test_Check(fseek(f, 0, SEEK_SET) == 0, "back to the start");
    const size_t got = fread(read, 1, sizeof read - 1, f);
    Test_Check(fclose(f) == 0, "the written file closes");
    Test_Check(got > 0 && strcmp(read, "\"a\\\"b\\\\c\\u000a\\u0001\"\"\"") == 0, "escaped");
}

/**
 * Runs the statistics checks.
 *
 * @return 0 when every check passed.
 */
int main(void) {
    frame_rates();
    series_values();
    floor_policy();
    json_strings();
    return 0;
}
