/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scenario harness's pure parts (code/sys/n64/harness): the catalog against the cartridge's demo tables, the frame time
 * statistics and the floor policy, and the script player against a fake game that shows the screens a script waits on.
 *   test_harness <fps-floors.txt> <default scenario id>...
 * The ids are the ones tests/e2e/harness/CMakeLists.txt runs: they must be exactly the catalog's default set, and the policy
 * must hold a floor for each gated one. */
#include "harness_catalog.h"
#include "match_bridge.h"
#include "harness_script.h"
#include "harness_stats.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(cond, ...)                                                                                              \
    do {                                                                                                              \
        if (!(cond)) {                                                                                                \
            fprintf(stderr, "FAIL %s:%d: ", __FILE__, __LINE__);                                                      \
            fprintf(stderr, __VA_ARGS__);                                                                             \
            fputc('\n', stderr);                                                                                      \
            ++failures;                                                                                               \
        }                                                                                                             \
    } while (0)

static void test_catalog(void)
{
    CHECK(harness_level_name(HARNESS_LEVEL_HOPELESS) && !strcmp(harness_level_name(27), "HOPELESS"), "level 27");
    CHECK(!strcmp(harness_level_name(0), "PROVING GROUNDS") && !strcmp(harness_level_name(35), "STARLIGHT"), "ends");
    CHECK(!harness_level_name(-1) && !harness_level_name(HARNESS_LEVELS), "outside");
    /* Random_SetupRandomTeams: 2 + rand % 3 bots on {0, 3, 27, 1} from characters {0, 3, 8, 5}. */
    static const int levels[] = {0, 3, 27, 1}, characters[] = {0, 3, 8, 5};
    for (int i = 0; i < HARNESS_DEMO_LEVELS; ++i) CHECK(harness_demo_level(i) == levels[i], "demo level %d", i);
    for (int i = 0; i < HARNESS_DEMO_CHARACTERS; ++i)
        CHECK(harness_demo_character(i) == characters[i], "demo character %d", i);
    CHECK(harness_demo_count() == (HARNESS_DEMO_BOTS_MAX - HARNESS_DEMO_BOTS_MIN + 1) * HARNESS_DEMO_LEVELS, "demos");
    for (size_t i = 0; i < harness_demo_count(); ++i) {
        const HarnessDemo *d = harness_demo(i);
        CHECK(d->id == (int)i, "demo %zu index", i);
        CHECK(d->bots == HARNESS_DEMO_BOTS_MIN + (int)i / HARNESS_DEMO_LEVELS, "demo %zu bots", i);
        CHECK(d->level == levels[i % HARNESS_DEMO_LEVELS], "demo %zu level", i);
    }
    int seen_default = 0;
    for (size_t i = 0; i < harness_scenario_count(); ++i) {
        const HarnessScenario *s = harness_scenario(i);
        CHECK(harness_scenario_find(s->id) == s, "%s unique", s->id);
        CHECK(s->priority == 1 || s->priority == 2, "%s priority", s->id);
        /* The default set comes first, so the list and the runner agree on its order. */
        if (s->priority == 1) {
            CHECK(seen_default == (int)i, "%s default set first", s->id);
            ++seen_default;
        }
        CHECK(harness_scenario_steps(s) > 0, "%s has steps", s->id);
        /* A plain display name, apart from the stable key: words a player reads, in title case, and none shared. */
        CHECK(s->name != NULL, "%s has a name", s->id);
        if (!s->name) continue;
        CHECK((s->name[0] >= 'A' && s->name[0] <= 'Z') || (s->name[0] >= '0' && s->name[0] <= '9'),
              "%s has a name that starts with a capital or a number", s->id);
        CHECK(strchr(s->name, ' ') && !strchr(s->name, '-') && strcmp(s->name, s->id), "%s name is plain words", s->id);
        for (size_t other = 0; other < i; ++other)
            CHECK(strcmp(harness_scenario(other)->name, s->name), "%s name is its own", s->id);
        CHECK(s->speed == 0 || s->speed == 1, "%s speed", s->id);
        const NativeHarnessMatch *m = &s->match;
        CHECK(harness_level_name(m->level) != NULL, "%s level", s->id);
        if (m->start == NATIVE_HARNESS_ATTRACT) {
            CHECK(m->humans == 0 && m->bots >= HARNESS_DEMO_BOTS_MIN && m->bots <= HARNESS_DEMO_BOTS_MAX, "%s bots",
                  s->id);
        } else {
            CHECK(m->humans >= 1 && m->humans <= 4 && m->bots == 4 - m->humans, "%s seats", s->id);
        }
        /* A gated scenario measures: it has a MEASURE step. */
        int measures = 0;
        for (size_t k = 0; k < harness_scenario_steps(s); ++k) measures += s->steps[k].kind == HARNESS_STEP_MEASURE;
        CHECK(!s->gated || measures == 1, "%s measures once", s->id);
    }
    CHECK(!harness_scenario_find("no-such-scenario"), "unknown id");
    /* The trouble level leads, with every player count. */
    CHECK(!strcmp(harness_scenario(0)->id, "demo-4bot-hopeless"), "first scenario");
    for (int humans = 1; humans <= 4; ++humans) {
        char id[32];
        snprintf(id, sizeof id, "split-%dp-hopeless", humans);
        const HarnessScenario *s = harness_scenario_find(id);
        CHECK(s && s->priority == 1 && s->gated && s->match.humans == humans && s->match.level == 27, "%s", id);
    }
}

static void test_stats(void)
{
    uint32_t storage[1000];
    HarnessFrames frames;
    HarnessStats stats;
    harness_frames_init(&frames, storage, 1000);
    CHECK(!harness_stats_compute(&frames, &stats) && stats.frames == 0, "no frames");
    /* 990 frames of 10 ms, 10 of 40 ms: min 25 FPS, p1 at the 99th percentile, median 100. */
    for (int i = 0; i < 1000; ++i) harness_frames_add(&frames, i % 100 == 7 ? 40000000ull : 10000000ull);
    harness_frames_add(&frames, 10000000ull);
    CHECK(frames.dropped == 1, "capacity");
    CHECK(harness_stats_compute(&frames, &stats), "stats");
    CHECK(stats.frames == 1000, "frames");
    CHECK(stats.min_fps > 24.99 && stats.min_fps < 25.01, "min %f", stats.min_fps);
    CHECK(stats.max_ms > 39.99 && stats.max_ms < 40.01, "max ms %f", stats.max_ms);
    CHECK(stats.p1_fps > 24.99 && stats.p1_fps < 25.01, "p1 %f", stats.p1_fps);
    CHECK(stats.p5_fps > 99.9 && stats.p5_fps < 100.1, "p5 %f", stats.p5_fps);
    CHECK(stats.median_fps > 99.9 && stats.median_fps < 100.1, "median %f", stats.median_fps);
    CHECK(stats.seconds > 10.29 && stats.seconds < 10.31, "seconds %f", stats.seconds);
    CHECK(stats.mean_fps > 97.0 && stats.mean_fps < 97.2, "mean %f", stats.mean_fps);
    CHECK(stats.p99_ms > 39.99 && stats.p95_ms < 10.01, "p99 %f p95 %f", stats.p99_ms, stats.p95_ms);
    CHECK(stats.p10_fps > 99.9 && stats.p10_fps < 100.1 && stats.p90_ms > 9.99 && stats.p90_ms < 10.01,
          "p10 %f p90 %f", stats.p10_fps, stats.p90_ms);

    /* 80 frames of 10 ms and 20 of 40 ms: the slowest 10 percent are 40 ms, so p90 is 40 ms and p10 is 25 FPS. */
    uint32_t slow_storage[100];
    HarnessFrames slow;
    HarnessStats slow_stats;
    harness_frames_init(&slow, slow_storage, 100);
    for (int i = 0; i < 100; ++i) harness_frames_add(&slow, i % 5 == 0 ? 40000000ull : 10000000ull);
    CHECK(harness_stats_compute(&slow, &slow_stats), "slow stats");
    CHECK(slow_stats.p10_fps > 24.99 && slow_stats.p10_fps < 25.01 && slow_stats.p90_ms > 39.99 &&
              slow_stats.p90_ms < 40.01,
          "slow p10 %f p90 %f", slow_stats.p10_fps, slow_stats.p90_ms);
    char json[1024] = {0};
    FILE *memory = tmpfile();
    CHECK(memory != NULL, "tmpfile");
    if (memory) {
        harness_json_stats(memory, &slow_stats);
        rewind(memory);
        const size_t n = fread(json, 1, sizeof json - 1, memory);
        fclose(memory);
        CHECK(n > 0 && strstr(json, "\"p10_fps\": 25.00") && strstr(json, "\"p90_ms\": 40.000") &&
                  strstr(json, "\"min_fps\""),
              "json %s", json);
    }

    /* 980 pictures of 2 ms and 20 of 10 ms: max 10, p99 at rank 990 is 10, mean 2.16. The JSON lists the values in
     * picture order before the series is sorted for its numbers. */
    float series_storage[1000];
    HarnessSeries series;
    HarnessSeriesStats series_stats;
    harness_series_init(&series, series_storage, 1000);
    CHECK(!harness_series_compute(&series, &series_stats) && series_stats.frames == 0, "no series values");
    for (int i = 0; i < 1000; ++i) harness_series_add(&series, i % 50 == 3 ? 10.0 : 2.0);
    harness_series_add(&series, 5.0);
    CHECK(series.dropped == 1, "series capacity");
    char series_json[16384] = {0};
    FILE *series_memory = tmpfile();
    CHECK(series_memory != NULL, "series tmpfile");
    if (series_memory) {
        harness_json_series(series_memory, &series);
        rewind(series_memory);
        const size_t n = fread(series_json, 1, sizeof series_json - 1, series_memory);
        fclose(series_memory);
        CHECK(n > 0 && strstr(series_json, "{\"values\": [2.000, 2.000, 2.000, 10.000, 2.000") &&
                  strstr(series_json, "\"frames\": 1000, \"max_ms\": 10.000, \"p99_ms\": 10.000, \"mean_ms\": 2.160}"),
              "series json tail %s", n > 120 ? series_json + n - 120 : series_json);
    }
    CHECK(harness_series_compute(&series, &series_stats) && series_stats.max_ms > 9.99 && series_stats.p99_ms > 9.99 &&
              series_stats.mean_ms > 2.159 && series_stats.mean_ms < 2.161,
          "series stats max %f p99 %f mean %f", series_stats.max_ms, series_stats.p99_ms, series_stats.mean_ms);

    HarnessFloor floors[4];
    int bad = 0;
    CHECK(harness_floors_parse("# policy\n\nsplit-4p-hopeless 20 24\n  demo-4bot-hopeless 30.5 31\n", floors, 4, &bad) == 2,
          "floors");
    const HarnessFloor *floor = harness_floor_find(floors, 2, "split-4p-hopeless");
    CHECK(floor && floor->min_fps == 20 && floor->p1_fps == 24, "floor values");
    CHECK(harness_floor_met(floor, &stats), "met");
    CHECK(!harness_floor_met(harness_floor_find(floors, 2, "demo-4bot-hopeless"), &stats), "not met");
    CHECK(!harness_floor_find(floors, 2, "menus"), "no floor");
    CHECK(harness_floors_parse("a 1 2\nb 3\n", floors, 4, &bad) == -1 && bad == 2, "short line %d", bad);
    CHECK(harness_floors_parse("a 5 2\n", floors, 4, &bad) == -1 && bad == 1, "p1 under min");
    CHECK(harness_floors_parse("a 1 2 x\n", floors, 4, &bad) == -1, "trailing word");
}

/* A fake game: the title until START, then the main menu; a match once asked for; the results when time runs out. */
typedef struct {
    HarnessView view;
    int start_presses, requested, polls_in_match;
    unsigned held; /* the buttons of the poll before: screens act on a press, not on a held button */
    int row;       /* the main menu's focused row, 1 based */
} FakeGame;

static void fake_step(FakeGame *g, HarnessScript *s, const HarnessPad pads[HARNESS_PADS])
{
    const unsigned pressed = pads[0].buttons & ~g->held;
    g->held = pads[0].buttons;
    if (g->view.owner == HARNESS_OWNER_PRESS_ANY_BUTTON && (pressed & HARNESS_START)) {
        ++g->start_presses;
        g->view.owner = HARNESS_OWNER_MAIN_MENU;
    }
    if (s->match_requested && g->view.owner == HARNESS_OWNER_MAIN_MENU) {
        s->match_requested = 0;
        g->requested = 1;
        g->view.owner = HARNESS_OWNER_OPTIONS_TRANSITION; /* the Quickplay match notice */
    } else if (g->view.owner == HARNESS_OWNER_OPTIONS_TRANSITION && (pressed & HARNESS_A)) {
        g->view.owner = HARNESS_OWNER_NONE;
        g->view.match = 1;
    }
    if (g->view.match && (s->round_end_requested == NATIVE_HARNESS_END_TIME_UP || ++g->polls_in_match == 5000)) {
        s->round_end_requested = NATIVE_HARNESS_END_NONE;
        g->view.match = 0;
        g->view.owner = HARNESS_OWNER_RESULTS;
    }
    /* A Quickplay match's results return to the main menu, whose third row opens Player Stats. */
    if (g->view.owner == HARNESS_OWNER_RESULTS && (pressed & HARNESS_A)) {
        g->view.owner = HARNESS_OWNER_MAIN_MENU;
        g->row = 1;
    } else if (g->view.owner == HARNESS_OWNER_MAIN_MENU && (pressed & HARNESS_DD)) {
        ++g->row;
    } else if (g->view.owner == HARNESS_OWNER_MAIN_MENU && (pressed & HARNESS_A) && g->row == 3) {
        g->view.owner = HARNESS_OWNER_PLAYER_STATS;
    } else if (g->view.owner == HARNESS_OWNER_PLAYER_STATS && (pressed & HARNESS_B)) {
        g->view.owner = HARNESS_OWNER_MAIN_MENU;
    }
}

static void test_script(void)
{
    /* The results scenario against the fake game runs to its end with one START and one match. */
    const HarnessScenario *results = harness_scenario_find("match-results-1p");
    CHECK(results != NULL, "results scenario");
    HarnessScript script;
    HarnessPad pads[HARNESS_PADS];
    FakeGame game = {.view = {.owner = HARNESS_OWNER_MAIN_MENU, .match = 0, .level = -1}, .row = 1};
    harness_script_begin(&script, results);
    int starts_in_match = 0;
    for (int i = 0; i < 100000 && script.status == HARNESS_RUNNING; ++i) {
        harness_script_poll(&script, &game.view, pads);
        for (int p = 0; p < HARNESS_PADS; ++p) starts_in_match += game.view.match && (pads[p].buttons & HARNESS_START);
        fake_step(&game, &script, pads);
    }
    CHECK(script.status == HARNESS_PASSED, "results passed: %s", script.failure);
    CHECK(game.start_presses == 0 && game.requested == 1, "no title press %d, one match %d", game.start_presses,
          game.requested);
    CHECK(starts_in_match == 0, "combat never pauses");
    CHECK(harness_script_visited(&script, HARNESS_OWNER_RESULTS) && harness_script_visited(&script, HARNESS_OWNER_PLAYER_STATS),
          "results and stats visited");
    CHECK(script.traced >= 5, "trace %zu", script.traced);

    /* A screen that never comes is a failure naming the step, not a hang. */
    FakeGame stuck = {.view = {.owner = HARNESS_OWNER_NONE, .match = 0, .level = -1}, .row = 1};
    harness_script_begin(&script, results);
    for (int i = 0; i < 100000 && script.status == HARNESS_RUNNING; ++i) harness_script_poll(&script, &stuck.view, pads);
    CHECK(script.status == HARNESS_FAILED && strstr(script.failure, "step 1") && strstr(script.failure, "timed out"),
          "timeout: %s", script.failure);

    /* A measured window raises the flag only while it lasts, and a demo is measured on neutral pads. */
    const HarnessScenario *demo = harness_scenario_find("demo-4bot-hopeless");
    FakeGame title = {.view = {.owner = HARNESS_OWNER_MAIN_MENU, .match = 0, .level = -1}, .row = 1};
    harness_script_begin(&script, demo);
    int measured = 0, pressed = 0;
    for (int i = 0; i < 100000 && script.status == HARNESS_RUNNING; ++i) {
        harness_script_poll(&script, &title.view, pads);
        measured += script.measuring;
        for (int p = 0; p < HARNESS_PADS; ++p) pressed += title.view.match && pads[p].buttons != 0;
        if (script.match_requested) {
            script.match_requested = 0;
            title.view.owner = HARNESS_OWNER_NONE;
            title.view.match = 1;
        }
    }
    CHECK(script.status == HARNESS_PASSED, "demo passed: %s", script.failure);
    CHECK(measured == 600, "measured polls %d", measured);
    CHECK(pressed == 0, "the demo is never pressed out of");
    CHECK(!script.measuring, "flag down after the window");

    /* An advance answers every prompt on the way with taps, each a fresh press, and stops on its target. */
    static const HarnessStep advance_steps[] = {
        {HARNESS_STEP_ADVANCE, 1, HARNESS_A, HARNESS_OWNER_CHARACTER_SELECT, 400, "advance"},
        {HARNESS_STEP_END, 0, 0, 0, 0, "end"},
    };
    HarnessScenario advance = *results;
    advance.steps = advance_steps;
    HarnessView prompt = {HARNESS_OWNER_CHOICE, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0};
    unsigned held = 0;
    int taps = 0, after = 0;
    harness_script_begin(&script, &advance);
    for (int i = 0; i < 1000 && script.status == HARNESS_RUNNING; ++i) {
        harness_script_poll(&script, &prompt, pads);
        after += prompt.owner == HARNESS_OWNER_CHARACTER_SELECT && pads[0].buttons != 0;
        if (pads[0].buttons & ~held & HARNESS_A) ++taps;
        held = pads[0].buttons;
        if (taps == 2) prompt.owner = HARNESS_OWNER_CHARACTER_SELECT; /* two prompts, then the screen */
    }
    CHECK(script.status == HARNESS_PASSED && taps == 2 && after == 0, "advance %d taps, %d after", taps, after);

    /* Steps as words. */
    HarnessStep steps[32];
    int bad = -1;
    const int n = harness_steps_parse(" owner=24 press=START owner=3 press=DD+A@3 stick=-10,20:5 idle=4 combat=10 "
                                      "measure=5 start cheats timeup win match=1 ", steps, 32, &bad);
    CHECK(n == 13, "parsed %d (bad %d)", n, bad);
    if (n == 13) {
        CHECK(steps[0].kind == HARNESS_STEP_OWNER && steps[0].arg == 24, "owner");
        CHECK(steps[1].kind == HARNESS_STEP_PRESS && steps[1].buttons == HARNESS_START && steps[1].pads == 1, "press");
        CHECK(steps[3].buttons == (HARNESS_DD | HARNESS_A) && steps[3].pads == 3, "press mask");
        CHECK(steps[4].kind == HARNESS_STEP_STICK && (int8_t)(steps[4].arg >> 8) == -10 &&
                  (int8_t)(steps[4].arg & 0xff) == 20 && steps[4].polls == 5,
              "stick");
        CHECK(steps[10].kind == HARNESS_STEP_END_ROUND && steps[10].arg == NATIVE_HARNESS_END_TIME_UP, "timeup");
        CHECK(steps[11].arg == NATIVE_HARNESS_END_WIN && steps[12].kind == HARNESS_STEP_MATCH, "win, match");
        CHECK(steps[13].kind == HARNESS_STEP_END, "end appended");
    }
    CHECK(harness_steps_parse("idle=3 press=FOO", steps, 32, &bad) == -1 && bad == 1, "unknown button at %d", bad);
    CHECK(harness_steps_parse("press=A@0", steps, 32, &bad) == -1, "empty mask");
    CHECK(harness_steps_parse("idle=3 idle=3", steps, 2, &bad) == -1, "no room for the end");
    CHECK(harness_steps_parse("level=4", steps, 32, &bad) == 1 && steps[0].kind == HARNESS_STEP_LEVEL &&
              steps[0].arg == HARNESS_LEVEL_CATHEDRAL,
          "level word");
    CHECK(harness_steps_parse("level=36", steps, 32, &bad) == -1 && harness_steps_parse("level=-1", steps, 32, &bad) == -1,
          "level outside the cartridge's ids");

    /* A level step waits for a match on that level: another level, or the level id while no match runs, does not reach it. */
    static const HarnessStep level_steps[] = {
        {HARNESS_STEP_LEVEL, 1, 0, HARNESS_LEVEL_CATHEDRAL, 50, "CATHEDRAL"},
        {HARNESS_STEP_END, 0, 0, 0, 0, "end"},
    };
    HarnessScenario level = *results;
    level.steps = level_steps;
    HarnessView playing = {HARNESS_OWNER_NONE, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    harness_script_begin(&script, &level);
    for (int i = 0; i < 10; ++i) harness_script_poll(&script, &playing, pads);
    CHECK(script.status == HARNESS_RUNNING, "another level waits");
    playing.match = 0;
    playing.level = HARNESS_LEVEL_CATHEDRAL;
    harness_script_poll(&script, &playing, pads);
    CHECK(script.status == HARNESS_RUNNING, "no match, no level");
    playing.match = 1;
    harness_script_poll(&script, &playing, pads);
    CHECK(script.status == HARNESS_PASSED, "level reached: %s", script.failure);
    playing.level = 0;
    harness_script_begin(&script, &level);
    for (int i = 0; i < 100 && script.status == HARNESS_RUNNING; ++i) harness_script_poll(&script, &playing, pads);
    CHECK(script.status == HARNESS_FAILED && strstr(script.failure, "timed out"), "level timeout: %s", script.failure);

    /* The CATHEDRAL results scenario checks its level, waits on the Results model preview through the match's end and
     * leaves it for the trial catalog. */
    const HarnessScenario *cathedral = harness_scenario_find("trials-1p-cathedral-preview");
    CHECK(cathedral && cathedral->priority == 1, "cathedral scenario in the default set");
    if (cathedral) {
        int level_step = 0, preview_waits = 0, match_off = 0, catalog_after = 0;
        for (size_t k = 0; k < harness_scenario_steps(cathedral); ++k) {
            const HarnessStep *st = &cathedral->steps[k];
            level_step += st->kind == HARNESS_STEP_LEVEL && st->arg == HARNESS_LEVEL_CATHEDRAL;
            preview_waits += st->kind == HARNESS_STEP_OWNER && st->arg == HARNESS_OWNER_TRIAL_RESULTS;
            match_off += st->kind == HARNESS_STEP_MATCH && st->arg == 0 && preview_waits == 1;
            catalog_after += st->kind == HARNESS_STEP_OWNER && st->arg == HARNESS_OWNER_TRIAL_CATALOG && preview_waits == 2;
        }
        CHECK(level_step == 1 && preview_waits == 2 && match_off == 1 && catalog_after == 1,
              "cathedral steps: level %d, preview %d, match off %d, catalog %d", level_step, preview_waits, match_off,
              catalog_after);
    }

    /* Combat pads move, fire and differ from pad to pad, and never press START. */
    HarnessPad a, b;
    int fire = 0, start = 0, differ = 0, pitch = 0, forward = 0;
    for (long t = 0; t < 2000; ++t) {
        harness_combat_pad(0, t, &a);
        harness_combat_pad(1, t, &b);
        /* C up and C down look up and down: a combat pad never presses them, so the view keeps the horizon, and it
         * walks on the stick's Y. */
        pitch += ((a.buttons | b.buttons) & (HARNESS_CU | HARNESS_CD)) != 0;
        forward += a.y > 0;
        fire += (a.buttons & HARNESS_Z) != 0;
        start += ((a.buttons | b.buttons) & HARNESS_START) != 0;
        differ += a.x != b.x || a.buttons != b.buttons;
    }
    CHECK(fire > 1000 && start == 0 && differ > 1000, "combat fire %d start %d differ %d", fire, start, differ);
    CHECK(pitch == 0 && forward > 1000, "combat look polls %d, forward polls %d", pitch, forward);
}

/* A fake match with the cartridge's pause screens and video modes: an Expansion Pak match runs at 480x360, the tabbed
 * options switch to the frontend's 284x222, and a game that leaks leaves that mode behind when B goes back to the Pause
 * Menu, so the pause panel, the resumed match and every later pause are drawn at the small mode's scale. */
typedef struct {
    HarnessView view;
    unsigned held;
    int row;    /* the Pause Menu's focused row, 1 based: Resume, Options, Skip Map, the confirmation */
    int leaks;  /* B out of the tabbed options keeps the small mode */
    int opened; /* times the tabbed options opened */
} FakePause;

static void fake_pause_step(FakePause *g, HarnessScript *s, const HarnessPad pads[HARNESS_PADS])
{
    const unsigned pressed = pads[0].buttons & ~g->held;
    g->held = pads[0].buttons;
    if (!g->view.match) {
        if (s->match_requested && g->view.owner == HARNESS_OWNER_MAIN_MENU) {
            s->match_requested = 0;
            g->view.owner = HARNESS_OWNER_OPTIONS_TRANSITION;
        } else if (g->view.owner == HARNESS_OWNER_OPTIONS_TRANSITION && (pressed & HARNESS_A)) {
            g->view = (HarnessView){HARNESS_OWNER_NONE, 1, 3, 480, 360, 0, 0, 0, 0, 0, 0};
        }
        return;
    }
    switch (g->view.owner) {
    case HARNESS_OWNER_NONE:
        if (pressed & HARNESS_START) g->view.owner = HARNESS_OWNER_PAUSE_ROOT, g->row = 1;
        break;
    case HARNESS_OWNER_PAUSE_ROOT:
        if (pressed & HARNESS_DD) ++g->row;
        if ((pressed & HARNESS_A) && g->row == 1) g->view.owner = HARNESS_OWNER_NONE;
        if ((pressed & HARNESS_A) && g->row == 2) {
            g->view.owner = HARNESS_OWNER_TABBED_OPTIONS;
            g->view.screen_w = 284, g->view.screen_h = 222;
            ++g->opened;
        }
        if ((pressed & HARNESS_A) && g->row == 4) g->view.owner = HARNESS_OWNER_CONFIRM;
        break;
    case HARNESS_OWNER_TABBED_OPTIONS:
        if (pressed & HARNESS_B) {
            g->view.owner = HARNESS_OWNER_PAUSE_ROOT, g->row = 1;
            if (!g->leaks) g->view.screen_w = 480, g->view.screen_h = 360;
        }
        break;
    case HARNESS_OWNER_CONFIRM:
        if (pressed & HARNESS_A) g->view.owner = HARNESS_OWNER_NONE;
        break;
    default:
        break;
    }
}

static void test_pause_screen_size(void)
{
    const HarnessScenario *pause = harness_scenario_find("pause-4p");
    CHECK(pause && pause->priority == 1, "pause scenario in the default set");
    if (!pause) return;
    /* Its pictures are timed, and a run paced as fast as the host runs it presents almost none. */
    CHECK(pause->speed == 1, "pause paced in real time, speed %d", pause->speed);
    HarnessScript script;
    HarnessPad pads[HARNESS_PADS];

    /* A game that restores the match's video mode passes, through the tabbed options, a resume and a third pause. */
    FakePause sound = {.view = {.owner = HARNESS_OWNER_MAIN_MENU, .match = 0, .level = -1, .screen_w = 284, .screen_h = 222}};
    harness_script_begin(&script, pause);
    int measured_polls = 0, measured_owner = -1;
    for (int i = 0; i < 100000 && script.status == HARNESS_RUNNING; ++i) {
        harness_script_poll(&script, &sound.view, pads);
        fake_pause_step(&sound, &script, pads);
        if (script.measuring) {
            ++measured_polls;
            measured_owner = sound.view.owner;
        }
    }
    CHECK(script.status == HARNESS_PASSED, "pause with the mode restored: %s", script.failure);
    /* The pause pictures are timed: a window opens while the Pause Menu holds. */
    CHECK(measured_polls > 0 && measured_owner == HARNESS_OWNER_PAUSE_ROOT, "pause measured %d polls under owner %d",
          measured_polls, measured_owner);
    CHECK(sound.opened == 1 && harness_script_visited(&script, HARNESS_OWNER_TABBED_OPTIONS) &&
              harness_script_visited(&script, HARNESS_OWNER_CONFIRM),
          "tabbed options opened %d", sound.opened);
    CHECK(script.marked_w == 480 && script.marked_h == 360, "marked %dx%d", script.marked_w, script.marked_h);

    /* A game that leaves the small mode behind fails on the Pause Menu it returns to, and the failure names both sizes. */
    FakePause leaky = {.view = {.owner = HARNESS_OWNER_MAIN_MENU, .match = 0, .level = -1, .screen_w = 284, .screen_h = 222}, .leaks = 1};
    harness_script_begin(&script, pause);
    for (int i = 0; i < 100000 && script.status == HARNESS_RUNNING; ++i) {
        harness_script_poll(&script, &leaky.view, pads);
        fake_pause_step(&leaky, &script, pads);
    }
    CHECK(script.status == HARNESS_FAILED && leaky.opened == 1, "a leaked mode fails the scenario");
    CHECK(strstr(script.failure, "284x222") && strstr(script.failure, "480x360") &&
              strstr(script.failure, "after its tabbed options"),
          "leak failure: %s", script.failure);
    CHECK(leaky.view.owner == HARNESS_OWNER_PAUSE_ROOT, "it fails on the Pause Menu, owner %d", leaky.view.owner);

    /* The scenario checks the size on the returned Pause Menu, in the resumed match and on the pause after it. */
    int marks = 0, sames = 0, after_tabs = 0, tabs_seen = 0;
    for (size_t k = 0; k < harness_scenario_steps(pause); ++k) {
        const HarnessStep *st = &pause->steps[k];
        tabs_seen += st->kind == HARNESS_STEP_OWNER && st->arg == HARNESS_OWNER_TABBED_OPTIONS;
        marks += st->kind == HARNESS_STEP_SCREEN_MARK && !tabs_seen;
        sames += st->kind == HARNESS_STEP_SCREEN_SAME;
        after_tabs += st->kind == HARNESS_STEP_SCREEN_SAME && tabs_seen;
    }
    CHECK(marks == 1 && sames == 3 && after_tabs == 3, "marks %d, sames %d, after the tabs %d", marks, sames, after_tabs);

    /* A late restore inside the step's bound passes: the cartridge's own mode switch takes 20 frames. */
    static const HarnessStep late_steps[] = {
        {HARNESS_STEP_SCREEN_MARK, 1, 0, 0, 0, "mark"},
        {HARNESS_STEP_IDLE, 1, 0, 0, 5, "settle"},
        {HARNESS_STEP_SCREEN_SAME, 1, 0, 0, 30, "same"},
        {HARNESS_STEP_END, 0, 0, 0, 0, "end"},
    };
    HarnessScenario late = *pause;
    late.steps = late_steps;
    HarnessView view = {HARNESS_OWNER_PAUSE_ROOT, 1, 3, 480, 360, 0, 0, 0, 0, 0, 0};
    harness_script_begin(&script, &late);
    for (int i = 0; i < 100 && script.status == HARNESS_RUNNING; ++i) {
        view.screen_w = i >= 2 && i < 25 ? 284 : 480;
        view.screen_h = i >= 2 && i < 25 ? 222 : 360;
        harness_script_poll(&script, &view, pads);
    }
    CHECK(script.status == HARNESS_PASSED && script.poll >= 25, "late restore: %s at poll %ld", script.failure, script.poll);

    /* A shot step raises its request with its number and waits for the taker; a shot nobody takes fails the step. */
    static const HarnessStep shot_steps[] = {
        {HARNESS_STEP_SHOT, 1, 0, 7, 20, "shot"},
        {HARNESS_STEP_END, 0, 0, 0, 0, "end"},
    };
    HarnessScenario shot = *pause;
    shot.steps = shot_steps;
    harness_script_begin(&script, &shot);
    for (int i = 0; i < 5; ++i) harness_script_poll(&script, &view, pads);
    CHECK(script.status == HARNESS_RUNNING && script.shot_requested && script.shot_number == 7, "shot asked");
    script.shot_requested = 0;
    harness_script_poll(&script, &view, pads);
    CHECK(script.status == HARNESS_PASSED, "shot taken: %s", script.failure);
    harness_script_begin(&script, &shot);
    for (int i = 0; i < 100 && script.status == HARNESS_RUNNING; ++i) harness_script_poll(&script, &view, pads);
    CHECK(script.status == HARNESS_FAILED && strstr(script.failure, "shot was not taken") && !script.shot_requested,
          "shot timeout: %s", script.failure);

    HarnessStep steps[8];
    int bad = -1;
    CHECK(harness_steps_parse("mark same shot=12", steps, 8, &bad) == 3 && steps[0].kind == HARNESS_STEP_SCREEN_MARK &&
              steps[1].kind == HARNESS_STEP_SCREEN_SAME && steps[1].polls > 20 && steps[2].kind == HARNESS_STEP_SHOT &&
              steps[2].arg == 12 && steps[2].polls > 0,
          "screen and shot words (bad %d)", bad);
    CHECK(harness_steps_parse("shot=-1", steps, 8, &bad) == -1 && harness_steps_parse("mark=1", steps, 8, &bad) == -1,
          "bad screen and shot words");
}

/* The boss step waits for a stage opponent kind in a running match, and times out when it never comes. */
static void test_boss_step(void)
{
    static const HarnessStep boss_steps[] = {
        {HARNESS_STEP_BOSS, 1, 0, HARNESS_BOSS_BOSS, 50, "boss"},
        {HARNESS_STEP_END, 0, 0, 0, 0, "end"},
    };
    const HarnessScenario *base = harness_scenario_find("trials-1p-win");
    CHECK(base != NULL, "base scenario");
    if (!base) return;
    HarnessScenario scenario = *base;
    scenario.steps = boss_steps;
    HarnessScript script;
    HarnessPad pads[HARNESS_PADS];
    /* Another kind, or the right kind with no match running, does not reach it. */
    HarnessView view = {HARNESS_OWNER_NONE, 1, 4, 0, 0, 0, 0, 0, 0, 0, 1u << (HARNESS_BOSS_MANTID - HARNESS_BOSS_KIND_FIRST)};
    harness_script_begin(&script, &scenario);
    for (int i = 0; i < 10; ++i) harness_script_poll(&script, &view, pads);
    CHECK(script.status == HARNESS_RUNNING, "another kind waits");
    view.boss_kinds = 1u << (HARNESS_BOSS_BOSS - HARNESS_BOSS_KIND_FIRST);
    view.match = 0;
    harness_script_poll(&script, &view, pads);
    CHECK(script.status == HARNESS_RUNNING, "no match, no boss");
    view.match = 1;
    harness_script_poll(&script, &view, pads);
    CHECK(script.status == HARNESS_PASSED, "boss reached: %s", script.failure);
    view.boss_kinds = 0;
    harness_script_begin(&script, &scenario);
    for (int i = 0; i < 100 && script.status == HARNESS_RUNNING; ++i) harness_script_poll(&script, &view, pads);
    CHECK(script.status == HARNESS_FAILED && strstr(script.failure, "never came"), "boss timeout: %s", script.failure);

    /* The four Trials boss scenarios: each starts its own level, waits for its opponent kind, measures the fight, wins
     * through the score limit path and reaches the trial results, in that order. */
    static const struct {
        const char *id;
        int level, kind;
    } bosses[] = {
        {"trials-1p-boss-bastille", HARNESS_LEVEL_CATHEDRAL, HARNESS_BOSS_BASTILLE},
        {"trials-1p-boss-mantid", HARNESS_LEVEL_WAREHOUSE, HARNESS_BOSS_MANTID},
        {"trials-1p-boss-fight", HARNESS_LEVEL_AMPHITHEATER, HARNESS_BOSS_BOSS},
        {"trials-1p-boss-talset", HARNESS_LEVEL_STARLIGHT, HARNESS_BOSS_TALSET},
    };
    for (size_t b = 0; b < sizeof bosses / sizeof bosses[0]; ++b) {
        const HarnessScenario *s = harness_scenario_find(bosses[b].id);
        CHECK(s && s->priority == 1 && s->gated && s->suite == HARNESS_SUITE_GAMEPLAY, "%s in the default set", bosses[b].id);
        if (!s) continue;
        CHECK(s->match.level == bosses[b].level && s->match.humans == 1, "%s match", s->id);
        int level_at = -1, boss_at = -1, measure_at = -1, win_at = -1, results_at = -1, boss_steps = 0;
        const int count = (int)harness_scenario_steps(s);
        for (int i = 0; i < count; ++i) {
            const HarnessStep *step = &s->steps[i];
            if (step->kind == HARNESS_STEP_LEVEL && step->arg == bosses[b].level) level_at = i;
            if (step->kind == HARNESS_STEP_BOSS) {
                boss_at = i;
                boss_steps += step->arg == bosses[b].kind;
            }
            if (step->kind == HARNESS_STEP_MEASURE) measure_at = i;
            if (step->kind == HARNESS_STEP_END_ROUND && step->arg == NATIVE_HARNESS_END_WIN) win_at = i;
            if (step->kind == HARNESS_STEP_OWNER && step->arg == HARNESS_OWNER_TRIAL_RESULTS) results_at = i;
        }
        CHECK(boss_steps == 1, "%s waits for its kind %d", s->id, bosses[b].kind);
        CHECK(level_at >= 0 && level_at < boss_at && boss_at < measure_at && measure_at < win_at && win_at < results_at,
              "%s order level %d boss %d measure %d win %d results %d", s->id, level_at, boss_at, measure_at, win_at,
              results_at);
    }

    HarnessStep steps[8];
    int bad = -1;
    CHECK(harness_steps_parse("boss=14", steps, 8, &bad) == 1 && steps[0].kind == HARNESS_STEP_BOSS &&
              steps[0].arg == HARNESS_BOSS_BOSS,
          "boss word");
    CHECK(harness_steps_parse("boss=11", steps, 8, &bad) == -1 && harness_steps_parse("boss=16", steps, 8, &bad) == -1,
          "boss word outside kinds 12 to 15");
}

static void test_runner_list(const char *floors_path, int argc, char **ids)
{
    int defaults = 0;
    for (size_t i = 0; i < harness_scenario_count(); ++i) defaults += harness_scenario(i)->priority == 1;
    CHECK(argc == defaults, "the runner list has %d ids, the catalog's default set %d", argc, defaults);
    for (int i = 0; i < argc && i < defaults; ++i)
        CHECK(!strcmp(ids[i], harness_scenario((size_t)i)->id), "runner id %d is %s, catalog %s", i, ids[i],
              harness_scenario((size_t)i)->id);
    FILE *f = fopen(floors_path, "rb");
    CHECK(f != NULL, "floors %s", floors_path);
    if (!f) return;
    static char text[16384];
    const size_t length = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[length] = 0;
    HarnessFloor floors[64];
    int bad = 0;
    const int count = harness_floors_parse(text, floors, 64, &bad);
    CHECK(count > 0, "floors parse (line %d)", bad);
    for (size_t i = 0; i < harness_scenario_count(); ++i) {
        const HarnessScenario *s = harness_scenario(i);
        if (s->priority == 1 && s->gated)
            CHECK(harness_floor_find(floors, count, s->id) != NULL, "no floor for gated %s", s->id);
    }
    for (int i = 0; i < count; ++i) CHECK(harness_scenario_find(floors[i].scenario) != NULL, "floor for unknown %s",
                                          floors[i].scenario);
}

/* Which player settings slot a match pins to which weapon: every branch of NativeHarness_SeatWeapon. */
static void test_seat_weapon(void)
{
    NativeHarnessMatch quick = {0}, demo = {0};
    quick.start = NATIVE_HARNESS_QUICKPLAY;
    quick.humans = 2;
    demo.start = NATIVE_HARNESS_ATTRACT;
    for (int i = 0; i < NATIVE_HARNESS_SEATS; ++i) quick.loadouts[i] = demo.loadouts[i] = -1;

    CHECK(NativeHarness_SeatWeapon(NULL, 0) == -1, "no match pins nothing");
    CHECK(NativeHarness_SeatWeapon(&quick, -1) == -1 && NativeHarness_SeatWeapon(&quick, 8) == -1, "slots outside 0 to 7");
    for (int s = 0; s < 8; ++s)
        CHECK(NativeHarness_SeatWeapon(&quick, s) == -1 && NativeHarness_SeatWeapon(&demo, s) == -1, "unpinned slot %d", s);

    /* Quickplay: seat 0 pinned to the shotgun (4), human seat 1 pinned, a bot seat never pinned. */
    quick.loadouts[0] = 4;
    quick.loadouts[1] = 6;
    quick.loadouts[2] = 9;
    CHECK(NativeHarness_SeatWeapon(&quick, 0) == 4, "human seat 0 holds the shotgun");
    CHECK(NativeHarness_SeatWeapon(&quick, 1) == 6, "human seat 1 is pinned too");
    CHECK(NativeHarness_SeatWeapon(&quick, 2) == -1, "a quickplay bot seat is not pinned");
    CHECK(NativeHarness_SeatWeapon(&quick, 5) == -1, "a quickplay slot past the humans is not pinned");
    quick.humans = 1;
    CHECK(NativeHarness_SeatWeapon(&quick, 1) == -1, "seat 1 is a bot with one human");
    quick.humans = 6;
    CHECK(NativeHarness_SeatWeapon(&quick, 5) == -1, "human count past the seats never reaches the bot slots");

    /* The attract demo: the bots in slots 4 to 7 keep their loadouts, slots 0 to 3 are not pinned. */
    demo.loadouts[0] = 10;
    demo.loadouts[3] = 18;
    CHECK(NativeHarness_SeatWeapon(&demo, 0) == -1 && NativeHarness_SeatWeapon(&demo, 3) == -1, "demo humans slots");
    CHECK(NativeHarness_SeatWeapon(&demo, 4) == 10 && NativeHarness_SeatWeapon(&demo, 7) == 18, "demo bots pinned");
    CHECK(NativeHarness_SeatWeapon(&demo, 5) == -1, "demo bot with no loadout");
}

/* The seed options: weapons by name or id, the arena by name or id, per seat lists, and the refusals. */
static void test_seeds(void)
{
    char err[128] = "";
    NativeHarnessMatch m = harness_scenario_find("demo-4bot-hopeless")->match;
    CHECK(m.viewports == 0, "a catalog demo asks for no extra views");
    for (int i = 0; i < NATIVE_HARNESS_SEATS; ++i) CHECK(m.loadouts[i] == -1, "catalog loadout %d is unpinned", i);

    /* The ids the cartridge's own weapon names give, read from the running game. */
    CHECK(harness_weapon_find("minigun") == 6 && harness_weapon_find("Minigun") == 6, "minigun by name");
    CHECK(harness_weapon_find("cerebral-bore") == 18 && harness_weapon_find("Cerebral Bore") == 18, "cerebral bore");
    CHECK(harness_weapon_find("razor wind") == 1 && harness_weapon_find("boomerang") == 1, "razor wind");
    CHECK(harness_weapon_find("grenade_launcher") == 10 && harness_weapon_find("grenades") == 10, "grenade launcher");
    CHECK(harness_weapon_find("5") == 5 && harness_weapon_find("21") == 21, "weapon by id");
    CHECK(harness_weapon_find("22") == -1 && harness_weapon_find("-3") == -1, "weapon id range");
    CHECK(harness_weapon_find("no such gun") == -1 && harness_weapon_find("") == -1 && harness_weapon_find(NULL) == -1,
          "unknown weapon");
    for (int w = 0; w < HARNESS_WEAPONS; ++w)
        CHECK(harness_weapon_name(w) && harness_weapon_find(harness_weapon_name(w)) == w, "weapon %d round trips", w);
    CHECK(!harness_weapon_name(-1) && !harness_weapon_name(HARNESS_WEAPONS), "weapon outside");

    CHECK(harness_seed_apply(&m, HARNESS_SEED_LOADOUTS, "grenade-launcher,cerebral-bore,minigun,razor-wind", err, sizeof err),
          "loadouts: %s", err);
    CHECK(m.loadouts[0] == 10 && m.loadouts[1] == 18 && m.loadouts[2] == 6 && m.loadouts[3] == 1, "loadouts seated in order");
    CHECK(harness_seed_apply(&m, HARNESS_SEED_LOADOUTS, "minigun,-", err, sizeof err), "partial loadouts: %s", err);
    CHECK(m.loadouts[0] == 6 && m.loadouts[1] == -1 && m.loadouts[2] == 6 && m.loadouts[3] == 1,
          "a short list leaves the later seats");
    CHECK(!harness_seed_apply(&m, HARNESS_SEED_LOADOUTS, "minigun,nothing", err, sizeof err) && strstr(err, "nothing"),
          "a bad weapon is refused and named: %s", err);
    CHECK(m.loadouts[0] == 6 && m.loadouts[1] == -1, "a refused list changes nothing");
    CHECK(!harness_seed_apply(&m, HARNESS_SEED_LOADOUTS, "1,2,3,4,5", err, sizeof err), "five seats are too many");

    CHECK(harness_seed_apply(&m, HARNESS_SEED_CHARACTERS, "0,3,random,5", err, sizeof err), "characters: %s", err);
    CHECK(m.characters[0] == 0 && m.characters[1] == 3 && m.characters[2] == -1 && m.characters[3] == 5, "characters");
    CHECK(harness_seed_apply(&m, HARNESS_SEED_CHARACTERS, "18,1,2,17", err, sizeof err) && m.characters[0] == 18,
          "any valid character id seats");
    CHECK(!harness_seed_apply(&m, HARNESS_SEED_CHARACTERS, "0,19", err, sizeof err), "character 19 is the random pick");

    CHECK(harness_seed_apply(&m, HARNESS_SEED_ARENA, "hopeless", err, sizeof err) && m.level == 27, "arena by name");
    CHECK(harness_seed_apply(&m, HARNESS_SEED_ARENA, "Proving Grounds", err, sizeof err) && m.level == 0, "arena two words");
    CHECK(harness_seed_apply(&m, HARNESS_SEED_ARENA, "35", err, sizeof err) && m.level == 35, "arena by id");
    CHECK(!harness_seed_apply(&m, HARNESS_SEED_ARENA, "36", err, sizeof err) && m.level == 35, "arena id range");
    CHECK(!harness_seed_apply(&m, HARNESS_SEED_ARENA, "nowhere", err, sizeof err), "unknown arena");

    CHECK(harness_seed_apply(&m, HARNESS_SEED_BOTS, "3", err, sizeof err) && m.bots == 3, "bots");
    CHECK(!harness_seed_apply(&m, HARNESS_SEED_BOTS, "1", err, sizeof err) && m.bots == 3, "bots below the demo's two");
    CHECK(!harness_seed_apply(&m, HARNESS_SEED_BOTS, "5", err, sizeof err), "bots above four");
    CHECK(harness_seed_apply(&m, HARNESS_SEED_VIEWPORTS, "4", err, sizeof err) && m.viewports == 4, "viewports");
    CHECK(harness_seed_apply(&m, HARNESS_SEED_VIEWPORTS, "0", err, sizeof err) && m.viewports == 0, "viewports back to the draw");
    CHECK(!harness_seed_apply(&m, HARNESS_SEED_VIEWPORTS, "5", err, sizeof err), "viewports above four");
    CHECK(!harness_seed_apply(&m, HARNESS_SEED_VIEWPORTS, "x", err, sizeof err), "viewports not a number");
    CHECK(!harness_seed_apply(&m, HARNESS_SEED_BOTS, "", err, sizeof err), "an empty seed");
    CHECK(!harness_seed_apply(NULL, HARNESS_SEED_BOTS, "3", err, sizeof err), "no match");
}

/* Layer 3: the ids CMake registers are the catalog's permutation scenarios, in order, each a Quickplay match of one
 * player count, level and kind, and none in the default set. */
static void test_permutations(int argc, char **ids)
{
    int perms = 0;
    int demos = 0;
    for (size_t i = 0; i < harness_scenario_count(); ++i) {
        const HarnessScenario *s = harness_scenario(i);
        if (harness_scenario_layer(s) == HARNESS_LAYER_PERMUTATION) {
            ++perms;
            if (strncmp(s->id, "match-", 6) != 0) ++demos;
        }
    }
    CHECK(argc == perms - demos, "CMake lists %d permutations, the catalog has %d", argc, perms - demos);
    int seen = 0;
    for (int i = 0; i < argc; ++i) {
        const HarnessScenario *s = harness_scenario_find(ids[i]);
        CHECK(s != NULL, "permutation %s is in the catalog", ids[i]);
        if (!s) continue;
        ++seen;
        CHECK(harness_scenario_layer(s) == HARNESS_LAYER_PERMUTATION && !s->gated, "%s is a permutation", ids[i]);
        CHECK(s->match.start == NATIVE_HARNESS_QUICKPLAY && s->match.humans >= 1 && s->match.humans <= 4 &&
                  (s->match.kind == 1 || s->match.kind == 2),
              "%s match", ids[i]);
        char want[32];
        snprintf(want, sizeof want, "match-%dp", s->match.humans);
        CHECK(!strncmp(ids[i], want, strlen(want)), "%s id names its player count", ids[i]);
    }
    CHECK(seen == argc, "every permutation id found");
    /* Every level, player count and kind appears once. */
    int combos[HARNESS_LEVELS][5][3] = {{{0}}};
    for (size_t i = 0; i < harness_scenario_count(); ++i) {
        const HarnessScenario *s = harness_scenario(i);
        if (harness_scenario_layer(s) == HARNESS_LAYER_PERMUTATION && !strncmp(s->id, "match-", 6)) ++combos[s->match.level][s->match.humans][s->match.kind];
    }
    for (int l = 0; l < HARNESS_LEVELS; ++l)
        for (int h = 1; h <= 4; ++h)
            for (int k = 1; k <= 2; ++k) CHECK(combos[l][h][k] == 1, "level %d, %d players, kind %d once", l, h, k);
}

/* The frozen picture check: pictures of one game frame under the pause must read alike, at any count of pictures. */
static void test_frozen(void)
{
    static const int rates[] = {1, 2, 3, 5, 24, 83, 1000};
    for (size_t r = 0; r < sizeof rates / sizeof *rates; ++r) {
        HarnessFrozen frozen = {0};
        for (uint64_t frame = 1; frame <= 5; ++frame)
            for (int shown = 0; shown < rates[r]; ++shown)
                CHECK(!harness_frozen_note(&frozen, frame, 1, 0x1000u + frame), "rate %d frozen frame %llu", rates[r],
                      (unsigned long long)frame);
        CHECK(frozen.presents == 5u * (uint64_t)rates[r], "rate %d presents", rates[r]);
        CHECK(frozen.compared == 5u * (uint64_t)(rates[r] - 1), "rate %d compared", rates[r]);
        CHECK(frozen.flickers == 0, "rate %d no flicker", rates[r]);
    }
    HarnessFrozen frozen = {0};
    CHECK(!harness_frozen_note(&frozen, 7, 1, 0xaa), "first picture");
    CHECK(!harness_frozen_note(&frozen, 7, 1, 0xaa), "same picture");
    CHECK(harness_frozen_note(&frozen, 7, 1, 0xab), "one pixel set differs inside one game frame");
    CHECK(!harness_frozen_note(&frozen, 7, 1, 0xab), "the flicker is the difference with the picture before");
    CHECK(frozen.flickers == 1 && frozen.compared == 3 && frozen.presents == 4, "counts");
    CHECK(!harness_frozen_note(&frozen, 8, 1, 0xcc), "a new game frame may differ");
    CHECK(!harness_frozen_note(&frozen, 8, 0, 0xdd), "a picture with no pause is not checked");
    CHECK(!harness_frozen_note(&frozen, 8, 1, 0xee), "a pause starts again after a picture with none");
    CHECK(frozen.presents == 6 && frozen.flickers == 1, "unpaused pictures count nothing");
}

/* The harness's demos and seeds are the engine's MatchSpec: one source drives the demos and the console commands. */
static void test_match_spec(void)
{
    Com_MatchSpec spec, back;
    NativeHarnessMatch match;
    char err[128];
    for (size_t i = 0; i < harness_demo_count(); ++i) {
        const HarnessDemo *d = harness_demo(i);
        CHECK(Com_MatchSpecDemo(i, &spec) && spec.bots == d->bots && spec.map == d->level && !spec.players,
              "demo %zu is the spec's demo", i);
        NativeMatch_FromSpec(&match, &spec);
        CHECK(match.start == NATIVE_HARNESS_ATTRACT && match.bots == d->bots && match.level == d->level &&
                  match.kind == HARNESS_DEMO_KIND && match.humans == 0,
              "demo %zu runs as the harness's attract match", i);
        NativeMatch_ToSpec(&back, &match);
        CHECK(!memcmp(&spec, &back, sizeof spec), "demo %zu survives the round trip", i);
    }
    /* A seed applied through the harness flags and through the spec lands in the same match. */
    Com_MatchSpecDefault(&spec);
    CHECK(Com_MatchSpecParse(&spec, "map=cathedral players=2 bots=2 weapons=minigun,-,shotgun chars=0,3", err, sizeof err),
          "spec text: %s", err);
    NativeMatch_FromSpec(&match, &spec);
    CHECK(match.start == NATIVE_HARNESS_QUICKPLAY && match.humans == 2 && match.level == HARNESS_LEVEL_CATHEDRAL &&
              match.loadouts[0] == 6 && match.loadouts[1] == -1 && match.loadouts[2] == 4 && match.characters[1] == 3,
          "a Quickplay spec seats a Quickplay match");
    Com_MatchSpec base;
    NativeHarnessMatch seeded;
    Com_MatchSpecDefault(&base);
    base.players = 2;
    base.bots = 2;
    NativeMatch_FromSpec(&seeded, &base);
    CHECK(harness_seed_apply(&seeded, HARNESS_SEED_ARENA, "cathedral", err, sizeof err) &&
              harness_seed_apply(&seeded, HARNESS_SEED_LOADOUTS, "minigun,-,shotgun", err, sizeof err) &&
              harness_seed_apply(&seeded, HARNESS_SEED_CHARACTERS, "0,3", err, sizeof err) &&
              !memcmp(&seeded, &match, sizeof match),
          "the harness flags give the spec's match");
    /* The console loader's request: one pending match, taken once, only from a screen the cartridge starts it from. */
    NativeHarnessMatch taken;
    Com_MatchSpec invalid = spec;
    invalid.map = 99;
    CHECK(!NativeConsole_MatchPending() && !NativeConsole_TakeMatch(NATIVE_MATCH_OWNER_MAIN_MENU, &taken),
          "no request, nothing to take");
    CHECK(!NativeConsole_RequestMatch(&invalid, err, sizeof err) && strstr(err, "arena") && !NativeConsole_MatchPending(),
          "an invalid spec is refused and queues nothing");
    CHECK(NativeConsole_RequestMatch(&spec, err, sizeof err) && NativeConsole_MatchPending(), "a valid spec queues");
    CHECK(!NativeConsole_TakeMatch(HARNESS_OWNER_PAUSE_ROOT, &taken) && NativeConsole_MatchPending(),
          "a Quickplay request waits out every screen but the main menu");
    CHECK(!NativeConsole_TakeMatch(NATIVE_MATCH_OWNER_PRESS_ANY_BUTTON, &taken), "and Press Any Button");
    CHECK(NativeConsole_TakeMatch(NATIVE_MATCH_OWNER_MAIN_MENU, &taken) && !memcmp(&taken, &match, sizeof match) &&
              !NativeConsole_MatchPending() && !NativeConsole_TakeMatch(NATIVE_MATCH_OWNER_MAIN_MENU, &taken),
          "the main menu takes the match once, as the spec seats it");
    CHECK(Com_MatchSpecDemo(2, &spec) && NativeConsole_RequestMatch(&spec, err, sizeof err) &&
              NativeConsole_TakeMatch(NATIVE_MATCH_OWNER_PRESS_ANY_BUTTON, &taken) &&
              taken.start == NATIVE_HARNESS_ATTRACT && taken.level == 27 && taken.bots == 2,
          "a demo also starts from Press Any Button");
    CHECK(NativeConsole_RequestMatch(&spec, err, sizeof err) && (NativeConsole_CancelMatch(), !NativeConsole_MatchPending()) &&
              !NativeConsole_TakeMatch(NATIVE_MATCH_OWNER_MAIN_MENU, &taken),
          "a cancelled request never starts");
    Com_MatchSpecDefault(&spec);
    spec.map = 9;
    CHECK(NativeConsole_RequestMatch(&spec, err, sizeof err) && (spec.map = 10, NativeConsole_RequestMatch(&spec, err, sizeof err)) &&
              NativeConsole_TakeMatch(NATIVE_MATCH_OWNER_MAIN_MENU, &taken) && taken.level == 10,
          "a newer request replaces one that has not started");
}

/* The console step and the seated check of the script player, against a fake game that seats what it is told. */
static void test_console_steps(void)
{
    static const HarnessStep steps[] = {
        {HARNESS_STEP_CONSOLE, 1, 0, 0, 20, "mode fragtag"},
        {HARNESS_STEP_CONSOLE, 1, 0, 0, 20, "map cathedral"},
        {HARNESS_STEP_SEATED, 1, 0, 0, 50, "seated"},
        {HARNESS_STEP_END, 0, 0, 0, 0, "end"},
    };
    HarnessScenario scenario = *harness_scenario_find("console-quickplay-3p-cathedral");
    scenario.steps = steps;
    HarnessScript script;
    HarnessPad pads[HARNESS_PADS];
    HarnessView view = {HARNESS_OWNER_MAIN_MENU, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0};
    harness_script_begin(&script, &scenario);
    harness_script_poll(&script, &view, pads);
    CHECK(script.console_requested && !strcmp(script.console_text, "mode fragtag") && script.step == 0,
          "the first poll asks for the first line and waits");
    harness_script_poll(&script, &view, pads);
    CHECK(script.console_requested && script.step == 0, "an untaken line holds the script");
    script.console_requested = 0;
    harness_script_poll(&script, &view, pads);
    CHECK(script.console_requested && !strcmp(script.console_text, "map cathedral"),
          "a taken line passes and the next one is asked in the same poll");
    script.console_requested = 0;
    harness_script_poll(&script, &view, pads);
    CHECK(script.status == HARNESS_RUNNING && script.step == 2, "then the script waits for a seated match");
    /* A match that is not the scenario's fails, naming both. */
    view.seated_known = 1;
    view.seated_humans = 2, view.seated_bots = 2, view.seated_level = 4, view.seated_kind = 1;
    harness_script_poll(&script, &view, pads);
    CHECK(script.status == HARNESS_FAILED && strstr(script.failure, "seated 2 humans and 2 bots on level 4") &&
              strstr(script.failure, "not 3, 1, 4 and 1"),
          "wrong humans: %s", script.failure);
    /* The same match passes, and the mode only counts for Quickplay. */
    for (int wrong = 0; wrong < 4; ++wrong) {
        harness_script_begin(&script, &scenario);
        script.step = 2;
        view.seated_humans = 3, view.seated_bots = 1, view.seated_level = wrong == 1 ? 27 : 4;
        view.seated_kind = wrong == 2 ? 2 : 1;
        harness_script_poll(&script, &view, pads);
        CHECK((wrong == 0 || wrong == 3) ? script.status == HARNESS_PASSED
                                          : script.status == HARNESS_FAILED,
              "seated check %d: %s", wrong, script.failure);
    }
    HarnessScenario demo = *harness_scenario_find("console-demo-3bot-stronghold");
    demo.steps = steps;
    harness_script_begin(&script, &demo);
    script.step = 2;
    view.seated_humans = 0, view.seated_bots = 3, view.seated_level = 33, view.seated_kind = 99;
    harness_script_poll(&script, &view, pads);
    CHECK(script.status == HARNESS_PASSED, "a demo's mode is not compared: %s", script.failure);
    /* No match ever seated is a timeout naming it. */
    harness_script_begin(&script, &scenario);
    script.step = 2;
    HarnessView none = {HARNESS_OWNER_MAIN_MENU, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0};
    for (int i = 0; i < 100 && script.status == HARNESS_RUNNING; ++i) harness_script_poll(&script, &none, pads);
    CHECK(script.status == HARNESS_FAILED && strstr(script.failure, "seated no match"), "never seated: %s", script.failure);
    /* A line nobody takes is a failure, not a hang. */
    harness_script_begin(&script, &scenario);
    for (int i = 0; i < 100 && script.status == HARNESS_RUNNING; ++i) harness_script_poll(&script, &none, pads);
    CHECK(script.status == HARNESS_FAILED && strstr(script.failure, "console line was not taken"), "untaken: %s",
          script.failure);
    int bad = -1;
    HarnessStep words[4];
    CHECK(harness_steps_parse("owner=3 seated", words, 4, &bad) == 2 && words[1].kind == HARNESS_STEP_SEATED,
          "the seated word parses");
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: test_harness <fps-floors.txt> <default scenario id>...\n");
        return 2;
    }
    test_catalog();
    test_seeds();
    test_seat_weapon();
    test_match_spec();
    test_console_steps();
    test_stats();
    test_frozen();
    test_script();
    test_pause_screen_size();
    test_boss_step();
    int defaults = argc - 2;
    for (int i = 2; i < argc; ++i)
        if (!strcmp(argv[i], "--permutations")) defaults = i - 2;
    test_runner_list(argv[1], defaults, argv + 2);
    test_permutations(defaults + 3 <= argc ? argc - defaults - 3 : 0, argv + defaults + 3);
    if (failures) fprintf(stderr, "%d checks failed\n", failures);
    return failures != 0;
}
