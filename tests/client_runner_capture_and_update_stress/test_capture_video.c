/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Stress of the still capture, the display settings and the runner frame statistics: odd tick
 * rates, NaN and infinite camera positions, hostile tick lists and folders, odd window sizes, open
 * and close churn and extreme frame times. */
#include "client/cl_capture.h"
#include "client/cl_framerate.h"
#include "client/cl_resolution.h"
#include "client/cl_runner_stats.h"
#include "game/include/PORT/CAPTURE.H"
#include "qcommon/com_badge_seed.h"
#include "test_check.h"
#include "../test_text.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static unsigned stills;
static bool refuse_save;
static char last_path[512];

static bool save_still(const char *path) {
    Test_Text(last_path, sizeof last_path, "%s", path);
    ++stills;
    return !refuse_save;
}

static bool open_capture(const char *flyover, const char *match, const char *directory) {
    const CL_CaptureSetup setup = {
        .flyover_ticks = flyover, .match_ticks = match, .directory = directory, .save = save_still};
    char error[160];
    return CL_CaptureOpen(&setup, error, sizeof error);
}

static void tick_rates(void) {
    static const int rates[] = {1, 37, 60, 984};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        stills = 0;
        /* A camera that moves less than a tick a picture reaches every tick. At 1 Hz it reaches
         * every thirtieth. */
        const char *list = rates[r] == 1 ? "0,30,60" : "0,1,2,29,30,60";
        Test_Check(open_capture(list, "", "shots"), "open");
        Test_Check(CL_CaptureLockstep() && Capture_FixedStep() == 1, "lockstep");
        for (int frame = 0; frame <= 3 * rates[r]; ++frame) {
            Capture_FrameBuilt(1, (float)frame / (float)rates[r], 0, 1);
            CL_CapturePicture();
        }
        Test_Check(CL_CaptureClose(), "every still written");
        Test_Check(stills == (rates[r] == 1 ? 3U : 6U), "each tick once");
        Test_Check(strcmp(last_path, "shots/flyover_000060.ppm") == 0, "the name");
    }
}

static void hostile_positions(void) {
    static const float positions[] = {NAN,     -NAN,   INFINITY, -INFINITY, -FLT_MAX, -1.0F,
                                      FLT_MAX, 1.0e9F, 3600.04F, 3601.0F,   -0.0166F, FLT_MIN};
    stills = 0;
    Test_Check(open_capture("0,108000", "", "shots"), "open");
    for (size_t i = 0; i < sizeof positions / sizeof positions[0]; ++i) {
        Capture_FrameBuilt(1, positions[i], 0, 1);
        CL_CapturePicture();
    }
    Test_Check(!CL_CaptureClose(), "a jump past the list misses stills");
    Test_Check(stills <= 2, "no still twice");
}

static void failures(void) {
    Test_Check(open_capture("", "0,1,2", "shots"), "open");
    Capture_FrameBuilt(0, NAN, 1, 0); /* nothing drawn */
    Capture_FrameBuilt(0, NAN, 1, 1); /* asked, then no picture before the next */
    Capture_FrameBuilt(0, NAN, 1, 1);
    refuse_save = true;
    CL_CapturePicture();
    refuse_save = false;
    Test_Check(!CL_CaptureClose(), "three failed stills");
    Test_Check(CL_CaptureClose(), "a second close has nothing to report");
    CL_CapturePicture();
    Capture_FrameBuilt(1, 0.0F, 1, 1);
    Test_Check(!CL_CaptureLockstep(), "calls after close do nothing");
}

static void setups(void) {
    static const char *const bad[] = {
        ",",  "1,", ",1",     "1,,2", "2,1", "1,1",  "-1",         "+1",
        " 1", "1 ", "108001", "nan",  "1.5", "0x10", "4294967296", "99999999999999999999"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        Test_Check(!open_capture(bad[i], "", "shots"), "a bad flyover list");
        Test_Check(!open_capture("", bad[i], "shots") && !CL_CaptureLockstep(), "a bad match list");
    }
    char list[1024];
    size_t used = 0;
    for (int i = 0; i < 65; ++i) {
        const int made = snprintf(list + used, sizeof list - used, "%s%d", i ? "," : "", i);
        Test_Check(made > 0, "list");
        used += (size_t)made;
        Test_Check(open_capture(list, "", "d") == (i < 64), "at most 64 stills");
    }
    char folder[400];
    memset(folder, 'd', sizeof folder);
    folder[383] = 0;
    stills = 0;
    Test_Check(open_capture("", "108000", folder), "the longest folder");
    for (int i = 0; i <= 108000; ++i)
        Capture_FrameBuilt(0, 0.0F, 1, 1);
    CL_CapturePicture();
    Test_Check(stills == 1 && strlen(last_path) == 383 + strlen("/match_108000.ppm"), "whole path");
    Test_Check(CL_CaptureClose(), "complete");
    folder[383] = 'd';
    folder[384] = 0;
    Test_Check(!open_capture("1", "", folder) && !open_capture("1", "", "") &&
                   !open_capture("1", "", NULL) && !open_capture(NULL, "", "d") &&
                   !open_capture("", NULL, "d"),
               "a folder or list that cannot be kept");
    char error[2];
    Test_Check(!CL_CaptureOpen(NULL, error, sizeof error) && strlen(error) == 1 &&
                   !CL_CaptureOpen(NULL, NULL, 0),
               "no setup");
    for (int i = 0; i < 2000; ++i) {
        Test_Check(open_capture(i % 2 ? "0" : "", i % 3 ? "" : "0", "d"), "churn");
        if (i % 5)
            Capture_FrameBuilt(i % 2, 0.0F, i % 3 == 0, 1);
        (void)CL_CaptureClose();
    }
}

static void badges(void) {
    uint8_t record[COM_PROFILE_BYTES + 1], before[sizeof record];
    memset(record, 0x5A, sizeof record);
    memcpy(before, record, sizeof record);
    const CL_CaptureSetup setup = {
        .flyover_ticks = "", .match_ticks = "", .badge_seed = UINT32_MAX};
    char error[8];
    Test_Check(CL_CaptureOpen(&setup, error, sizeof error), "a seed alone");
    Capture_SeedProfile(-1, record);
    Capture_SeedProfile(INT_MIN, record);
    Capture_SeedProfile(0, NULL);
    Test_Check(memcmp(record, before, sizeof record) == 0, "no player, no write");
    Capture_SeedProfile(3, record);
    Test_Check(memcmp(record, before, sizeof record) != 0 && record[COM_PROFILE_BYTES] == 0x5A,
               "inside the record");
    Test_Check(CL_CaptureClose(), "close");
    memcpy(record, before, sizeof record);
    Capture_SeedProfile(0, record);
    Test_Check(memcmp(record, before, sizeof record) == 0, "closed seeds nothing");
}

typedef struct {
    unsigned applies, writes;
} Window;

static bool apply_window(void *context, const CL_Resolution *requested, CL_Resolution *effective,
                         char *error, size_t capacity) {
    (void)error;
    (void)capacity;
    ++((Window *)context)->applies;
    *effective = *requested;
    return true;
}

static int write_config(void *user, const char *path, const char *text, size_t size) {
    (void)path;
    (void)text;
    (void)size;
    ++((Window *)user)->writes;
    return 0;
}

static void quiet(void *user, const char *text) {
    (void)user;
    (void)text;
}

/* Odd window sizes go through the cvars and back, with an engine made and destroyed for each. */
static void window_sizes(void) {
    static const int sizes[][2] = {{1, 1},         {1337, 777},  {419, 1999},
                                   {20000, 10984}, {INT_MAX, 1}, {1, INT_MAX}};
    static const int bad[] = {INT_MIN, -1, 0};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        Window window = {0};
        CL_ResolutionSettings settings;
        MoTechEngine *engine = motech_engine_create(NULL);
        Test_Check(engine != NULL, "engine");
        motech_console_set_output(motech_engine_console(engine), quiet, NULL);
        motech_config_set_writer(motech_engine_config(engine), write_config, &window);
        Test_Check(CL_ResolutionInit(&settings, engine, apply_window, &window), "init");
        const CL_Resolution start = {640, 480, CL_WIN_WINDOWED, 100, CL_ASPECT_AUTO};
        CL_Resolution next = {sizes[i][0], sizes[i][1], CL_WIN_WINDOWED, 1, CL_ASPECT_21_9};
        Test_Check(!CL_ResolutionApply(&settings, &next) && window.applies == 0, "unconfirmed");
        Test_Check(CL_ResolutionConfirm(&settings, &start), "confirm");
        CL_Resolution read;
        Test_Check(CL_ResolutionApply(&settings, &next) && CL_ResolutionRead(&settings, &read) &&
                       read.width == next.width && read.height == next.height && window.writes == 1,
                   "applied and archived");
        for (size_t b = 0; b < sizeof bad / sizeof bad[0]; ++b) {
            CL_Resolution hostile = next;
            hostile.width = bad[b];
            Test_Check(!CL_ResolutionApply(&settings, &hostile), "a bad width");
            hostile = next;
            hostile.height = bad[b];
            Test_Check(!CL_ResolutionApply(&settings, &hostile), "a bad height");
        }
        Test_Check(window.applies == 1 && CL_ResolutionRead(&settings, &read) &&
                       read.width == next.width,
                   "refusals change nothing");
        Test_Check(!CL_ResolutionConfirm(&settings, NULL) && !CL_ResolutionApply(&settings, &start),
                   "an unknown display refuses");
        motech_engine_destroy(engine);
    }
    static const char *const names[] = {"r_windowWidth", "r_windowHeight", "r_fullscreen",
                                        "r_renderScale", CL_ASPECT_RATIO};
    static const char *const text[] = {"",    "-1",  "+1",  " 1",         "1 ",
                                       "nan", "inf", "1e3", "2147483648", "99999999999999999999"};
    for (size_t n = 0; n < sizeof names / sizeof names[0]; ++n)
        for (size_t t = 0; t < sizeof text / sizeof text[0]; ++t)
            Test_Check(!CL_ResolutionValidate(names[n], text[t]), "a bad display value");
    Test_Check(!CL_ResolutionValidate(NULL, "1") && !CL_ResolutionValidate("r_windowWidth", NULL) &&
                   !CL_ResolutionInit(NULL, NULL, NULL, NULL),
               "missing arguments");
}

static void frame_caps(void) {
    static const uint32_t rates[] = {0, 1, 2, 37, 60, 984, 100000, 100001, UINT32_MAX};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; ++i) {
        const CL_Presentation presentation = {.cap_policy = CL_CAP_FIXED, .cap_hz = rates[i]};
        const bool valid = rates[i] >= CL_CAP_HZ_MIN && rates[i] <= CL_CAP_HZ_MAX;
        for (size_t capacity = 1; capacity <= CL_FRAMERATE_VALUE; ++capacity) {
            char *value = malloc(capacity);
            Test_Check(value != NULL, "memory");
            const bool made = CL_FramerateFormatCap(&presentation, value, capacity);
            Test_Check(made ? valid && strtoul(value, NULL, 10) == rates[i] : value[0] == 0,
                       "whole rate or nothing");
            free(value);
        }
    }
    const CL_Presentation unknown[] = {{.cap_policy = INT_MIN}, {.cap_policy = INT_MAX}};
    char value[CL_FRAMERATE_VALUE];
    Test_Check(!CL_FramerateFormatCap(&unknown[0], value, sizeof value) &&
                   !CL_FramerateFormatCap(&unknown[1], value, sizeof value),
               "an unknown policy");
}

static void frame_statistics(void) {
    uint32_t storage[4];
    RunnerFrames frames;
    RunnerStats stats;
    runner_frames_init(&frames, storage, 4);
    Test_Check(!runner_stats_compute(&frames, &stats) && stats.frames == 0, "no frames");
    runner_frames_add(&frames, 0);
    runner_frames_add(&frames, UINT64_MAX);
    runner_frames_add(&frames, 1000000000ULL / 984);
    runner_frames_add(&frames, 1000000000ULL);
    runner_frames_add(&frames, 1);
    Test_Check(frames.count == 4 && frames.dropped == 1 && runner_stats_compute(&frames, &stats),
               "a full buffer drops");
    Test_Check(isfinite(stats.max_fps) && isfinite(stats.min_fps) && stats.min_fps > 0.0 &&
                   stats.max_fps <= 1.0e6,
               "finite rates");

    float times[8];
    RunnerSeries series;
    RunnerSeriesStats summary;
    runner_series_init(&series, times, 8);
    Test_Check(!runner_series_compute(&series, &summary), "no values");
    static const double values[] = {NAN,     INFINITY, -INFINITY, -1.0, DBL_MAX,
                                    DBL_MIN, 16.6,     0.0,       1.0};
    for (size_t i = 0; i < sizeof values / sizeof values[0]; ++i)
        runner_series_add(&series, values[i]);
    Test_Check(series.dropped == 1 && runner_series_compute(&series, &summary) &&
                   summary.frames == 8 && isfinite(summary.mean_ms) && isfinite(summary.max_ms),
               "no value is not finite");
    runner_series_init(&series, NULL, 0);
    runner_series_add(&series, 1.0);
    Test_Check(series.dropped == 1 && !runner_series_compute(&series, &summary), "no room at all");
}

static void floor_policy(void) {
    static const char *const bad[] = {"a",         "a 1",           "a nan 1",     "a 1 nan",
                                      "a inf inf", "a -1 1",        "a 2 1",       "a 1 2 3",
                                      "a 1x 2",    "a 1e999 1e999", "a 1 2\na 1 2"};
    RunnerFloor floors[4];
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        int line = 0;
        Test_Check(runner_floors_parse(bad[i], floors, 4, &line) == -1 && line >= 1, "a bad floor");
    }
    char text[2000];
    memset(text, 'x', sizeof text - 1);
    text[sizeof text - 1] = 0;
    Test_Check(runner_floors_parse(text, floors, 4, NULL) == -1, "an overlong row");
    text[0] = '#';
    Test_Check(runner_floors_parse(text, floors, 4, NULL) == 0, "an overlong comment");
    Test_Check(runner_floors_parse(NULL, floors, 4, NULL) == 0 &&
                   runner_floors_parse("\n\r\n \t\n#", floors, 4, NULL) == 0 &&
                   runner_floors_parse("a 1 2", floors, 0, NULL) == -1 &&
                   runner_floors_parse("a 1 2", floors, INT_MIN, NULL) == -1,
               "empty text and no room");
    Test_Check(runner_floors_parse("a 37 60\r\nb 984 984", floors, 4, NULL) == 2 &&
                   runner_floor_find(floors, 2, "b") == &floors[1] &&
                   runner_floor_find(floors, INT_MIN, "a") == NULL,
               "two floors");
}

int main(void) {
    tick_rates();
    hostile_positions();
    failures();
    setups();
    badges();
    window_sizes();
    frame_caps();
    frame_statistics();
    floor_policy();
    return 0;
}
