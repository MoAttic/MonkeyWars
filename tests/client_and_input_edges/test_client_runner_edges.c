/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The edges of the runner's script player and frame statistics: empty, cut off and oversized scripts, step counts at the
 * ends of their ranges, frame and series times that are zero, negative or not finite, and percentiles of one value and of
 * very many. */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "client/cl_runner_script.h"
#include "client/cl_runner_stats.h"
#include "test_check.h"
#include "../test_text.h"

static RunnerScript script;

static bool near(double a, double b)
{
    return fabs(a - b) < 1e-6;
}

/** A script cut at any byte parses or names a word inside what is left of it. */
static void cut_scripts(void)
{
    static const char whole[] = "start seated match=1 press=A+DD@F stick=-128,127:984 idle=37 combat=2147483647 "
                                "measure=1 owner=17 level=35 boss=15 bots=7 cheats timeup win mark same match=0";
    for (size_t length = 0; length < sizeof whole; ++length) {
        char cut[sizeof whole];
        memcpy(cut, whole, length);
        cut[length] = '\0';
        int words = 0;
        for (size_t i = 0; i < length; ++i)
            words += cut[i] != ' ' && (i == 0 || cut[i - 1] == ' ');
        RunnerStep steps[24];
        int bad = -1;
        const int count = runner_steps_parse(cut, steps, 24, &bad);
        if (count >= 0)
            Test_Check(count == words && steps[count].kind == RUNNER_STEP_END && bad == -1, "a whole prefix");
        else
            Test_Check(bad == words - 1, "only the last word is cut");
    }
}

static void table_and_word_limits(void)
{
    RunnerStep steps[4];
    int bad = -1;
    Test_Check(runner_steps_parse(NULL, steps, 4, &bad) == 0 && steps[0].kind == RUNNER_STEP_END, "no text");
    Test_Check(runner_steps_parse("start start start", steps, 4, &bad) == 3, "the table is just large enough");
    Test_Check(runner_steps_parse("start start start start", steps, 4, &bad) == -1 && bad == 3, "one word too many");
    Test_Check(runner_steps_parse("start", steps, -1, &bad) == -1 && bad == 0, "a negative table");
    Test_Check(runner_steps_parse("nothing", steps, 4, NULL) == -1, "no place to name the word");

    char word[80] = {0};
    /*"idle=" and 57 zeros, then the digits that reach and pass the longest word. */
    Test_Text(word, sizeof word, "idle=%057d", 0);
    word[62] = '1';
    Test_Check(runner_steps_parse(word, steps, 4, &bad) == 1 && steps[0].polls == 1, "a word of 63 bytes");
    word[62] = '0';
    word[63] = '1';
    Test_Check(runner_steps_parse(word, steps, 4, &bad) == -1 && bad == 0, "a word of 64 bytes");

    Test_Check(runner_steps_parse("idle=2147483647 owner=-2147483648", steps, 4, NULL) == 2 &&
                   steps[0].polls == INT32_MAX && steps[1].arg == INT32_MIN,
               "the ends of a count");
    static const char *const refused[] = {"idle=2147483648", "owner=-2147483649", "bots=8",   "level=-1",
                                          "boss=11",         "measure=0",         "match=-1", "idle=-"};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i)
        Test_Check(runner_steps_parse(refused[i], steps, 4, &bad) == -1, refused[i]);
}

/** Polls a scenario of the given steps until it ends or the polls run out. Answers the polls taken. */
static int play(const RunnerStep *steps, const RunnerView *view, int polls)
{
    static RunnerScenario scenario;
    scenario = (RunnerScenario){.steps = steps};
    RunnerPad pads[RUNNER_PADS];
    runner_script_begin(&script, &scenario);
    int taken = 0;
    while (taken < polls && script.status == RUNNER_RUNNING) {
        runner_script_poll(&script, view, pads);
        ++taken;
    }
    return taken;
}

static void extreme_step_counts(void)
{
    const RunnerView view = {.owner = RUNNER_OWNER_NONE};
    static const int32_t none[] = {0, -1, INT32_MIN};
    for (size_t i = 0; i < sizeof none / sizeof none[0]; ++i) {
        const RunnerStep steps[] = {{.kind = RUNNER_STEP_IDLE, .polls = none[i]},
                                    {.kind = RUNNER_STEP_STICK, .polls = none[i]},
                                    {.kind = RUNNER_STEP_MEASURE, .polls = none[i]},
                                    {.kind = RUNNER_STEP_END}};
        Test_Check(play(steps, &view, 3) == 1 && script.status == RUNNER_PASSED && !script.measuring, "no polls to wait");
    }
    const RunnerStep forever[] = {{.kind = RUNNER_STEP_PRESS, .buttons = RUNNER_A, .polls = INT32_MAX, .arg = INT32_MAX},
                                  {.kind = RUNNER_STEP_END}};
    Test_Check(play(forever, &view, 984) == 984 && script.status == RUNNER_RUNNING && script.step == 0, "still pressing");
    script.step_poll = (long)(LONG_MAX > INT32_MAX ? 2LL * INT32_MAX : (long long)LONG_MAX);
    RunnerPad pads[RUNNER_PADS];
    runner_script_poll(&script, &view, pads);
    Test_Check(script.status == RUNNER_PASSED && pads[0].buttons == 0, "press and release counts add without wrapping");

    const RunnerStep wait[] = {{.kind = RUNNER_STEP_OWNER, .arg = RUNNER_OWNER_RESULTS, .polls = 37, .note = "results"},
                               {.kind = RUNNER_STEP_END}};
    Test_Check(play(wait, &view, 1000) == 38 && script.status == RUNNER_FAILED, "a wait fails on the poll after its limit");
    Test_Check(strstr(script.failure, "step 1 (results): timed out after 38 polls"), "and says so");
}

/** Steps that take no poll run at most 64 to a poll, and the rest wait for the next one. */
static void instant_steps(void)
{
    static RunnerStep steps[131];
    for (int i = 0; i < 130; ++i)
        steps[i] = (RunnerStep){.kind = RUNNER_STEP_CHEATS};
    steps[130] = (RunnerStep){.kind = RUNNER_STEP_END};
    const RunnerView view = {.owner = RUNNER_OWNER_NONE};
    Test_Check(play(steps, &view, 1) == 1 && script.status == RUNNER_RUNNING && script.step == 64, "64 in a poll");
    Test_Check(play(steps, &view, 10) == 3 && script.status == RUNNER_PASSED, "130 in three polls");
}

static void damaged_steps(void)
{
    const RunnerView view = {.owner = RUNNER_OWNER_NONE, .match = 1, .boss_kinds = ~0U};
    const RunnerStep unknown[] = {{.kind = 200}, {.kind = RUNNER_STEP_END}};
    Test_Check(play(unknown, &view, 2) == 1 && script.status == RUNNER_FAILED &&
                   strstr(script.failure, "unknown step") && strstr(script.failure, "step 1 ()"),
               "an unknown kind fails, with no note");
    static const int32_t kinds[] = {INT32_MIN + RUNNER_BOSS_KIND_FIRST, -1, 11, 16, 44, INT32_MAX};
    for (size_t i = 0; i < sizeof kinds / sizeof kinds[0]; ++i) {
        const RunnerStep boss[] = {{.kind = RUNNER_STEP_BOSS, .arg = kinds[i]}, {.kind = RUNNER_STEP_END}};
        Test_Check(play(boss, &view, 2) == 1 && script.status == RUNNER_FAILED, "a kind that is no boss never comes");
    }
    static char note[2048];
    memset(note, 'n', sizeof note - 1);
    const RunnerStep wordy[] = {{.kind = RUNNER_STEP_MATCH, .note = note}, {.kind = RUNNER_STEP_END}};
    Test_Check(play(wordy, &view, 2) == 1 && script.status == RUNNER_FAILED &&
                   strlen(script.failure) == sizeof script.failure - 1,
               "a long failure is cut and terminated");
}

/** The trace and the visited list stop when full, however many screens go by. */
static void screen_churn(void)
{
    const RunnerStep steps[] = {{.kind = RUNNER_STEP_IDLE, .polls = INT32_MAX}, {.kind = RUNNER_STEP_END}};
    const RunnerScenario scenario = {.steps = steps};
    RunnerPad pads[RUNNER_PADS];
    runner_script_begin(&script, &scenario);
    for (int owner = 0; owner < 1000; ++owner) {
        const RunnerView view = {.owner = owner};
        runner_script_poll(&script, &view, pads);
    }
    Test_Check(script.traced == RUNNER_TRACE_MAX && script.visited_count == RUNNER_VISITED_MAX, "both stop");
    Test_Check(runner_script_visited(&script, 0) && runner_script_visited(&script, RUNNER_VISITED_MAX - 1) &&
                   !runner_script_visited(&script, RUNNER_VISITED_MAX) && !runner_script_visited(&script, -1),
               "the first screens are kept");
    RunnerPad pad;
    runner_combat_pad(0, LONG_MAX, &pad);
    Test_Check(pad.x >= -60 && pad.x <= 60, "the first pad at the last poll");
}

static void percentiles(void)
{
    static uint32_t storage[100000];
    static const size_t sizes[] = {1, 2, 10, 100, 101, 1000, 100000};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        const size_t n = sizes[s];
        RunnerFrames frames;
        runner_frames_init(&frames, storage, n);
        /* Added slowest first: the frame of i + 1 microseconds sorts to place i. */
        for (size_t i = n; i > 0; --i)
            runner_frames_add(&frames, (uint64_t)i * 1000);
        RunnerStats stats;
        Test_Check(runner_stats_compute(&frames, &stats) && stats.frames == n, "computed");
        const size_t p99 = n * 99 / 100 < n ? n * 99 / 100 : n - 1;
        Test_Check(near(stats.p99_ms, (double)(p99 + 1) / 1000.0) && near(stats.max_ms, (double)n / 1000.0), "p99");
        Test_Check(stats.p90_ms <= stats.p95_ms && stats.p95_ms <= stats.p99_ms && stats.p99_ms <= stats.max_ms,
                   "percentiles in order");
        Test_Check(stats.min_fps <= stats.p1_fps && stats.p1_fps <= stats.p5_fps && stats.p5_fps <= stats.p10_fps &&
                       stats.p10_fps <= stats.median_fps && stats.median_fps <= stats.max_fps,
                   "rates in order");
        Test_Check(near(stats.mean_fps, 2e6 / (double)(n + 1)), "the mean rate");
    }
}

static void degenerate_frames(void)
{
    RunnerFrames frames;
    runner_frames_init(&frames, NULL, 0);
    runner_frames_add(&frames, 1000);
    runner_frames_add(&frames, 0);
    RunnerStats stats;
    memset(&stats, 0xFF, sizeof stats);
    Test_Check(frames.dropped == 2 && !runner_stats_compute(&frames, &stats) && stats.frames == 0 &&
                   stats.mean_fps == 0.0 && stats.max_ms == 0.0,
               "no room, no frames, cleared figures");

    uint32_t storage[4];
    runner_frames_init(&frames, storage, 4);
    static const uint64_t intervals[] = {1, 499, 1499, UINT64_C(4294967295000)};
    for (size_t i = 0; i < 4; ++i)
        runner_frames_add(&frames, intervals[i]);
    Test_Check(storage[0] == 1 && storage[1] == 1 && storage[2] == 1 && storage[3] == UINT32_MAX, "rounding");
    Test_Check(runner_stats_compute(&frames, &stats) && isfinite(stats.min_fps) && near(stats.max_fps, 1e6) &&
                   near(stats.seconds, (3.0 + (double)UINT32_MAX) / 1e6),
               "the longest frames sum without wrapping");

    const RunnerFloor zero = {.scenario = "z"};
    const RunnerFloor most = {.scenario = "m", .min_fps = DBL_MAX, .p1_fps = DBL_MAX};
    const RunnerStats none = {0};
    const RunnerStats broken = {.frames = 1, .min_fps = NAN, .p1_fps = NAN};
    Test_Check(runner_floor_met(&zero, &stats) && !runner_floor_met(&zero, &none) && !runner_floor_met(&most, &stats) &&
                   !runner_floor_met(&zero, &broken),
               "a floor needs frames and real figures");
}

/** Reads a scratch stream back from its start and closes it. */
static void take(FILE *f, char *out, size_t size)
{
    Test_Check(fseek(f, 0, SEEK_SET) == 0, "back to the start");
    const size_t got = fread(out, 1, size - 1, f);
    out[got] = '\0';
    Test_Close(f);
}

static void degenerate_series(void)
{
    RunnerSeries series;
    runner_series_init(&series, NULL, 0);
    runner_series_add(&series, 1.0);
    RunnerSeriesStats stats;
    memset(&stats, 0xFF, sizeof stats);
    Test_Check(series.dropped == 1 && !runner_series_compute(&series, &stats) && stats.frames == 0 &&
                   stats.mean_ms == 0.0,
               "no room, no values");
    FILE *f = tmpfile();
    Test_Check(f != NULL, "a scratch stream");
    runner_json_series(f, &series);
    char text[512];
    take(f, text, sizeof text);
    Test_Check(!strcmp(text, "{\"values\": [], \"frames\": 0, \"max_ms\": 0.000, \"p99_ms\": 0.000, \"mean_ms\": 0.000}"),
               "an empty series");

    float storage[4];
    runner_series_init(&series, storage, 4);
    static const double values[] = {-INFINITY, -0.0, DBL_TRUE_MIN, -DBL_MAX};
    for (size_t i = 0; i < 4; ++i)
        runner_series_add(&series, values[i]);
    f = tmpfile();
    Test_Check(f != NULL, "a scratch stream");
    runner_json_series(f, &series);
    take(f, text, sizeof text);
    Test_Check(strstr(text, "[0.000, 0.000, 0.000, 0.000]") && !strstr(text, "nan") && !strstr(text, "inf"),
               "no time is written as zero");

    static float many[100000];
    runner_series_init(&series, many, 100000);
    for (int i = 100000; i > 0; --i)
        runner_series_add(&series, (double)i);
    Test_Check(runner_series_compute(&series, &stats) && stats.frames == 100000 && stats.max_ms == 100000.0 &&
                   stats.p99_ms == 99001.0 && near(stats.mean_ms, 50000.5),
               "a huge series");
}

static void floor_text_edges(void)
{
    RunnerFloor floors[2];
    int bad = -1;
    Test_Check(runner_floors_parse(NULL, floors, 2, &bad) == 0 && runner_floors_parse("", floors, 2, &bad) == 0 &&
                   runner_floors_parse("\n\n# only\n \t\r\n", floors, 2, &bad) == 0 && bad == -1,
               "empty policies");
    Test_Check(runner_floors_parse("a 1 2", floors, 0, &bad) == -1 && bad == 1, "no room");
    Test_Check(runner_floors_parse("a 1 2", floors, -1, NULL) == -1, "negative room, no line output");
    Test_Check(runner_floors_parse("a 37 984\nb 37", floors, 2, &bad) == -1 && bad == 2, "a cut last line");
    Test_Check(runner_floors_parse("a 37 984\nb", floors, 2, &bad) == -1 && bad == 2, "a lone name");

    char row[258];
    memset(row, ' ', sizeof row);
    memcpy(row, "a 1", 3);
    row[254] = '2';
    row[255] = '\0';
    Test_Check(runner_floors_parse(row, floors, 2, &bad) == 1 && floors[0].p1_fps == 2.0, "a row of 255 bytes");
    row[255] = ' ';
    row[256] = '\0';
    Test_Check(runner_floors_parse(row, floors, 2, &bad) == -1 && bad == 1, "a row of 256 bytes");

    Test_Check(!runner_floor_find(floors, 0, "a") && !runner_floor_find(floors, -1, "a"), "nothing to find");
}

/**
 * Runs the runner edge checks.
 *
 * @return 0 when every check passed.
 */
int main(void)
{
    cut_scripts();
    table_and_word_limits();
    extreme_step_counts();
    instant_steps();
    damaged_steps();
    screen_churn();
    percentiles();
    degenerate_frames();
    degenerate_series();
    floor_text_edges();
    return 0;
}
