/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile input and lifecycle churn of the capture, the runner's statistics and script, and the
 * display settings. */
#include "../test_text.h"
#include "client/cl_capture.h"
#include "client/cl_framerate.h"
#include "client/cl_resolution.h"
#include "client/cl_runner_script.h"
#include "client/cl_runner_stats.h"
#include "game/include/PORT/CAPTURE.H"
#include "qcommon/com_badge_seed.h"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

static unsigned stills;
static bool save_answer;
static char still_path[512];

static bool save_still(const char *path) {
    ++stills;
    Test_Text(still_path, sizeof still_path, "%s", path);
    return save_answer;
}

static void capture_refusals(void) {
    char error[256] = "";
    Test_Check(!CL_CaptureOpen(nullptr, error, sizeof error) && strstr(error, "no setup"),
               "no setup");
    Test_Check(!CL_CaptureOpen(nullptr, nullptr, 0), "no setup and no room for the reason");

    static const char *const bad[] = {"1,",   ",1",     "1,1",        "2,1",
                                      "-1",   "+1",     " 1",         "1 ",
                                      "0x10", "108001", "4294967296", "99999999999999999999",
                                      "1;2"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        const CL_CaptureSetup setup = {
            .flyover_ticks = "", .match_ticks = bad[i], .directory = "d", .save = save_still};
        Test_Check(!CL_CaptureOpen(&setup, error, sizeof error) && !CL_CaptureLockstep(), bad[i]);
    }
    const CL_CaptureSetup missing = {.flyover_ticks = nullptr, .match_ticks = ""};
    Test_Check(!CL_CaptureOpen(&missing, error, sizeof error), "a missing list is no list");

    char directory[400];
    memset(directory, 'd', sizeof directory);
    directory[384] = '\0';
    CL_CaptureSetup setup = {
        .flyover_ticks = "0", .match_ticks = "", .directory = directory, .save = save_still};
    Test_Check(!CL_CaptureOpen(&setup, error, sizeof error), "a folder of 384 bytes does not fit");
    setup.directory = "";
    Test_Check(!CL_CaptureOpen(&setup, error, sizeof error), "an empty folder");
    setup.directory = nullptr;
    Test_Check(!CL_CaptureOpen(&setup, error, sizeof error), "no folder");
    setup.directory = "d";
    setup.save = nullptr;
    Test_Check(!CL_CaptureOpen(&setup, error, sizeof error), "no writer");
    setup.save = save_still;
    setup.threaded = true;
    Test_Check(!CL_CaptureOpen(&setup, error, sizeof error) && strstr(error, "r_smp"),
               "a threaded run");

    directory[383] = '\0';
    setup = (CL_CaptureSetup){
        .flyover_ticks = "108000", .match_ticks = "", .directory = directory, .save = save_still};
    Test_Check(CL_CaptureOpen(&setup, error, sizeof error), "the longest folder");
    stills = 0;
    save_answer = true;
    Capture_FrameBuilt(1, 3600.0f, 0, 1);
    CL_CapturePicture();
    Test_Check(stills == 1 && strlen(still_path) == 383 + strlen("/flyover_108000.ppm"),
               "the last tick of the longest folder keeps its whole path");
    Test_Check(CL_CaptureClose(), "every still written");
}

static void capture_hostile_frames(void) {
    char error[128];
    const CL_CaptureSetup setup = {
        .flyover_ticks = "0,1,2", .match_ticks = "0,2", .directory = "d", .save = save_still};
    static const float nowhere[] = {NAN, -NAN, INFINITY, -INFINITY, -1.0f, -FLT_MAX};
    stills = 0;
    save_answer = true;
    Test_Check(CL_CaptureOpen(&setup, error, sizeof error) && Capture_FixedStep() == 1, "open");
    for (size_t i = 0; i < sizeof nowhere / sizeof nowhere[0]; ++i)
        Capture_FrameBuilt(1, nowhere[i], 0, 1);
    CL_CapturePicture();
    Test_Check(stills == 0, "a position that is no time takes no still");
    Capture_FrameBuilt(1, FLT_TRUE_MIN, 0, 1);
    CL_CapturePicture();
    Test_Check(stills == 1 && !strcmp(still_path, "d/flyover_000000.ppm"),
               "a subnormal position is tick 0");
    Capture_FrameBuilt(1, FLT_MAX, 0, 1);
    CL_CapturePicture();
    Test_Check(stills == 1, "a position past the end takes no still");
    Capture_FrameBuilt(0, NAN, 1, 0);
    Capture_FrameBuilt(0, NAN, 1, 1);
    Capture_FrameBuilt(0, NAN, 1, 1);
    CL_CapturePicture();
    Test_Check(stills == 2 && !strcmp(still_path, "d/match_000002.ppm"),
               "the frame with nothing to draw failed");
    Test_Check(!CL_CaptureClose(), "missed and failed stills make the run incomplete");
    Test_Check(!CL_CaptureLockstep() && Capture_FixedStep() == 0, "closed");
    Capture_FrameBuilt(1, 0.0f, 1, 1);
    CL_CapturePicture();
    Test_Check(stills == 2 && CL_CaptureClose(),
               "a closed capture ignores frames and closes again");
}

static void capture_churn(void) {
    char error[128];
    const CL_CaptureSetup setup = {.match_ticks = "0",
                                   .flyover_ticks = "",
                                   .directory = "d",
                                   .badge_seed = UINT32_MAX,
                                   .save = save_still};
    stills = 0;
    for (int i = 0; i < 1000; ++i) {
        save_answer = i % 2 == 0;
        Test_Check(CL_CaptureOpen(&setup, error, sizeof error), "reopen");
        Capture_FrameBuilt(0, 0.0f, 1, 1);
        CL_CapturePicture();
        CL_CapturePicture();
        Test_Check(CL_CaptureClose() == save_answer, "each run owes only its own still");
    }
    Test_Check(stills == 1000, "one still a run");

    Test_Check(CL_CaptureOpen(&setup, error, sizeof error), "seeded");
    uint8_t record[COM_PROFILE_BYTES + 2], clean[sizeof record];
    memset(record, 0xA5, sizeof record);
    memcpy(clean, record, sizeof record);
    Capture_SeedProfile(-1, record);
    Capture_SeedProfile(INT_MIN, record);
    Capture_SeedProfile(0, nullptr);
    Test_Check(!memcmp(record, clean, sizeof record), "no slot and no record write nothing");
    Capture_SeedProfile(36, record + 1);
    Test_Check(record[0] == 0xA5 && record[sizeof record - 1] == 0xA5,
               "the record stays inside its bytes");
    Test_Check(memcmp(record, clean, sizeof record) != 0, "a seeded record changes");
    Test_Check(!CL_CaptureClose(), "a still never reached leaves the run incomplete");
    memcpy(record, clean, sizeof record);
    Capture_SeedProfile(0, record);
    Test_Check(!memcmp(record, clean, sizeof record), "a closed capture seeds nothing");
}

static void frame_statistics(void) {
    uint32_t us[4];
    RunnerFrames frames;
    RunnerStats stats;
    runner_frames_init(&frames, nullptr, 0);
    runner_frames_add(&frames, 1);
    Test_Check(frames.dropped == 1 && !runner_stats_compute(&frames, &stats) && stats.frames == 0,
               "a buffer of nothing drops everything");

    for (int i = 0; i < 1000; ++i) {
        runner_frames_init(&frames, us, sizeof us / sizeof us[0]);
        runner_frames_add(&frames, 0);
        runner_frames_add(&frames, 499);
        runner_frames_add(&frames, UINT64_MAX);
        runner_frames_add(&frames, 27027027); /* 37 Hz */
        runner_frames_add(&frames, 1016260);  /* 984 Hz */
        Test_Check(frames.count == 4 && frames.dropped == 1, "reset clears the drops");
    }
    Test_Check(us[0] == 1 && us[1] == 1 && us[2] == UINT32_MAX && us[3] == 27027,
               "clamped to 1 and the top");
    Test_Check(runner_stats_compute(&frames, &stats) && isfinite(stats.mean_fps) &&
                   stats.max_fps == 1e6 && stats.min_fps > 0.0 &&
                   stats.max_ms == (double)UINT32_MAX / 1000.0,
               "the extremes stay finite");

    float ms[5];
    RunnerSeries series;
    RunnerSeriesStats summary;
    runner_series_init(&series, ms, sizeof ms / sizeof ms[0]);
    Test_Check(!runner_series_compute(&series, &summary) && summary.frames == 0, "an empty series");
    runner_series_add(&series, NAN);
    runner_series_add(&series, -INFINITY);
    runner_series_add(&series, -0.0);
    runner_series_add(&series, DBL_MIN / 2.0);
    runner_series_add(&series, DBL_MAX);
    runner_series_add(&series, 1.0);
    Test_Check(series.dropped == 1 && runner_series_compute(&series, &summary), "five of six kept");
    Test_Check(summary.max_ms == (double)FLT_MAX && isfinite(summary.mean_ms) && ms[0] == 0.0f,
               "no value leaves the report without a number");
}

static void floor_policy(void) {
    RunnerFloor floors[2];
    int bad = 0;
    Test_Check(runner_floors_parse(nullptr, floors, 2, &bad) == 0, "no text");
    Test_Check(runner_floors_parse("\n\n# only\n", floors, 0, &bad) == 0,
               "no room needed for no rows");
    static const char *const refused[] = {
        "a",     "a 1",     "a 1 ",   "a nan 1",       "a 1 inf",      "a -1 1",
        "a 2 1", "a 1 2 3", "a 1 2x", "a 1e999 1e999", "a 1 2\na 1 2", "a 1 2\nb 1 2\nc 1 2"};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i)
        Test_Check(runner_floors_parse(refused[i], floors, 2, &bad) == -1 && bad >= 1, refused[i]);
    Test_Check(runner_floors_parse("a 1", floors, 2, nullptr) == -1, "the line number is optional");

    char row[400];
    memset(row, 'i', sizeof row);
    memcpy(row + 63, " 1 2", 5);
    Test_Check(runner_floors_parse(row, floors, 2, &bad) == 1 && strlen(floors[0].scenario) == 63,
               "the longest id");
    memset(row, 'i', sizeof row);
    memcpy(row + 64, " 1 2", 5);
    Test_Check(runner_floors_parse(row, floors, 2, &bad) == -1, "one byte past the id");
    memset(row, 'i', sizeof row);
    row[sizeof row - 1] = '\0';
    Test_Check(runner_floors_parse(row, floors, 2, &bad) == -1 && bad == 1,
               "a row past the line buffer");
    row[0] = '#';
    Test_Check(runner_floors_parse(row, floors, 2, &bad) == 0, "a long comment is a comment");
}

static void script_text(void) {
    RunnerStep steps[4];
    int bad = -7;
    Test_Check(runner_steps_parse("start", nullptr, 4, &bad) == -1 && bad == 0, "no steps to fill");
    Test_Check(runner_steps_parse("start", steps, INT_MIN, nullptr) == -1, "a negative room");
    Test_Check(runner_steps_parse("start", steps, 1, &bad) == -1, "no room past the end step");
    Test_Check(runner_steps_parse(nullptr, steps, 4, &bad) == 0 && steps[0].kind == RUNNER_STEP_END,
               "no text");
    Test_Check(runner_steps_parse(" \t\n ", steps, 4, &bad) == 0, "blanks only");
    static const char *const refused[] = {"=",
                                          "press=",
                                          "press=+",
                                          "press=A+",
                                          "press=a",
                                          "press=A@0",
                                          "press=A@10",
                                          "press=A@-1",
                                          "press=A@",
                                          "stick=",
                                          "stick=1",
                                          "stick=1,",
                                          "stick=1,1:",
                                          "stick=1,1:0",
                                          "stick=128,0:1",
                                          "stick=0,-129:1",
                                          "idle=0",
                                          "idle=-2147483648",
                                          "idle=2147483648",
                                          "level=36",
                                          "level=-1",
                                          "boss=11",
                                          "boss=16",
                                          "bots=17",
                                          "match=2",
                                          "combat= 1",
                                          "measure=+1",
                                          "start=1",
                                          "owner",
                                          "aaaaaaaaaaaaaaaa=1"};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i)
        Test_Check(runner_steps_parse(refused[i], steps, 4, &bad) == -1 && bad == 0, refused[i]);
    char word[80];
    memset(word, 'x', sizeof word - 1);
    word[sizeof word - 1] = '\0';
    Test_Check(runner_steps_parse(word, steps, 4, &bad) == -1, "a word past the word buffer");
    Test_Check(runner_steps_parse("start idle=2147483647 bad", steps, 4, &bad) == -1 && bad == 2,
               "the bad word");
    Test_Check(runner_steps_parse("stick=-128,127:2147483647", steps, 4, &bad) == 1 &&
                   steps[0].polls == INT32_MAX && steps[1].kind == RUNNER_STEP_END,
               "the ends of the stick");
}

static void script_play(void) {
    RunnerStep steps[8];
    Test_Check(runner_steps_parse("stick=-128,127:1 press=A+CR@F same", steps, 8, nullptr) == 3,
               "parse");
    const RunnerScenario scenario = {.id = "edges", .steps = steps};
    RunnerScript script;
    RunnerPad pads[RUNNER_PADS];
    const RunnerView view = {.owner = INT_MAX, .screen_w = 20000, .screen_h = 10984};
    for (int round = 0; round < 100; ++round) {
        runner_script_begin(&script, &scenario);
        Test_Check(script.poll == 0 && script.traced == 0 && script.status == RUNNER_RUNNING,
                   "begin resets");
        runner_script_poll(&script, &view, pads);
        Test_Check(pads[0].x == -128 && pads[0].y == 127 && pads[1].x == 0,
                   "the stick holds its ends");
    }
    for (int i = 0; i < 1000 && script.status == RUNNER_RUNNING; ++i)
        runner_script_poll(&script, &view, pads);
    Test_Check(script.status == RUNNER_FAILED && strstr(script.failure, "not the marked 0x0"),
               "a screen never marked is not the screen");
    Test_Check(runner_script_visited(&script, INT_MAX) && !runner_script_visited(&script, INT_MIN),
               "visited");

    /* Owners that change on every poll fill the trace and the visited list and go no further. */
    runner_steps_parse("idle=2147483647", steps, 8, nullptr);
    runner_script_begin(&script, &scenario);
    for (int i = 0; i < 2 * RUNNER_TRACE_MAX; ++i) {
        const RunnerView each = {.owner = i};
        runner_script_poll(&script, &each, pads);
    }
    Test_Check(script.traced == RUNNER_TRACE_MAX && script.visited_count == RUNNER_VISITED_MAX,
               "both stay full");

    RunnerPad pad = {.buttons = 1, .x = 1, .y = 1};
    runner_combat_pad(-1, 5, &pad);
    Test_Check(!pad.buttons && !pad.x && !pad.y, "no such pad");
    runner_combat_pad(RUNNER_PADS, 5, &pad);
    runner_combat_pad(INT_MAX, 5, &pad);
    runner_combat_pad(0, LONG_MIN, &pad);
    Test_Check(!pad.buttons && !pad.x && !pad.y, "no such poll");
    const long end = (long)(LONG_MAX > INT_MAX ? INT_MAX + 500LL : INT_MAX);
    for (long poll = INT_MAX - 500L; poll < end; ++poll) {
        runner_combat_pad(RUNNER_PADS - 1, poll, &pad);
        Test_Check(pad.x >= -60 && pad.x <= 60 && !((unsigned)pad.buttons & (unsigned)RUNNER_START),
                   "combat past INT_MAX");
    }
}

typedef struct {
    int calls;
    int effective;
    bool answer, fill;
} Display;

static bool apply_rate(void *context, int requested, int *effective, char *error, size_t capacity) {
    Display *display = context;
    ++display->calls;
    *effective = display->effective == INT_MAX ? requested : display->effective;
    if (display->fill)
        memset(error, 'e', capacity); /* a refusal that leaves no terminator */
    return display->answer;
}

static bool save_rate(void *context, MoTechConfig *config, char *error, size_t capacity) {
    (void)context, (void)config, (void)error, (void)capacity;
    return true;
}

static void framerate_hostile(void) {
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    Display display = {.effective = INT_MAX, .answer = false, .fill = true};
    CL_FramerateSettings settings;
    const int bad = INT_MIN;
    Test_Check(
        !CL_FramerateInit(nullptr, engine, 0, nullptr, apply_rate, save_rate, &display) &&
            !CL_FramerateInit(&settings, nullptr, 0, nullptr, apply_rate, save_rate, &display) &&
            !CL_FramerateInit(&settings, engine, INT_MAX, nullptr, apply_rate, save_rate,
                              &display) &&
            !CL_FramerateInit(&settings, engine, 0, &bad, apply_rate, save_rate, &display),
        "init refuses");
    Test_Check(CL_FramerateInit(&settings, engine, 0, nullptr, apply_rate, save_rate, &display),
               "init");
    Test_Check(CL_FramerateApply(&settings, &bad) == CL_FPS_INVALID && display.calls == 0,
               "an unlock out of range");
    const int on = 1;
    Test_Check(CL_FramerateApply(&settings, &on) == CL_FPS_APPLY_FAILED &&
                   strlen(settings.error) == sizeof settings.error - 1,
               "an unterminated reason is cut inside its buffer");
    display = (Display){.effective = -1, .answer = true};
    Test_Check(CL_FramerateApply(&settings, &on) == CL_FPS_ROLLBACK_FAILED &&
                   !settings.effective_known,
               "a display that reads back nonsense twice is unknown");
    Test_Check(CL_FramerateApply(&settings, &on) == CL_FPS_ROLLBACK_FAILED && display.calls == 2,
               "and is not asked again");

    const CL_Presentation top = {.cap_policy = CL_CAP_FIXED, .cap_hz = UINT32_MAX};
    const CL_Presentation unknown = {.cap_policy = INT_MIN};
    const CL_Presentation most = {.cap_policy = CL_CAP_FIXED, .cap_hz = CL_CAP_HZ_MAX};
    char value[CL_FRAMERATE_VALUE] = "x";
    Test_Check(!CL_FramerateFormatCap(&top, value, sizeof value) && !value[0],
               "a rate past the top");
    Test_Check(!CL_FramerateFormatCap(&unknown, value, sizeof value), "an unknown policy");
    Test_Check(!CL_FramerateFormatCap(&most, value, 6) && !value[0], "one byte short");
    Test_Check(CL_FramerateFormatCap(&most, value, 7) && !strcmp(value, "100000"), "just enough");
    Test_Check(!CL_FramerateFormatCap(&most, value, 0) &&
                   !CL_FramerateFormatCap(&most, nullptr, 7) &&
                   !CL_FramerateFormatCap(nullptr, value, 7),
               "no room and no presentation");
    motech_engine_destroy(engine);
}

static int resolution_calls;

static bool apply_resolution(void *context, const CL_Resolution *requested,
                             CL_Resolution *effective, char *error, size_t capacity) {
    (void)context, (void)requested, (void)effective;
    ++resolution_calls;
    memset(error, 'e', capacity);
    return false;
}

static void resolution_hostile(void) {
    Test_Check(CL_ResolutionValidate("r_windowWidth", "1") &&
                   CL_ResolutionValidate("r_windowWidth", "20000") &&
                   CL_ResolutionValidate("r_windowHeight", "2147483647"),
               "sizes to the top");
    static const char *const bad[] = {"",    "0",   "-1",      "2147483648", "99999999999999999999",
                                      "1e3", "nan", "419x1999"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!CL_ResolutionValidate("r_windowWidth", bad[i]), bad[i]);
    Test_Check(!CL_ResolutionValidate("r_windowWidth", nullptr) &&
                   !CL_ResolutionValidate(nullptr, "1") && CL_ResolutionValidate("other", nullptr),
               "missing text");
    Test_Check(!CL_ResolutionValidate("r_fullscreen", "3") &&
                   !CL_ResolutionValidate(CL_ASPECT_RATIO, "5"),
               "one past each mode");

    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    CL_ResolutionSettings settings;
    Test_Check(!CL_ResolutionInit(nullptr, engine, apply_resolution, nullptr) &&
                   !CL_ResolutionInit(&settings, nullptr, apply_resolution, nullptr) &&
                   !CL_ResolutionInit(&settings, engine, nullptr, nullptr),
               "init refuses");
    Test_Check(CL_ResolutionInit(&settings, engine, apply_resolution, nullptr), "init");
    Test_Check(!CL_ResolutionApply(&settings, nullptr) && resolution_calls == 0,
               "nothing confirmed yet");
    Test_Check(!CL_ResolutionConfirm(&settings, nullptr), "no display to confirm");
    const CL_Resolution odd = {1337, 777, CL_WIN_WINDOWED, CL_ASPECT_AUTO};
    Test_Check(CL_ResolutionConfirm(&settings, &odd), "an odd size");
    CL_Resolution hostile = odd;
    hostile.width = INT_MIN;
    Test_Check(!CL_ResolutionApply(&settings, &hostile) && resolution_calls == 0,
               "a negative width");
    hostile = odd;
    hostile.aspect_ratio = INT_MAX;
    Test_Check(!CL_ResolutionApply(&settings, &hostile) && resolution_calls == 0,
               "an aspect ratio past the top");
    const CL_Resolution tall = {419, 1999, CL_WIN_WINDOWED, CL_ASPECT_MAX};
    Test_Check(!CL_ResolutionApply(&settings, &tall) && resolution_calls == 1 &&
                   strlen(settings.error) == sizeof settings.error - 1 &&
                   settings.working.width == 1337,
               "a refusal keeps the working display");
    motech_engine_destroy(engine);
}

int main(void) {
    capture_refusals();
    capture_hostile_frames();
    capture_churn();
    frame_statistics();
    floor_policy();
    script_text();
    script_play();
    framerate_hostile();
    resolution_hostile();
    return 0;
}
