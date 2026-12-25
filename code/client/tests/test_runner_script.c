/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The script player on malformed step words and seeds, the screen size steps at odd resolutions, and the bounds of the
 * pads and of a weapon check. */
#include "client/cl_runner_script.h"
#include "test_check.h"
#include <string.h>

static RunnerScript script;

/** Every word that is no step is refused with its place in the line. */
static void malformed_words(void) {
    static const char *const bad[] = {
        "press=A+",
        "press=+A",
        "press=A++B",
        "press=",
        "press=X",
        "press=A@0",
        "press=A@10",
        "press=A@ 1",
        "press=A@-1",
        "press=A@",
        "stick=1,2",
        "stick=128,0:5",
        "stick=0,-129:5",
        "stick=0,0:0",
        "stick=0,0:4294967297",
        "stick=0,0:5x",
        "stick=,0:5",
        "idle=0",
        "idle=-3",
        "idle=+5",
        "idle=4294967296",
        "idle=5.5",
        "combat=",
        "owner=99999999999999999999",
        "bots=-1",
        "boss=16",
        "level=36",
        "match=2",
        "start=1",
        "unknown",
        "a-word-that-is-far-too-long-to-be-any-step-at-all-even-with-a-value=1",
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        RunnerStep steps[4];
        char line[128];
        int at = -1;
        (void)snprintf(line, sizeof line, "start %s", bad[i]);
        Test_Check(runner_steps_parse(line, steps, 4, &at) == -1 && at == 1, bad[i]);
    }
    RunnerStep one[1] = {{.kind = RUNNER_STEP_IDLE}};
    int at = -1;
    Test_Check(runner_steps_parse("start", one, 1, &at) == -1 && at == 0, "no room for the step and END");
    Test_Check(runner_steps_parse("", one, 0, &at) == -1 && one[0].kind == RUNNER_STEP_IDLE, "no room for END");
    Test_Check(runner_steps_parse("", NULL, 4, NULL) == -1, "no table");
    Test_Check(runner_steps_parse(" \t\n", one, 1, &at) == 0 && one[0].kind == RUNNER_STEP_END, "a blank line");
}

/** The extremes of a stick word reach the pad as written. */
static void stick_extremes(void) {
    RunnerStep steps[4];
    RunnerScenario scenario = {.steps = steps};
    RunnerView view = {.owner = RUNNER_OWNER_MAIN_MENU, .level = -1};
    RunnerPad pads[RUNNER_PADS];
    Test_Check(runner_steps_parse("stick=-128,127:1 press=A+DD@F", steps, 4, NULL) == 2, "parsed");
    runner_script_begin(&script, &scenario);
    runner_script_poll(&script, &view, pads);
    Test_Check(pads[0].x == -128 && pads[0].y == 127 && pads[1].x == 0, "pad 1 alone holds the stick");
    runner_script_poll(&script, &view, pads);
    Test_Check(pads[3].buttons == ((unsigned)RUNNER_A | (unsigned)RUNNER_DD), "every pad presses");
}

/** A screen size mark holds at any size, and a size left changed fails naming both. */
static void screen_sizes(void) {
    static const int sizes[][2] = {{20000, 10984}, {1337, 777}, {419, 1999}};
    RunnerStep steps[4];
    RunnerScenario scenario = {.steps = steps};
    RunnerPad pads[RUNNER_PADS];
    Test_Check(runner_steps_parse("mark idle=1 same", steps, 4, NULL) == 3, "parsed");
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        RunnerView view = {.owner = RUNNER_OWNER_NONE, .screen_w = sizes[i][0], .screen_h = sizes[i][1]};
        runner_script_begin(&script, &scenario);
        for (int poll = 0; poll < 4; ++poll)
            runner_script_poll(&script, &view, pads);
        Test_Check(script.status == RUNNER_PASSED, "the size held");

        runner_script_begin(&script, &scenario);
        runner_script_poll(&script, &view, pads);
        view.screen_h = sizes[i][1] - 1;
        for (int poll = 0; poll < 300 && script.status == RUNNER_RUNNING; ++poll)
            runner_script_poll(&script, &view, pads);
        char want[64];
        (void)snprintf(want, sizeof want, "%dx%d, not the marked %dx%d", sizes[i][0], sizes[i][1] - 1, sizes[i][0],
                       sizes[i][1]);
        Test_Check(script.status == RUNNER_FAILED && strstr(script.failure, want), "one line short fails");
    }
}

/** A pad or poll outside its range is neutral. */
static void pad_bounds(void) {
    static const struct {
        int pad;
        long poll;
    } bad[] = {{-1, 0}, {RUNNER_PADS, 0}, {0, -1}, {2147483647, 10}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        RunnerPad pad = {.buttons = 1, .x = 1, .y = 1};
        runner_combat_pad(bad[i].pad, bad[i].poll, &pad);
        Test_Check(pad.buttons == 0 && pad.x == 0 && pad.y == 0, "neutral");
    }
    for (long poll = 1000000000L; poll < 1000000600L; ++poll) {
        RunnerPad pad;
        runner_combat_pad(3, poll, &pad);
        Test_Check(pad.x >= -60 && pad.x <= 60 && !(pad.buttons & (unsigned)RUNNER_START), "in range, never START");
    }
}

/** A pass with no weapon check before it cannot be run again, and fails instead of searching before the first step. */
static void arms_without_a_check(void) {
    static const RunnerStep steps[] = {{.kind = RUNNER_STEP_ARMS_PRIMARY, .note = "pass"}, {.kind = RUNNER_STEP_END}};
    const RunnerScenario scenario = {.steps = steps, .match = {.humans = 1}};
    RunnerArms arms[RUNNER_SEATS] = {{.down = 1}};
    const RunnerView view = {.match = 1, .arms = arms};
    RunnerPad pads[RUNNER_PADS];
    runner_script_begin(&script, &scenario);
    runner_script_poll(&script, &view, pads);
    Test_Check(script.status == RUNNER_FAILED && strstr(script.failure, "no weapon check"), "refused");
}

/** A count seed is a whole number in range: no blank, no sign, nothing after it. */
static void count_seeds(void) {
    static const char *const bad[] = {"", " 3", "+3", "3 ", "3x", "1", "5", "99999999999999999999", "4294967299"};
    RunnerMatch match = {.bots = 2};
    char err[128];
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!runner_seed_apply(&match, RUNNER_SEED_BOTS, bad[i], err, sizeof err) && match.bots == 2, bad[i]);
    Test_Check(runner_seed_apply(&match, RUNNER_SEED_BOTS, "4", err, sizeof err) && match.bots == 4, "four bots");
    Test_Check(runner_seed_apply(&match, RUNNER_SEED_VIEWPORTS, "0", NULL, 0) && match.viewports == 0, "no views");
    Test_Check(!runner_seed_apply(&match, RUNNER_SEED_VIEWPORTS, "-1", NULL, 0), "negative views");
    Test_Check(!runner_seed_apply(&match, RUNNER_SEED_BOTS, NULL, err, sizeof err) &&
                   !runner_seed_apply(NULL, RUNNER_SEED_BOTS, "2", err, sizeof err),
               "missing arguments");
}

/**
 * Runs the script checks.
 *
 * @return 0 when every check passed.
 */
int main(void) {
    malformed_words();
    stick_extremes();
    screen_sizes();
    pad_bounds();
    arms_without_a_check();
    count_seeds();
    return 0;
}
