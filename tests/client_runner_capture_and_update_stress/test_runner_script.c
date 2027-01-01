/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Stress of the runner script parser and player: generated and truncated step lines, bounded
 * tables, rapid reload, the pads at odd polls, and every catalog scenario played against views that
 * hold garbage. */
#include "client/cl_runner_script.h"
#include "test_check.h"
#include "../test_text.h"
#include <limits.h>
#include <stdint.h>
#include <string.h>

static RunnerScript script;

static uint32_t next_random(uint32_t *state) {
    *state = *state * 1664525U + 1013904223U;
    return *state >> 8U;
}

/* A refusal names a word of the line, a success ends the table with one END step. */
static void parse_holds(const char *line, int max) {
    RunnerStep steps[17];
    memset(steps, 0x5A, sizeof steps);
    int bad = -1;
    const int count = runner_steps_parse(line, steps, max, &bad);
    if (count < 0) {
        Test_Check(bad >= 0 && (size_t)bad <= strlen(line), "a refusal names a word of the line");
    } else {
        Test_Check(count < max && steps[count].kind == RUNNER_STEP_END && bad == -1,
                   "the table ends with END");
    }
    Test_Check(steps[16].kind == 0x5A, "nothing is written past the table");
}

static void generated_lines(void) {
    static const char *const pieces[] = {
        "press=", "stick=", "idle=",      "owner=",      "match=",     "level=",
        "boss=",  "bots=",  "combat=",    "measure=",    "start",      "mark",
        "same",   "seated", "+",          "@",           ",",          ":",
        "=",      " ",      "\t",         "\n",          "\r",         "-",
        "A",      "DD",     "0",          "1",           "127",        "-128",
        "F",      "35",     "2147483647", "-2147483648", "2147483648", "99999999999999999999",
        "nan",    "inf",    "\x80\xff",   "0x1"};
    const size_t count = sizeof pieces / sizeof pieces[0];
    uint32_t state = 37;
    for (int round = 0; round < 20000; ++round) {
        char line[256] = "";
        size_t used = 0;
        const uint32_t words = next_random(&state) % 12;
        for (uint32_t w = 0; w < words; ++w) {
            const char *piece = pieces[next_random(&state) % count];
            const size_t length = strlen(piece);
            if (used + length + 1 > sizeof line)
                break;
            memcpy(line + used, piece, length + 1);
            used += length;
        }
        parse_holds(line, 1 + (int)(next_random(&state) % 16));
    }
}

static void truncated_lines(void) {
    static const char full[] =
        "start seated press=A+B+DD@F stick=-128,127:2147483647 idle=984 "
        "owner=-2147483648 level=35 boss=15 bots=7 combat=37 measure=60 mark "
        "same timeup win cheats";
    for (size_t length = 0; length < sizeof full; ++length) {
        char line[sizeof full];
        memcpy(line, full, length);
        line[length] = 0;
        parse_holds(line, 16);
        /* The tail alone, which starts inside a word. */
        parse_holds(full + length, 16);
    }
}

static void word_lengths(void) {
    char line[5000];
    RunnerStep steps[2];
    static const size_t lengths[] = {15, 16, 62, 63, 64, 65, 4999};
    for (size_t i = 0; i < sizeof lengths / sizeof lengths[0]; ++i) {
        memset(line, 'i', lengths[i]);
        line[lengths[i]] = 0;
        int bad = -1;
        Test_Check(runner_steps_parse(line, steps, 2, &bad) == -1 && bad == 0, "an overlong word");
    }
    /* A valid number padded with zeros up to the word limit, then one byte past it. */
    memset(line, '0', sizeof line);
    memcpy(line, "idle=", 5);
    line[62] = '1';
    line[63] = 0;
    Test_Check(runner_steps_parse(line, steps, 2, NULL) == 1 && steps[0].polls == 1,
               "63 bytes of word");
    line[62] = '0';
    line[63] = '1';
    line[64] = 0;
    Test_Check(runner_steps_parse(line, steps, 2, NULL) == -1, "64 bytes of word");
    memset(line, ' ', sizeof line - 1);
    line[sizeof line - 1] = 0;
    Test_Check(runner_steps_parse(line, steps, 1, NULL) == 0, "a long blank line");
    Test_Check(runner_steps_parse(NULL, steps, 1, NULL) == 0 && steps[0].kind == RUNNER_STEP_END,
               "no text is no steps");
    Test_Check(runner_steps_parse("start", steps, INT_MIN, NULL) == -1, "a negative table size");
    Test_Check(runner_steps_parse("start", steps, INT_MAX, NULL) == 1, "the largest table size");
}

static void pad_masks(void) {
    RunnerStep steps[2];
    RunnerScenario scenario = {.steps = steps};
    const RunnerView view = {.owner = RUNNER_OWNER_MAIN_MENU};
    RunnerPad pads[RUNNER_PADS];
    static const char digits[] = "123456789abcdefABCDEF";
    for (const char *digit = digits; *digit; ++digit) {
        char line[16];
        Test_Text(line, sizeof line, "press=Z@%c", *digit);
        Test_Check(runner_steps_parse(line, steps, 2, NULL) == 1, "a mask");
        runner_script_begin(&script, &scenario);
        runner_script_poll(&script, &view, pads);
        for (int p = 0; p < RUNNER_PADS; ++p)
            Test_Check(((pads[p].buttons & (unsigned)RUNNER_Z) != 0) ==
                           ((((unsigned)steps[0].pads >> (unsigned)p) & 1U) != 0),
                       "exactly the masked pads press");
    }
}

/* One table parsed and played over and over: a reload keeps nothing of the run before. */
static void rapid_reload(void) {
    static const char *const lines[] = {"press=A idle=3", "stick=1,-1:2 owner=3", "idle=1 bots=0",
                                        "mark same", "match=1 level=0"};
    RunnerStep steps[8];
    RunnerScenario scenario = {.steps = steps};
    RunnerPad pads[RUNNER_PADS];
    for (int round = 0; round < 5000; ++round) {
        const char *line = lines[round % 5];
        Test_Check(runner_steps_parse(line, steps, 8, NULL) == 2, "reload");
        runner_script_begin(&script, &scenario);
        Test_Check(script.step == 0 && script.poll == 0 && script.traced == 0 &&
                       script.visited_count == 0 && script.failure[0] == 0 &&
                       script.status == RUNNER_RUNNING,
                   "a fresh run");
        const RunnerView view = {.owner = round % 7 - 1, .match = round % 2, .bots = 0};
        for (int poll = 0; poll < round % 9; ++poll)
            runner_script_poll(&script, &view, pads);
    }
}

static void trace_bounds(void) {
    RunnerStep steps[2];
    RunnerScenario scenario = {.steps = steps};
    RunnerPad pads[RUNNER_PADS];
    Test_Check(runner_steps_parse("idle=2147483647", steps, 2, NULL) == 1, "parsed");
    runner_script_begin(&script, &scenario);
    for (int i = 0; i < 2000; ++i) {
        const RunnerView view = {.owner = i, .match = INT_MIN, .level = INT_MAX, .screen_w = 1};
        runner_script_poll(&script, &view, pads);
    }
    Test_Check(script.traced == RUNNER_TRACE_MAX && script.visited_count == RUNNER_VISITED_MAX &&
                   script.status == RUNNER_RUNNING,
               "the trace and the visited list stop at their sizes");
    Test_Check(runner_script_visited(&script, 0) && !runner_script_visited(&script, 1999) &&
                   !runner_script_visited(&script, INT_MIN),
               "visited");
}

static void combat_pads(void) {
    static const long polls[] = {0, 1, 37, 60, 984, INT_MAX, LONG_MAX};
    static const int bad_pads[] = {INT_MIN, -1, RUNNER_PADS, INT_MAX};
    const RunnerPad neutral = {0};
    for (size_t i = 0; i < sizeof polls / sizeof polls[0]; ++i)
        for (int pad = 0; pad < RUNNER_PADS; ++pad) {
            RunnerPad out;
            runner_combat_pad(pad, polls[i], &out);
            Test_Check(out.x >= -60 && out.x <= 60 && (out.y == 70 || out.y == -50),
                       "the stick range");
            const unsigned forbidden =
                (unsigned)RUNNER_START | (unsigned)RUNNER_CU | (unsigned)RUNNER_CD;
            Test_Check((out.buttons & forbidden) == 0, "no START and no look");
        }
    for (size_t i = 0; i < sizeof bad_pads / sizeof bad_pads[0]; ++i) {
        RunnerPad out = {.buttons = 1};
        runner_combat_pad(bad_pads[i], 0, &out);
        Test_Check(memcmp(&out, &neutral, sizeof out) == 0, "a pad that does not exist");
    }
    RunnerPad out = {.buttons = 1};
    runner_combat_pad(0, -1, &out);
    Test_Check(memcmp(&out, &neutral, sizeof out) == 0, "a poll before the start");
}

/* Every scenario of the catalog ends, passed or failed, when the game shows garbage, and stays
 * ended. */
static void catalog_against_garbage(void) {
    RunnerArms arms[RUNNER_SEATS] = {{0}};
    uint32_t state = 60;
    for (size_t i = 0; i < runner_scenario_count(); i += 7) {
        const RunnerScenario *scenario = runner_scenario(i);
        Test_Check(scenario != NULL && runner_scenario_find(scenario->id) != NULL, "a scenario");
        runner_script_begin(&script, scenario);
        RunnerView view = {.owner = INT_MIN, .match = 0, .level = -1, .arms = arms};
        RunnerPad pads[RUNNER_PADS];
        for (int poll = 0; poll < 2000 && script.status == RUNNER_RUNNING; ++poll) {
            if (poll % 37 == 0) {
                view.owner = (int)(next_random(&state) % 40) - 2;
                view.match = (int)(next_random(&state) % 2);
                view.level = poll % 2 ? INT_MAX : INT_MIN;
                view.screen_w = poll % 3 ? 20000 : 419;
                view.screen_h = poll % 3 ? 10984 : 1999;
                view.seated_known = (int)(next_random(&state) % 2);
                view.seated_humans = INT_MIN;
                view.seated_bots = INT_MAX;
                view.seated_level = INT_MIN;
                view.seated_kind = INT_MAX;
                view.boss_kinds = UINT_MAX;
                view.bots = INT_MIN;
            }
            runner_script_poll(&script, &view, pads);
            Test_Check(script.step <= runner_scenario_steps(scenario),
                       "the step stays in the table");
            Test_Check(memchr(script.failure, 0, sizeof script.failure) != NULL,
                       "the reason is text");
        }
        const RunnerStatus ended = script.status;
        const size_t step = script.step;
        runner_script_poll(&script, &view, pads);
        if (ended != RUNNER_RUNNING) {
            const RunnerPad neutral[RUNNER_PADS] = {{0}};
            Test_Check(script.status == ended && script.step == step &&
                           memcmp(pads, neutral, sizeof pads) == 0,
                       "an ended script presses nothing");
        }
    }
}

static void catalog_lookups(void) {
    Test_Check(runner_scenario(runner_scenario_count()) == NULL &&
                   runner_scenario(SIZE_MAX) == NULL,
               "no scenario past the end");
    Test_Check(runner_scenario_find(NULL) == NULL && runner_scenario_find("") == NULL,
               "no such scenario");
    Test_Check(runner_scenario_steps(NULL) == 0 &&
                   runner_scenario_layer(NULL) == RUNNER_LAYER_PERMUTATION,
               "no scenario");
    Test_Check(runner_demo(runner_demo_count()) == NULL && runner_demo(SIZE_MAX) == NULL,
               "no demo past the end");
    static const int outside[] = {INT_MIN, -1, RUNNER_WEAPONS + RUNNER_LEVELS, INT_MAX};
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; ++i) {
        const int n = outside[i];
        Test_Check(runner_demo_level(n) == -1 && runner_demo_character(n) == -1 &&
                       runner_level_name(n) == NULL && runner_weapon_name(n) == NULL &&
                       runner_weapon_needs(n) == 0,
                   "an id outside its range");
    }
    Test_Check(runner_weapon_find(NULL) == -1 && runner_weapon_find("") == -1 &&
                   runner_weapon_find("22") == -1 && runner_weapon_find("-1") == -1,
               "no such weapon");
}

static void seeds(void) {
    static const char *const bad[] = {
        "",   "-",          "nan",         "inf", "1e3",  "+2",        " 2",
        "2 ", "2147483648", "-2147483649", "5,5", "1,,2", "1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1",
        "99999999999999999999"};
    for (int kind = 0; kind < RUNNER_SEED_KINDS; ++kind)
        for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
            RunnerMatch match;
            memset(&match, 0, sizeof match);
            char err[16];
            /* "-" and "5,5" are seat lists: the cartridge's own pick, and two seats. */
            const int list = kind == RUNNER_SEED_CHARACTERS || kind == RUNNER_SEED_LOADOUTS;
            const int good_list = list && (strcmp(bad[i], "-") == 0 || strcmp(bad[i], "5,5") == 0);
            const int applied =
                runner_seed_apply(&match, (RunnerSeedKind)kind, bad[i], err, sizeof err);
            Test_Check(applied == good_list, "a bad seed is refused");
            Test_Check(applied || memchr(err, 0, sizeof err) != NULL, "the reason is cut to fit");
            Test_Check(runner_seed_apply(&match, (RunnerSeedKind)kind, bad[i], NULL, 0) == applied,
                       "no reason asked");
        }
    RunnerMatch match = {0};
    Test_Check(!runner_seed_apply(NULL, RUNNER_SEED_BOTS, "2", NULL, 0) &&
                   !runner_seed_apply(&match, RUNNER_SEED_BOTS, NULL, NULL, 0) &&
                   !runner_seed_apply(&match, RUNNER_SEED_KINDS, "2", NULL, 0),
               "missing arguments");
}

int main(void) {
    generated_lines();
    truncated_lines();
    word_lengths();
    pad_masks();
    rapid_reload();
    trace_bounds();
    combat_pads();
    catalog_against_garbage();
    catalog_lookups();
    seeds();
    return 0;
}
