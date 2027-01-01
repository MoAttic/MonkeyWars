/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The script player on malformed step words and seeds, the screen size steps at odd resolutions, and the bounds of the
 * pads and of a weapon check. */
#include "client/cl_runner_script.h"
#include "qcommon/com_format.h"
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
        "press=A@100",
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
        "flick=0",
        "show=x",
        "flick",
        "unknown",
        "a-word-that-is-far-too-long-to-be-any-step-at-all-even-with-a-value=1",
    };
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        RunnerStep steps[4];
        char line[128];
        int at = -1;
        Com_Text(line, sizeof line, "start %s", bad[i]);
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
    Test_Check(runner_steps_parse("stick=-128,127:1 press=A+DD@FF", steps, 4, NULL) == 2, "parsed");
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
        Com_Text(want, sizeof want, "%dx%d, not the marked %dx%d", sizes[i][0], sizes[i][1] - 1, sizes[i][0],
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

/** The game says what a pack weapon needs, and no trial locks its second mode. */
static void arms_of_a_pack(void) {
    static constexpr unsigned FED = (unsigned)RUNNER_PRIMARY_AMMO | (unsigned)RUNNER_ALTERNATE |
                                    (unsigned)RUNNER_ALTERNATE_AMMO | (unsigned)RUNNER_ALTERNATE_OPEN;
    static const struct {
        RunnerArms arms;
        int condition;
        int kind;
        const char *fault;
    } rows[] = {
        {{.seated = 1, .held = 9, .primary = 3, .spent = 3, .needs = FED}, RUNNER_ARMS_SUPPLIED, RUNNER_STEP_ARMS_PRIMARY, NULL},
        {{.seated = 1, .held = 9, .primary = 3, .needs = FED}, RUNNER_ARMS_SUPPLIED, RUNNER_STEP_ARMS_PRIMARY, "without spending"},
        {{.seated = 1, .held = 9, .primary = 1, .needs = FED}, RUNNER_ARMS_EMPTY, RUNNER_STEP_ARMS_PRIMARY, "no ammunition"},
        {{.seated = 1, .held = 9, .alternate = 1, .needs = FED}, RUNNER_ARMS_LOCKED, RUNNER_STEP_ARMS_ALTERNATE, NULL},
        {{.seated = 1, .held = 9, .needs = FED}, RUNNER_ARMS_LOCKED, RUNNER_STEP_ARMS_ALTERNATE, "never entered"},
        {{.seated = 1, .held = 9, .alternate = 1, .needs = FED}, RUNNER_ARMS_SHORT, RUNNER_STEP_ARMS_ALTERNATE, "one round short"},
        {{.seated = 1, .held = 9, .alternate = 1}, RUNNER_ARMS_SUPPLIED, RUNNER_STEP_ARMS_ALTERNATE, "does not have"},
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; ++i) {
        const RunnerStep steps[] = {{.kind = rows[i].kind, .pads = 15, .note = "pass"}, {.kind = RUNNER_STEP_END}};
        const RunnerScenario scenario = {.steps = steps, .match = {.humans = 1, .loadouts = {64, -1, -1, -1}}};
        RunnerArms arms[RUNNER_SEATS] = {rows[i].arms};
        const RunnerView view = {.match = 1, .arms = arms};
        RunnerPad pads[RUNNER_PADS];
        runner_script_begin(&script, &scenario);
        script.arms_condition = rows[i].condition;
        for (int poll = 0; poll < 3 && script.status == RUNNER_RUNNING; ++poll) runner_script_poll(&script, &view, pads);
        if (rows[i].fault)
            Test_Check(script.status == RUNNER_FAILED && strstr(script.failure, rows[i].fault), rows[i].fault);
        else
            Test_Check(script.status == RUNNER_PASSED, "a weapon that keeps the rules passes");
    }
}

/** A count seed is a whole number in range: no blank, no sign, nothing after it. */
static void count_seeds(void) {
    static const char *const bad[] = {"", " 3", "+3", "3 ", "3x", "1", "65", "99999999999999999999", "4294967299"};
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

/** A mode seed is a name the mode command takes, and a refusal keeps the mode of the scenario. */
static void mode_seeds(void) {
    static const struct {
        const char *name;
        int kind;
    } modes[] = {{"fragtag", 1}, {"bloodlust", 2}};
    RunnerMatch match = {.kind = 2};
    char err[128] = "";
    Test_Check(!runner_seed_apply(&match, RUNNER_SEED_MODE, "no-mode", err, sizeof err) && match.kind == 2 &&
                   strstr(err, "no such mode"),
               "an unknown mode is refused");
    for (size_t i = 0; i < sizeof modes / sizeof modes[0]; ++i)
        Test_Check(runner_seed_apply(&match, RUNNER_SEED_MODE, modes[i].name, err, sizeof err) && match.kind == modes[i].kind,
                   modes[i].name);
}

/** Plays one combat step of a match and tells whether any pad was ever touched. */
static int combat_presses(const RunnerStep *step, const RunnerMatch *match) {
    const RunnerStep steps[] = {*step, {.kind = RUNNER_STEP_END}};
    const RunnerScenario scenario = {.steps = steps, .match = *match};
    const RunnerView view = {.match = 1};
    RunnerPad pads[RUNNER_PADS];
    int touched = 0;
    runner_script_begin(&script, &scenario);
    for (int poll = 0; poll < 400 && script.status == RUNNER_RUNNING; ++poll) {
        runner_script_poll(&script, &view, pads);
        for (int p = 0; p < RUNNER_PADS; ++p)
            if (pads[p].buttons || pads[p].x || pads[p].y) touched = 1;
    }
    return touched;
}

/** No combat of a one human scenario presses anything, since the bot AI plays it. A match of more humans is scripted. */
static void one_player_combat_is_the_bots(void) {
    size_t piloted = 0, scripted = 0;
    for (size_t i = 0; i < runner_scenario_count(); ++i) {
        const RunnerScenario *s = runner_scenario(i);
        const int pilot = runner_match_bot_pilot(&s->match);
        Test_Check(pilot == (s->match.humans == 1), s->id);
        for (size_t at = 0; at < runner_scenario_steps(s); ++at) {
            const RunnerStep *step = &s->steps[at];
            const int combat = step->kind == RUNNER_STEP_COMBAT ||
                               (step->kind == RUNNER_STEP_MEASURE && step->arg == RUNNER_MEASURE_COMBAT);
            if (!combat) continue;
            Test_Check(combat_presses(step, &s->match) == !pilot, s->id);
            piloted += pilot != 0;
            scripted += pilot == 0;
        }
    }
    Test_Check(piloted && scripted, "both kinds of combat ran");
    static const char *const named[] = {"1p-hopeless", "menus"};
    for (size_t i = 0; i < sizeof named / sizeof named[0]; ++i) {
        const RunnerScenario *s = runner_scenario_find(named[i]);
        Test_Check(s && runner_match_bot_pilot(&s->match), named[i]);
    }
    const RunnerMatch trial = {.start = RUNNER_TRIAL, .humans = 1};
    Test_Check(runner_match_bot_pilot(&trial), "a launched trial has one human");
    Test_Check(!runner_match_bot_pilot(NULL), "no match");
}

/** A flick and a show take every preview of the page in order, a show waits for each picture, and a page that never shows one
 * fails the run. */
static void sweeps(void) {
    enum { PREVIEWS = 7, SLOW = 25 };
    RunnerStep steps[4];
    RunnerScenario scenario = {.steps = steps};
    RunnerPad pads[RUNNER_PADS];
    Test_Check(runner_steps_parse("flick=1000 show=1000", steps, 4, NULL) == 2, "parsed");
    runner_script_begin(&script, &scenario);
    int taken[2][PREVIEWS] = {0}, held = 0, last = -1;
    int since = 0;
    for (int poll = 0; poll < 2000 && script.status == RUNNER_RUNNING; ++poll) {
        const RunnerView view = {.owner = RUNNER_OWNER_NONE, .previews = poll < 5 ? 0 : PREVIEWS, .preview_shown = since > SLOW};
        const int window = script.window;
        runner_script_poll(&script, &view, pads);
        Test_Check(script.status != RUNNER_RUNNING || script.measuring, "the whole sweep is measured");
        ++since;
        if (!script.preview_requested || ++held < 3) continue; /* the page takes a request some polls later */
        held = 0;
        script.preview_requested = 0;
        Test_Check(script.window >= 1 && script.window <= 2, "one window for each sweep");
        Test_Check(script.preview_place == (last + 1) % PREVIEWS, "one preview after another");
        if (window == 2 && last >= 0 && script.preview_place > 0)
            Test_Check(since > SLOW + RUNNER_SHOW_POLLS, "a show stays until the picture has stood");
        last = script.preview_place;
        ++taken[script.window - 1][last];
        since = 0;
    }
    Test_Check(script.status == RUNNER_PASSED && !script.measuring && script.window == 2, "both sweeps end");
    for (int i = 0; i < PREVIEWS; ++i)
        Test_Check(taken[0][i] == 1 && taken[1][i] == 1, "each preview once in each sweep");

    Test_Check(runner_steps_parse("show=300", steps, 4, NULL) == 1, "parsed");
    runner_script_begin(&script, &scenario);
    for (int poll = 0; poll < 400 && script.status == RUNNER_RUNNING; ++poll) {
        const RunnerView view = {.owner = RUNNER_OWNER_NONE, .previews = PREVIEWS};
        runner_script_poll(&script, &view, pads);
        script.preview_requested = 0;
    }
    Test_Check(script.status == RUNNER_FAILED && strstr(script.failure, "timed out"), "a picture that never comes fails");
}

/** A console step fails by name when the console is already open, never opens or never closes. */
static void console_refusals(void) {
    static const RunnerStep steps[] = {{.kind = RUNNER_STEP_CONSOLE, .polls = 20, .note = "bots 3"}, {.kind = RUNNER_STEP_END}};
    const RunnerScenario scenario = {.steps = steps};
    static const struct {
        int open_first, open_later;
        const char *why;
    } cases[] = {{1, 1, "was open before its line"}, {0, 0, "did not open"}, {0, 1, "did not close"}};
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        RunnerPad pads[RUNNER_PADS];
        runner_script_begin(&script, &scenario);
        for (int poll = 0; poll < 40 && script.status == RUNNER_RUNNING; ++poll) {
            const RunnerView view = {.owner = RUNNER_OWNER_MAIN_MENU, .console_open = poll ? cases[i].open_later : cases[i].open_first};
            runner_script_poll(&script, &view, pads);
            script.console_requested = RUNNER_CONSOLE_IDLE;
        }
        Test_Check(script.status == RUNNER_FAILED && strstr(script.failure, cases[i].why), cases[i].why);
    }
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
    arms_of_a_pack();
    count_seeds();
    mode_seeds();
    one_player_combat_is_the_bots();
    sweeps();
    console_refusals();
    return 0;
}
