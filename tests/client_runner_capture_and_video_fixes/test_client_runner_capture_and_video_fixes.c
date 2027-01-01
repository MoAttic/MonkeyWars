/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the scenario runner, the still capture and the display settings: combat pads at
 * poll counts near the top of their range, hostile script words, out of range indices, figures with
 * no samples, and odd sizes and rates. */
#include "client/cl_capture.h"
#include "client/cl_framerate.h"
#include "client/cl_resolution.h"
#include "client/cl_runner_match.h"
#include "client/cl_runner_script.h"
#include "client/cl_runner_stats.h"
#include "game/include/PORT/CAPTURE.H"
#include "qcommon/com_format.h"
#include "test_check.h"
#include <limits.h>
#include <math.h>
#include <string.h>

/* The polls after which one pad's combat repeats: every phase length of its stick and buttons
 * divides it. */
static const long combat_cycle[RUNNER_PADS] = {198000, 858000, 3894000, 66000, 4818000, 132000, 1914000, 3102000};

/** A poll count near LONG_MAX plays the same pad as the same place in the cycle near 0. */
static void combat_at_the_last_polls(void) {
    for (int pad = 0; pad < RUNNER_PADS; ++pad) {
        for (long back = 0; back < 256; ++back) {
            const long poll = LONG_MAX - back;
            RunnerPad far_pad, near_pad;
            runner_combat_pad(pad, poll, &far_pad);
            runner_combat_pad(pad, poll % combat_cycle[pad], &near_pad);
            Test_Check(far_pad.x >= -60 && far_pad.x <= 60, "the stick stays in its turn range");
            Test_Check(far_pad.x == near_pad.x && far_pad.y == near_pad.y &&
                           far_pad.buttons == near_pad.buttons,
                       "the last polls play the same combat");
        }
    }
    RunnerPad out = {.buttons = 1, .x = 1, .y = 1};
    runner_combat_pad(RUNNER_PADS, 0, &out);
    Test_Check(!out.buttons && !out.x && !out.y, "no pad past the last");
    runner_combat_pad(INT_MIN, LONG_MAX, &out);
    runner_combat_pad(0, LONG_MIN, &out);
    Test_Check(!out.buttons && !out.x && !out.y, "no combat before the first poll");

    static const RunnerStep steps[] = {{RUNNER_STEP_COMBAT, 0xFF, 0, 0, 10, "combat"},
                                       {RUNNER_STEP_END, 0, 0, 0, 0, "end"}};
    const RunnerScenario scenario = {.id = "late", .steps = steps};
    static RunnerScript script;
    runner_script_begin(&script, &scenario);
    script.poll = LONG_MAX - 2;
    const RunnerView view = {.owner = RUNNER_OWNER_NONE, .match = 1};
    RunnerPad pads[RUNNER_PADS];
    runner_script_poll(&script, &view, pads);
    for (int pad = 0; pad < RUNNER_PADS; ++pad)
        Test_Check(pads[pad].x >= -60 && pads[pad].x <= 60 &&
                       (pads[pad].y == 70 || pads[pad].y == -50),
                   "a late script still plays combat");
}

/** Words that are no step are refused by their index, and nothing past the table is written. */
static void hostile_words(void) {
    static const char *const refused[] = {
        "press=",
        "press=A+",
        "press=+A",
        "press=A@0",
        "press=A@100",
        "press=A@-1",
        "stick=128,0:1",
        "stick=0,-129:1",
        "stick=0,0:0",
        "stick=0,0",
        "idle=0",
        "idle=-1",
        "idle=2147483648",
        "owner=99999999999999999999",
        "owner=-",
        "owner= 1",
        "level=36",
        "level=-1",
        "boss=11",
        "boss=16",
        "bots=65",
        "match=2",
        "abcdefghijklmnop=1",
        "idle=00000000000000000000000000000000000000000000000000000000000000001",
    };
    RunnerStep steps[3];
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i) {
        char text[128];
        Com_Text(text, sizeof text, "start %s", refused[i]);
        int bad = -1;
        Test_Check(runner_steps_parse(text, steps, 3, &bad) == -1 && bad == 1, refused[i]);
    }
    int bad = -1;
    Test_Check(runner_steps_parse("start start start", steps, 3, &bad) == -1 && bad == 2,
               "no room for the end");
    Test_Check(runner_steps_parse(NULL, steps, 1, &bad) == 0 && steps[0].kind == RUNNER_STEP_END,
               "no words");
    Test_Check(runner_steps_parse("start", steps, 0, &bad) == -1, "no table");
    Test_Check(runner_steps_parse(" \n\tstick=-128,127:2147483647 ", steps, 3, &bad) == 1 &&
                   steps[0].polls == INT32_MAX,
               "the ends of the stick and the longest hold");
}

/** Indices outside the catalog answer nothing. */
static void catalog_indices(void) {
    Test_Check(!runner_scenario(runner_scenario_count()) && !runner_scenario(SIZE_MAX),
               "no scenario past the last");
    Test_Check(!runner_scenario_find(NULL) && !runner_scenario_find(""), "no such scenario");
    Test_Check(!runner_demo(runner_demo_count()) && runner_demo_level(-1) == -1 &&
                   runner_demo_level(INT_MAX) == -1 && runner_demo_character(INT_MIN) == -1,
               "no such demo");
    Test_Check(!runner_level_name(-1) && !runner_level_name(RUNNER_LEVELS) &&
                   !runner_weapon_name(INT_MAX) && !runner_weapon_needs(-1) &&
                   !runner_weapon_needs(RUNNER_WEAPONS),
               "no such level or weapon");
    RunnerMatch match = {.level = 3};
    Test_Check(!runner_seed_apply(&match, RUNNER_SEED_KINDS, "1", NULL, 0) &&
                   !runner_seed_apply(&match, RUNNER_SEED_ARENA, "99999999999999999999", NULL, 0) &&
                   !runner_seed_apply(&match, RUNNER_SEED_LOADOUTS,
                                      "1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1", NULL, 0) &&
                   match.level == 3,
               "a refused seed changes nothing");
    Test_Check(!Runner_TakeConsoleMatch(RUNNER_OWNER_MAIN_MENU, &match) &&
                   !Runner_TakeConsoleRoundEnd(),
               "nothing was asked");
}

/** No samples, the longest intervals and a floor table of no room. */
static void figures(void) {
    RunnerFrames frames;
    runner_frames_init(&frames, NULL, 0);
    runner_frames_add(&frames, UINT64_MAX);
    RunnerStats stats;
    Test_Check(!runner_stats_compute(&frames, &stats) && frames.dropped == 1 &&
                   stats.mean_fps == 0.0,
               "no room");
    RunnerSeries series;
    runner_series_init(&series, NULL, 0);
    runner_series_add(&series, (double)NAN);
    RunnerSeriesStats timed;
    Test_Check(!runner_series_compute(&series, &timed) && timed.mean_ms == 0.0, "no series");
    uint32_t storage[1];
    runner_frames_init(&frames, storage, 1);
    runner_frames_add(&frames, UINT64_MAX);
    Test_Check(runner_stats_compute(&frames, &stats) && isfinite(stats.mean_fps) &&
                   stats.min_fps > 0.0,
               "one saturated frame");
    RunnerFloor floor;
    int bad = 0;
    Test_Check(runner_floors_parse("a 1 2", &floor, -1, &bad) == -1 && bad == 1, "no floor table");
    Test_Check(runner_floors_parse("", &floor, 0, &bad) == 0, "an empty policy");
}

/** Window sizes and scales no display has are refused, odd ones pass. */
static void window_sizes(void) {
    static const char *const sizes[] = {"1", "419", "777", "1337", "1999", "2147483647"};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i)
        Test_Check(CL_ResolutionValidate("r_windowWidth", sizes[i]) &&
                       CL_ResolutionValidate("r_windowHeight", sizes[i]),
                   sizes[i]);
    static const char *const refused[] = {"0",   "-1",  "",   "2147483648", "99999999999999999999",
                                          "1x1", "nan", "inf"};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i)
        Test_Check(!CL_ResolutionValidate("r_windowWidth", refused[i]), refused[i]);
    Test_Check(!CL_ResolutionValidate("r_fullscreen", "9") &&
                   !CL_ResolutionValidate(NULL, "1") &&
                   !CL_ResolutionValidate("r_windowWidth", NULL),
               "other fields");
}

/** Frame caps of 1, 37 and 984 Hz and past the range. */
static void frame_caps(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars && CL_FramerateInitDisplay(cvars), "the display cvars register");
    Test_Check(motech_cvar_set(cvars, CL_FPS_CAP, "37") == MOTECH_OK &&
                   motech_cvar_set(cvars, CL_FPS_CAP, "984") == MOTECH_OK,
               "odd rates");
    static const char *const refused[] = {"1", "-1", "2147483647", "nan", "inf"};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i)
        Test_Check(motech_cvar_set(cvars, CL_FPS_CAP, refused[i]) != MOTECH_OK, refused[i]);
    motech_cvar_registry_destroy(cvars);
    char text[CL_FRAMERATE_VALUE];
    const CL_Presentation p = {.cap_policy = CL_CAP_FIXED, .cap_hz = UINT32_MAX};
    Test_Check(!CL_FramerateFormatCap(&p, text, sizeof text) && !text[0], "no such rate");
}

static unsigned saves;

/**
 * Counts a still and refuses to write it.
 *
 * @param path Ignored.
 * @return False.
 */
static bool refuse_save(const char *path) {
    (void)path;
    ++saves;
    return false;
}

/** Hostile folders and tick lists are refused, and positions that are no number leave no still. */
static void stills(void) {
    char folder[1024];
    memset(folder, 'a', sizeof folder - 1);
    folder[sizeof folder - 1] = 0;
    char error[8];
    CL_CaptureSetup setup = {
        .flyover_ticks = "0", .match_ticks = "", .directory = folder, .save = refuse_save};
    Test_Check(!CL_CaptureOpen(&setup, error, sizeof error) && !CL_CaptureLockstep(),
               "a folder too long");
    folder[383] = 0;
    setup.match_ticks = "108001";
    Test_Check(!CL_CaptureOpen(&setup, error, sizeof error), "a tick past the last");
    setup.match_ticks = "108000";
    Test_Check(CL_CaptureOpen(&setup, NULL, 0) && CL_CaptureLockstep(), "the longest folder");
    Capture_FrameBuilt(1, NAN, 0, 1);
    Capture_FrameBuilt(1, -1.0f, 0, 1);
    CL_CapturePicture();
    Test_Check(saves == 0, "no still for no position");
    Capture_FrameBuilt(1, 0.0f, 0, 1);
    CL_CapturePicture();
    Capture_FrameBuilt(1, INFINITY, 0, 1);
    Capture_FrameBuilt(1, 3.0e38f, 0, 1);
    CL_CapturePicture();
    Test_Check(saves == 1 && !CL_CaptureClose(), "the refused still leaves the capture incomplete");
}

/**
 * Runs the edge case checks.
 *
 * @return 0 when every check passed.
 */
int main(void) {
    combat_at_the_last_polls();
    hostile_words();
    catalog_indices();
    figures();
    window_sizes();
    frame_caps();
    stills();
    return 0;
}
