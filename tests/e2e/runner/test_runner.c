/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scenario runner's pure parts (code/client): the catalog against the cartridge's demo tables, the frame time
 * statistics and the floor policy, and the script player against a fake game that shows the screens a script waits on.
 *   test_runner <fps-floors.txt> <default scenario id>...
 * The ids are the ones tests/e2e/runner/CMakeLists.txt runs: they must be exactly the catalog's default set, and the policy
 * must hold a floor for each gated one. */
#include "cl_runner_catalog.h"
#include "cl_runner_match.h"
#include "cl_runner_script.h"
#include "cl_runner_stats.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;

#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 3, 4)))
#endif
static void check_fail(const char *file, int line, const char *fmt, ...)
{
    va_list ap;
    (void)fprintf(stderr, "FAIL %s:%d: ", file, line);
    va_start(ap, fmt);
    (void)vfprintf(stderr, fmt, ap);
    va_end(ap);
    (void)fputc('\n', stderr);
    ++failures;
}

#define CHECK(cond, ...)                                                                                              \
    do {                                                                                                              \
        if (!(cond)) check_fail(__FILE__, __LINE__, __VA_ARGS__);                                                     \
    } while (0)

/* The bits of mask that are set in bits, as unsigned operands: the runner's masks are enum constants. */
static unsigned bits_of(unsigned bits, unsigned mask) { return bits & mask; }

static void test_catalog(void)
{
    CHECK(runner_level_name(RUNNER_LEVEL_HOPELESS) && !strcmp(runner_level_name(27), "HOPELESS"), "level 27");
    CHECK(!strcmp(runner_level_name(0), "PROVING GROUNDS") && !strcmp(runner_level_name(35), "STARLIGHT"), "ends");
    CHECK(!runner_level_name(-1) && !runner_level_name(RUNNER_LEVELS), "outside");
    /* Random_SetupRandomTeams: 2 + rand % 3 bots on {0, 3, 27, 1} from characters {0, 3, 8, 5}. */
    static const int levels[] = {0, 3, 27, 1}, characters[] = {0, 3, 8, 5};
    for (int i = 0; i < RUNNER_DEMO_LEVELS; ++i) CHECK(runner_demo_level(i) == levels[i], "demo level %d", i);
    for (int i = 0; i < RUNNER_DEMO_CHARACTERS; ++i)
        CHECK(runner_demo_character(i) == characters[i], "demo character %d", i);
    CHECK(runner_demo_count() == (size_t)(RUNNER_DEMO_BOTS_MAX - RUNNER_DEMO_BOTS_MIN + 1) * (size_t)RUNNER_DEMO_LEVELS,
          "demos");
    for (size_t i = 0; i < runner_demo_count(); ++i) {
        const RunnerDemo *d = runner_demo(i);
        CHECK(d != NULL, "demo %zu exists", i);
        if (!d) continue;
        CHECK(d->id == (int)i, "demo %zu index", i);
        CHECK(d->bots == RUNNER_DEMO_BOTS_MIN + (int)i / RUNNER_DEMO_LEVELS, "demo %zu bots", i);
        CHECK(d->level == levels[i % RUNNER_DEMO_LEVELS], "demo %zu level", i);
    }
    int seen_default = 0;
    for (size_t i = 0; i < runner_scenario_count(); ++i) {
        const RunnerScenario *s = runner_scenario(i);
        CHECK(runner_scenario_find(s->id) == s, "%s unique", s->id);
        CHECK(s->priority == 1 || s->priority == 2, "%s priority", s->id);
        /* The default set comes first, so the list and the runner agree on its order. */
        if (s->priority == 1) {
            CHECK(seen_default == (int)i, "%s default set first", s->id);
            ++seen_default;
        }
        CHECK(runner_scenario_steps(s) > 0, "%s has steps", s->id);
        /* A plain display name, apart from the stable key: words a player reads, in title case, and none shared. */
        CHECK(s->name != NULL, "%s has a name", s->id);
        if (!s->name) continue;
        CHECK((s->name[0] >= 'A' && s->name[0] <= 'Z') || (s->name[0] >= '0' && s->name[0] <= '9'),
              "%s has a name that starts with a capital or a number", s->id);
        CHECK(strchr(s->name, ' ') && !strchr(s->name, '-') && strcmp(s->name, s->id) != 0, "%s name is plain words",
              s->id);
        for (size_t other = 0; other < i; ++other)
            CHECK(strcmp(runner_scenario(other)->name, s->name), "%s name is its own", s->id);
        CHECK(s->speed == 0 || s->speed == 1, "%s speed", s->id);
        /* Unpaced, each of its 1200 ticks of combat draws a picture of four views, which a software renderer cannot do in time. */
        if (!strcmp(s->id, "cheats-4p-random")) CHECK(s->speed == 1, "%s is paced in real time", s->id);
        const RunnerMatch *m = &s->match;
        CHECK(runner_level_name(m->level) != NULL, "%s level", s->id);
        if (m->start == RUNNER_ATTRACT) {
            CHECK(m->humans == 0 && m->bots >= RUNNER_DEMO_BOTS_MIN && m->bots <= RUNNER_DEMO_BOTS_MAX, "%s bots",
                  s->id);
        } else {
            CHECK(m->humans >= 1 && m->humans <= 4 && m->bots == 4 - m->humans, "%s seats", s->id);
        }
        /* A gated scenario measures: it has a MEASURE step. */
        int measures = 0;
        for (size_t k = 0; k < runner_scenario_steps(s); ++k) measures += s->steps[k].kind == RUNNER_STEP_MEASURE;
        CHECK(!s->gated || measures == 1, "%s measures once", s->id);
    }
    CHECK(!runner_scenario_find("no-such-scenario"), "unknown id");
    /* The trouble level leads, with every player count. */
    CHECK(!strcmp(runner_scenario(0)->id, "4bot-demo-hopeless"), "first scenario");
    for (int humans = 1; humans <= 4; ++humans) {
        char id[40];
        if (humans == 1)
            snprintf(id, sizeof id, "1p-hopeless");
        else
            snprintf(id, sizeof id, "%dp-splitscreen-hopeless", humans);
        const RunnerScenario *s = runner_scenario_find(id);
        CHECK(s && s->priority == 1 && s->gated && s->match.humans == humans && s->match.level == 27, "%s", id);
    }
}

static void test_stats(void)
{
    uint32_t storage[1000];
    RunnerFrames frames;
    RunnerStats stats;
    runner_frames_init(&frames, storage, 1000);
    CHECK(!runner_stats_compute(&frames, &stats) && stats.frames == 0, "no frames");
    /* 990 frames of 10 ms, 10 of 40 ms: min 25 FPS, p1 at the 99th percentile, median 100. */
    for (int i = 0; i < 1000; ++i) runner_frames_add(&frames, i % 100 == 7 ? 40000000ull : 10000000ull);
    runner_frames_add(&frames, 10000000ull);
    CHECK(frames.dropped == 1, "capacity");
    CHECK(runner_stats_compute(&frames, &stats), "stats");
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
    RunnerFrames slow;
    RunnerStats slow_stats;
    runner_frames_init(&slow, slow_storage, 100);
    for (int i = 0; i < 100; ++i) runner_frames_add(&slow, i % 5 == 0 ? 40000000ull : 10000000ull);
    CHECK(runner_stats_compute(&slow, &slow_stats), "slow stats");
    CHECK(slow_stats.p10_fps > 24.99 && slow_stats.p10_fps < 25.01 && slow_stats.p90_ms > 39.99 &&
              slow_stats.p90_ms < 40.01,
          "slow p10 %f p90 %f", slow_stats.p10_fps, slow_stats.p90_ms);
    char json[1024] = {0};
    FILE *memory = tmpfile();
    CHECK(memory != NULL, "tmpfile");
    if (memory) {
        runner_json_stats(memory, &slow_stats);
        CHECK(fseek(memory, 0, SEEK_SET) == 0, "seek stats json");
        const size_t n = fread(json, 1, sizeof json - 1, memory);
        CHECK(fclose(memory) == 0, "close stats json");
        CHECK(n > 0 && strstr(json, "\"p10_fps\": 25.00") && strstr(json, "\"p90_ms\": 40.000") &&
                  strstr(json, "\"min_fps\""),
              "json %s", json);
    }

    /* 980 pictures of 2 ms and 20 of 10 ms: max 10, p99 at rank 990 is 10, mean 2.16. The JSON lists the values in
     * picture order before the series is sorted for its numbers. */
    float series_storage[1000];
    RunnerSeries series;
    RunnerSeriesStats series_stats;
    runner_series_init(&series, series_storage, 1000);
    CHECK(!runner_series_compute(&series, &series_stats) && series_stats.frames == 0, "no series values");
    for (int i = 0; i < 1000; ++i) runner_series_add(&series, i % 50 == 3 ? 10.0 : 2.0);
    runner_series_add(&series, 5.0);
    CHECK(series.dropped == 1, "series capacity");
    char series_json[16384] = {0};
    FILE *series_memory = tmpfile();
    CHECK(series_memory != NULL, "series tmpfile");
    if (series_memory) {
        runner_json_series(series_memory, &series);
        CHECK(fseek(series_memory, 0, SEEK_SET) == 0, "seek series json");
        const size_t n = fread(series_json, 1, sizeof series_json - 1, series_memory);
        CHECK(fclose(series_memory) == 0, "close series json");
        CHECK(n > 0 && strstr(series_json, "{\"values\": [2.000, 2.000, 2.000, 10.000, 2.000") &&
                  strstr(series_json, "\"frames\": 1000, \"max_ms\": 10.000, \"p99_ms\": 10.000, \"mean_ms\": 2.160}"),
              "series json tail %s", n > 120 ? series_json + n - 120 : series_json);
    }
    CHECK(runner_series_compute(&series, &series_stats) && series_stats.max_ms > 9.99 && series_stats.p99_ms > 9.99 &&
              series_stats.mean_ms > 2.159 && series_stats.mean_ms < 2.161,
          "series stats max %f p99 %f mean %f", series_stats.max_ms, series_stats.p99_ms, series_stats.mean_ms);

    RunnerFloor floors[4];
    int bad = 0;
    CHECK(runner_floors_parse("# policy\n\n4p-splitscreen-hopeless 20 24\n  4bot-demo-hopeless 30.5 31\n", floors, 4, &bad) == 2,
          "floors");
    const RunnerFloor *floor = runner_floor_find(floors, 2, "4p-splitscreen-hopeless");
    CHECK(floor && floor->min_fps == 20 && floor->p1_fps == 24, "floor values");
    CHECK(floor && runner_floor_met(floor, &stats), "met");
    const RunnerFloor *higher = runner_floor_find(floors, 2, "4bot-demo-hopeless");
    CHECK(higher && !runner_floor_met(higher, &stats), "not met");
    CHECK(!runner_floor_find(floors, 2, "menus"), "no floor");
    CHECK(runner_floors_parse("a 1 2\nb 3\n", floors, 4, &bad) == -1 && bad == 2, "short line %d", bad);
    CHECK(runner_floors_parse("a 5 2\n", floors, 4, &bad) == -1 && bad == 1, "p1 under min");
    CHECK(runner_floors_parse("a 1 2 x\n", floors, 4, &bad) == -1, "trailing word");
}

/* A fake game: the title until START, then the main menu; a match once asked for; the results when time runs out. */
typedef struct {
    RunnerView view;
    int start_presses, requested, polls_in_match;
    unsigned held; /* the buttons of the poll before: screens act on a press, not on a held button */
    int row;       /* the main menu's focused row, 1 based */
} FakeGame;

static void fake_step(FakeGame *g, RunnerScript *s, const RunnerPad pads[RUNNER_PADS])
{
    const unsigned pressed = pads[0].buttons & ~g->held;
    g->held = pads[0].buttons;
    if (g->view.owner == RUNNER_OWNER_PRESS_ANY_BUTTON && bits_of(pressed, RUNNER_START)) {
        ++g->start_presses;
        g->view.owner = RUNNER_OWNER_MAIN_MENU;
    }
    if (s->match_requested && g->view.owner == RUNNER_OWNER_MAIN_MENU) {
        s->match_requested = 0;
        g->requested = 1;
        g->view.owner = RUNNER_OWNER_OPTIONS_TRANSITION; /* the Quickmatch match notice */
    } else if (g->view.owner == RUNNER_OWNER_OPTIONS_TRANSITION && bits_of(pressed, RUNNER_A)) {
        g->view.owner = RUNNER_OWNER_NONE;
        g->view.match = 1;
    }
    if (g->view.match && (s->round_end_requested == RUNNER_END_TIME_UP || ++g->polls_in_match == 5000)) {
        s->round_end_requested = RUNNER_END_NONE;
        g->view.match = 0;
        g->view.owner = RUNNER_OWNER_RESULTS;
        g->row = 1;
    }
    /* Quickmatch results focus Continue, which opens the notice of another match. Quit to its right returns to the main
     * menu. */
    if (g->view.owner == RUNNER_OWNER_RESULTS && bits_of(pressed, RUNNER_DR)) {
        g->row = 2;
    } else if (g->view.owner == RUNNER_OWNER_RESULTS && bits_of(pressed, RUNNER_A) && g->row == 1) {
        g->view.owner = RUNNER_OWNER_OPTIONS_TRANSITION;
    } else if (g->view.owner == RUNNER_OWNER_RESULTS && bits_of(pressed, RUNNER_A) && g->row == 2) {
        g->view.owner = RUNNER_OWNER_MAIN_MENU;
        g->row = 1;
    } else if (g->view.owner == RUNNER_OWNER_MAIN_MENU && bits_of(pressed, RUNNER_DD)) {
        ++g->row;
    } else if (g->view.owner == RUNNER_OWNER_MAIN_MENU && bits_of(pressed, RUNNER_A) && g->row == 3) {
        g->view.owner = RUNNER_OWNER_PLAYER_STATS;
    } else if (g->view.owner == RUNNER_OWNER_PLAYER_STATS && bits_of(pressed, RUNNER_B)) {
        g->view.owner = RUNNER_OWNER_MAIN_MENU;
    }
}

/* The bots step passes on the count it names and fails at once on another one, or with no match. */
static void test_bots_step(void)
{
    static const RunnerStep steps[] = {
        {RUNNER_STEP_BOTS, 1, 0, 1, 0, "one bot"},
        {RUNNER_STEP_END, 0, 0, 0, 0, "end"},
    };
    static const RunnerScenario scenario = {.id = "bots", .steps = steps};
    for (int bots = 0; bots < 4; ++bots) {
        for (int match = 0; match < 2; ++match) {
            RunnerScript script;
            RunnerPad pads[RUNNER_PADS];
            const RunnerView view = {.owner = RUNNER_OWNER_NONE, .match = match, .level = 3, .bots = bots};
            runner_script_begin(&script, &scenario);
            runner_script_poll(&script, &view, pads);
            const int good = match && bots == 1;
            CHECK(script.status == (good ? RUNNER_PASSED : RUNNER_FAILED), "%d bots, match %d: %s", bots, match, script.failure);
            CHECK(good || strstr(script.failure, "not 1"), "the failure names the count: %s", script.failure);
        }
    }
    RunnerStep words[2];
    int bad = 0;
    CHECK(runner_steps_parse("bots=2", words, 2, &bad) == 1 && words[0].kind == RUNNER_STEP_BOTS && words[0].arg == 2,
          "the bots word parses");
}

static void test_script(void)
{
    /* The results scenario against the fake game runs to its end with one START and one match. */
    const RunnerScenario *results = runner_scenario_find("match-results-1p");
    CHECK(results != NULL, "results scenario");
    if (!results) return;
    RunnerScript script;
    RunnerPad pads[RUNNER_PADS];
    FakeGame game = {.view = {.owner = RUNNER_OWNER_MAIN_MENU, .match = 0, .level = -1}, .row = 1};
    runner_script_begin(&script, results);
    int starts_in_match = 0;
    for (int i = 0; i < 100000 && script.status == RUNNER_RUNNING; ++i) {
        runner_script_poll(&script, &game.view, pads);
        for (int p = 0; p < RUNNER_PADS; ++p) starts_in_match += game.view.match && bits_of(pads[p].buttons, RUNNER_START);
        fake_step(&game, &script, pads);
    }
    CHECK(script.status == RUNNER_PASSED, "results passed: %s", script.failure);
    CHECK(game.start_presses == 0 && game.requested == 1, "no title press %d, one match %d", game.start_presses,
          game.requested);
    CHECK(starts_in_match == 0, "combat never pauses");
    CHECK(runner_script_visited(&script, RUNNER_OWNER_RESULTS) && runner_script_visited(&script, RUNNER_OWNER_PLAYER_STATS),
          "results and stats visited");
    CHECK(script.traced >= 5, "trace %zu", script.traced);

    /* A screen that never comes is a failure naming the step, not a hang. */
    FakeGame stuck = {.view = {.owner = RUNNER_OWNER_NONE, .match = 0, .level = -1}, .row = 1};
    runner_script_begin(&script, results);
    for (int i = 0; i < 100000 && script.status == RUNNER_RUNNING; ++i) runner_script_poll(&script, &stuck.view, pads);
    CHECK(script.status == RUNNER_FAILED && strstr(script.failure, "step 1") && strstr(script.failure, "timed out"),
          "timeout: %s", script.failure);

    /* A measured window raises the flag only while it lasts, and a demo is measured on neutral pads. */
    const RunnerScenario *demo = runner_scenario_find("4bot-demo-hopeless");
    CHECK(demo != NULL, "demo scenario");
    if (!demo) return;
    FakeGame title = {.view = {.owner = RUNNER_OWNER_MAIN_MENU, .match = 0, .level = -1}, .row = 1};
    runner_script_begin(&script, demo);
    int measured = 0, pressed = 0;
    for (int i = 0; i < 100000 && script.status == RUNNER_RUNNING; ++i) {
        runner_script_poll(&script, &title.view, pads);
        measured += script.measuring;
        for (int p = 0; p < RUNNER_PADS; ++p) pressed += title.view.match && pads[p].buttons != 0;
        if (script.match_requested) {
            script.match_requested = 0;
            title.view.owner = RUNNER_OWNER_NONE;
            title.view.match = 1;
        }
    }
    CHECK(script.status == RUNNER_PASSED, "demo passed: %s", script.failure);
    CHECK(measured == 600, "measured polls %d", measured);
    CHECK(pressed == 0, "the demo is never pressed out of");
    CHECK(!script.measuring, "flag down after the window");

    /* An advance answers every prompt on the way with taps, each a fresh press, and stops on its target. */
    static const RunnerStep advance_steps[] = {
        {RUNNER_STEP_ADVANCE, 1, RUNNER_A, RUNNER_OWNER_CHARACTER_SELECT, 400, "advance"},
        {RUNNER_STEP_END, 0, 0, 0, 0, "end"},
    };
    RunnerScenario advance = *results;
    advance.steps = advance_steps;
    RunnerView prompt = {.owner = RUNNER_OWNER_CHOICE, .level = -1};
    unsigned held = 0;
    int taps = 0, after = 0;
    runner_script_begin(&script, &advance);
    for (int i = 0; i < 1000 && script.status == RUNNER_RUNNING; ++i) {
        runner_script_poll(&script, &prompt, pads);
        after += prompt.owner == RUNNER_OWNER_CHARACTER_SELECT && pads[0].buttons != 0;
        if (bits_of(pads[0].buttons & ~held, RUNNER_A)) ++taps;
        held = pads[0].buttons;
        if (taps == 2) prompt.owner = RUNNER_OWNER_CHARACTER_SELECT; /* two prompts, then the screen */
    }
    CHECK(script.status == RUNNER_PASSED && taps == 2 && after == 0, "advance %d taps, %d after", taps, after);

    /* A measured sweep taps in quick order or rests between its taps, and counts every frame of both. */
    const RunnerStep sweep_steps[] = {
        {RUNNER_STEP_MEASURE, 1, RUNNER_DD, RUNNER_MEASURE_TAP, 5 * RUNNER_TAP_POLLS, "flick"},
        {RUNNER_STEP_MEASURE, 1, RUNNER_DD, RUNNER_MEASURE_REST, 3 * RUNNER_REST_POLLS, "rest"},
        {RUNNER_STEP_END, 0, 0, 0, 0, "end"},
    };
    RunnerScenario sweep = *results;
    sweep.steps = sweep_steps;
    int swept = 0, longest = 0, gap = 0;
    held = 0;
    taps = 0;
    runner_script_begin(&script, &sweep);
    for (int i = 0; i < 1000 && script.status == RUNNER_RUNNING; ++i) {
        runner_script_poll(&script, &prompt, pads);
        swept += script.measuring;
        const int tapped = (pads[0].buttons & ~held & (unsigned)RUNNER_DD) != 0;
        taps += tapped;
        gap = tapped ? 0 : gap + 1;
        longest = gap > longest && script.status == RUNNER_RUNNING ? gap : longest;
        held = pads[0].buttons;
    }
    CHECK(script.status == RUNNER_PASSED && taps == 8 && longest == RUNNER_REST_POLLS - 1 &&
              swept >= 5 * RUNNER_TAP_POLLS + 3 * RUNNER_REST_POLLS - 1,
          "sweep %d taps, longest rest %d, %d polls measured", taps, longest, swept);

    /* Steps as words. */
    RunnerStep steps[32];
    int bad = -1;
    const int n = runner_steps_parse(" owner=24 press=START owner=3 press=DD+A@3 stick=-10,20:5 idle=4 combat=10 "
                                      "measure=5 start cheats timeup win match=1 ", steps, 32, &bad);
    CHECK(n == 13, "parsed %d (bad %d)", n, bad);
    if (n == 13) {
        CHECK(steps[0].kind == RUNNER_STEP_OWNER && steps[0].arg == 24, "owner");
        CHECK(steps[1].kind == RUNNER_STEP_PRESS && steps[1].buttons == RUNNER_START && steps[1].pads == 1, "press");
        CHECK(steps[3].buttons == ((unsigned)RUNNER_DD | (unsigned)RUNNER_A) && steps[3].pads == 3, "press mask");
        CHECK(steps[4].kind == RUNNER_STEP_STICK && (int8_t)((unsigned)steps[4].arg >> 8U) == -10 &&
                  (int8_t)bits_of((unsigned)steps[4].arg, 0xffU) == 20 && steps[4].polls == 5,
              "stick");
        CHECK(steps[10].kind == RUNNER_STEP_END_ROUND && steps[10].arg == RUNNER_END_TIME_UP, "timeup");
        CHECK(steps[11].arg == RUNNER_END_WIN && steps[12].kind == RUNNER_STEP_MATCH, "win, match");
        CHECK(steps[13].kind == RUNNER_STEP_END, "end appended");
    }
    CHECK(runner_steps_parse("idle=3 press=FOO", steps, 32, &bad) == -1 && bad == 1, "unknown button at %d", bad);
    CHECK(runner_steps_parse("press=A@0", steps, 32, &bad) == -1, "empty mask");
    CHECK(runner_steps_parse("idle=3 idle=3", steps, 2, &bad) == -1, "no room for the end");
    CHECK(runner_steps_parse("level=4", steps, 32, &bad) == 1 && steps[0].kind == RUNNER_STEP_LEVEL &&
              steps[0].arg == RUNNER_LEVEL_CATHEDRAL,
          "level word");
    CHECK(runner_steps_parse("level=36", steps, 32, &bad) == -1 && runner_steps_parse("level=-1", steps, 32, &bad) == -1,
          "level outside the cartridge's ids");

    /* A level step waits for a match on that level: another level, or the level id while no match runs, does not reach it. */
    static const RunnerStep level_steps[] = {
        {RUNNER_STEP_LEVEL, 1, 0, RUNNER_LEVEL_CATHEDRAL, 50, "CATHEDRAL"},
        {RUNNER_STEP_END, 0, 0, 0, 0, "end"},
    };
    RunnerScenario level = *results;
    level.steps = level_steps;
    RunnerView playing = {.owner = RUNNER_OWNER_NONE, .match = 1};
    runner_script_begin(&script, &level);
    for (int i = 0; i < 10; ++i) runner_script_poll(&script, &playing, pads);
    CHECK(script.status == RUNNER_RUNNING, "another level waits");
    playing.match = 0;
    playing.level = RUNNER_LEVEL_CATHEDRAL;
    runner_script_poll(&script, &playing, pads);
    CHECK(script.status == RUNNER_RUNNING, "no match, no level");
    playing.match = 1;
    runner_script_poll(&script, &playing, pads);
    CHECK(script.status == RUNNER_PASSED, "level reached: %s", script.failure);
    playing.level = 0;
    runner_script_begin(&script, &level);
    for (int i = 0; i < 100 && script.status == RUNNER_RUNNING; ++i) runner_script_poll(&script, &playing, pads);
    CHECK(script.status == RUNNER_FAILED && strstr(script.failure, "timed out"), "level timeout: %s", script.failure);

    /* The CATHEDRAL results scenario checks its level, waits on the Results model preview, and leaving it ends the match
     * and opens the trial catalog. */
    const RunnerScenario *cathedral = runner_scenario_find("trials-1p-cathedral-preview");
    CHECK(cathedral && cathedral->priority == 1, "cathedral scenario in the default set");
    if (cathedral) {
        int level_step = 0, preview_waits = 0, match_off = 0, catalog_after = 0;
        for (size_t k = 0; k < runner_scenario_steps(cathedral); ++k) {
            const RunnerStep *st = &cathedral->steps[k];
            level_step += st->kind == RUNNER_STEP_LEVEL && st->arg == RUNNER_LEVEL_CATHEDRAL;
            preview_waits += st->kind == RUNNER_STEP_OWNER && st->arg == RUNNER_OWNER_TRIAL_RESULTS;
            match_off += st->kind == RUNNER_STEP_MATCH && st->arg == 0 && preview_waits == 2;
            catalog_after += st->kind == RUNNER_STEP_OWNER && st->arg == RUNNER_OWNER_TRIAL_CATALOG && preview_waits == 2;
        }
        CHECK(level_step == 1 && preview_waits == 2 && match_off == 1 && catalog_after == 1,
              "cathedral steps: level %d, preview %d, match off %d, catalog %d", level_step, preview_waits, match_off,
              catalog_after);
    }

    /* Combat pads move, fire and differ from pad to pad, and never press START. */
    RunnerPad a, b;
    int fire = 0, start = 0, differ = 0, pitch = 0, forward = 0;
    for (long t = 0; t < 2000; ++t) {
        runner_combat_pad(0, t, &a);
        runner_combat_pad(1, t, &b);
        /* C up and C down look up and down: a combat pad never presses them, so the view keeps the horizon, and it
         * walks on the stick's Y. */
        const unsigned either = (unsigned)a.buttons | (unsigned)b.buttons;
        pitch += bits_of(either, (unsigned)RUNNER_CU | (unsigned)RUNNER_CD) != 0;
        forward += a.y > 0;
        fire += bits_of(a.buttons, RUNNER_Z) != 0;
        start += bits_of(either, RUNNER_START) != 0;
        differ += a.x != b.x || a.buttons != b.buttons;
    }
    CHECK(fire > 1000 && start == 0 && differ > 1000, "combat fire %d start %d differ %d", fire, start, differ);
    CHECK(pitch == 0 && forward > 1000, "combat look polls %d, forward polls %d", pitch, forward);
}

/* A fake match with the cartridge's pause screens and video modes: an Expansion Pak match runs at 480x360, the tabbed
 * options switch to the frontend's 284x222, and a game that leaks leaves that mode behind when B goes back to the Pause
 * Menu, so the pause panel, the resumed match and every later pause are drawn at the small mode's scale. */
typedef struct {
    RunnerView view;
    unsigned held;
    int row;    /* the Pause Menu's focused row, 1 based: Resume, Options, Skip Map, the confirmation */
    int leaks;  /* B out of the tabbed options keeps the small mode */
    int opened; /* times the tabbed options opened */
} FakePause;

static void fake_pause_step(FakePause *g, RunnerScript *s, const RunnerPad pads[RUNNER_PADS])
{
    const unsigned pressed = pads[0].buttons & ~g->held;
    g->held = pads[0].buttons;
    if (!g->view.match) {
        if (s->match_requested && g->view.owner == RUNNER_OWNER_MAIN_MENU) {
            s->match_requested = 0;
            g->view.owner = RUNNER_OWNER_OPTIONS_TRANSITION;
        } else if (g->view.owner == RUNNER_OWNER_OPTIONS_TRANSITION && bits_of(pressed, RUNNER_A)) {
            g->view =(RunnerView){.owner = RUNNER_OWNER_NONE, .match = 1, .level = 3, .screen_w = 480, .screen_h = 360};
        }
        return;
    }
    switch (g->view.owner) {
    case RUNNER_OWNER_NONE:
        if (bits_of(pressed, RUNNER_START)) g->view.owner = RUNNER_OWNER_PAUSE_ROOT, g->row = 1;
        break;
    case RUNNER_OWNER_PAUSE_ROOT:
        if (bits_of(pressed, RUNNER_DD)) ++g->row;
        if (bits_of(pressed, RUNNER_A) && g->row == 1) g->view.owner = RUNNER_OWNER_NONE;
        if (bits_of(pressed, RUNNER_A) && g->row == 2) {
            g->view.owner = RUNNER_OWNER_OPTIONS;
            g->view.screen_w = 284, g->view.screen_h = 222;
            ++g->opened;
        }
        if (bits_of(pressed, RUNNER_A) && g->row == 4) g->view.owner = RUNNER_OWNER_CONFIRM;
        break;
    case RUNNER_OWNER_OPTIONS:
        if (bits_of(pressed, RUNNER_B)) {
            g->view.owner = RUNNER_OWNER_PAUSE_ROOT, g->row = 1;
            if (!g->leaks) g->view.screen_w = 480, g->view.screen_h = 360;
        }
        break;
    case RUNNER_OWNER_CONFIRM:
        if (bits_of(pressed, RUNNER_A)) g->view.owner = RUNNER_OWNER_NONE;
        break;
    default:
        break;
    }
}

static void test_pause_screen_size(void)
{
    const RunnerScenario *pause = runner_scenario_find("pause-4p");
    CHECK(pause && pause->priority == 1, "pause scenario in the default set");
    if (!pause) return;
    /* Its pictures are timed, and a run paced as fast as the host runs it presents almost none. */
    CHECK(pause->speed == 1, "pause paced in real time, speed %d", pause->speed);
    RunnerScript script;
    RunnerPad pads[RUNNER_PADS];

    /* A game that restores the match's video mode passes, through the tabbed options, a resume and a third pause. */
    FakePause sound = {.view = {.owner = RUNNER_OWNER_MAIN_MENU, .match = 0, .level = -1, .screen_w = 284, .screen_h = 222}};
    runner_script_begin(&script, pause);
    int measured_polls = 0, measured_owner = -1;
    for (int i = 0; i < 100000 && script.status == RUNNER_RUNNING; ++i) {
        runner_script_poll(&script, &sound.view, pads);
        fake_pause_step(&sound, &script, pads);
        if (script.measuring) {
            ++measured_polls;
            measured_owner = sound.view.owner;
        }
    }
    CHECK(script.status == RUNNER_PASSED, "pause with the mode restored: %s", script.failure);
    /* The pause pictures are timed: a window opens while the Pause Menu holds. */
    CHECK(measured_polls > 0 && measured_owner == RUNNER_OWNER_PAUSE_ROOT, "pause measured %d polls under owner %d",
          measured_polls, measured_owner);
    CHECK(sound.opened == 1 && runner_script_visited(&script, RUNNER_OWNER_OPTIONS) &&
              runner_script_visited(&script, RUNNER_OWNER_CONFIRM),
          "options opened %d", sound.opened);
    CHECK(script.marked_w == 480 && script.marked_h == 360, "marked %dx%d", script.marked_w, script.marked_h);

    /* A game that leaves the small mode behind fails on the Pause Menu it returns to, and the failure names both sizes. */
    FakePause leaky = {.view = {.owner = RUNNER_OWNER_MAIN_MENU, .match = 0, .level = -1, .screen_w = 284, .screen_h = 222}, .leaks = 1};
    runner_script_begin(&script, pause);
    for (int i = 0; i < 100000 && script.status == RUNNER_RUNNING; ++i) {
        runner_script_poll(&script, &leaky.view, pads);
        fake_pause_step(&leaky, &script, pads);
    }
    CHECK(script.status == RUNNER_FAILED && leaky.opened == 1, "a leaked mode fails the scenario");
    CHECK(strstr(script.failure, "284x222") && strstr(script.failure, "480x360") &&
              strstr(script.failure, "after its options"),
          "leak failure: %s", script.failure);
    CHECK(leaky.view.owner == RUNNER_OWNER_PAUSE_ROOT, "it fails on the Pause Menu, owner %d", leaky.view.owner);

    /* The scenario checks the size on the returned Pause Menu, in the resumed match and on the pause after it. */
    int marks = 0, sames = 0, after_tabs = 0, tabs_seen = 0;
    for (size_t k = 0; k < runner_scenario_steps(pause); ++k) {
        const RunnerStep *st = &pause->steps[k];
        tabs_seen += st->kind == RUNNER_STEP_OWNER && st->arg == RUNNER_OWNER_OPTIONS;
        marks += st->kind == RUNNER_STEP_SCREEN_MARK && !tabs_seen;
        sames += st->kind == RUNNER_STEP_SCREEN_SAME;
        after_tabs += st->kind == RUNNER_STEP_SCREEN_SAME && tabs_seen;
    }
    CHECK(marks == 1 && sames == 3 && after_tabs == 3, "marks %d, sames %d, after the tabs %d", marks, sames, after_tabs);

    /* A late restore inside the step's bound passes: the cartridge's own mode switch takes 20 frames. */
    static const RunnerStep late_steps[] = {
        {RUNNER_STEP_SCREEN_MARK, 1, 0, 0, 0, "mark"},
        {RUNNER_STEP_IDLE, 1, 0, 0, 5, "settle"},
        {RUNNER_STEP_SCREEN_SAME, 1, 0, 0, 30, "same"},
        {RUNNER_STEP_END, 0, 0, 0, 0, "end"},
    };
    RunnerScenario late = *pause;
    late.steps = late_steps;
    RunnerView view = {.owner = RUNNER_OWNER_PAUSE_ROOT, .match = 1, .level = 3, .screen_w = 480, .screen_h = 360};
    runner_script_begin(&script, &late);
    for (int i = 0; i < 100 && script.status == RUNNER_RUNNING; ++i) {
        view.screen_w = i >= 2 && i < 25 ? 284 : 480;
        view.screen_h = i >= 2 && i < 25 ? 222 : 360;
        runner_script_poll(&script, &view, pads);
    }
    CHECK(script.status == RUNNER_PASSED && script.poll >= 25, "late restore: %s at poll %ld", script.failure, script.poll);

    RunnerStep steps[8];
    int bad = -1;
    CHECK(runner_steps_parse("mark same", steps, 8, &bad) == 2 && steps[0].kind == RUNNER_STEP_SCREEN_MARK &&
              steps[1].kind == RUNNER_STEP_SCREEN_SAME && steps[1].polls > 20,
          "screen words (bad %d)", bad);
    CHECK(runner_steps_parse("shot=1", steps, 8, &bad) == -1 && runner_steps_parse("mark=1", steps, 8, &bad) == -1,
          "bad screen words");
}

/* The boss step waits for a stage opponent kind in a running match, and times out when it never comes. */
static void test_boss_step(void)
{
    static const RunnerStep boss_steps[] = {
        {RUNNER_STEP_BOSS, 1, 0, RUNNER_BOSS_BOSS, 50, "boss"},
        {RUNNER_STEP_END, 0, 0, 0, 0, "end"},
    };
    const RunnerScenario *base = runner_scenario_find("trials-1p-win");
    CHECK(base != NULL, "base scenario");
    if (!base) return;
    RunnerScenario scenario = *base;
    scenario.steps = boss_steps;
    RunnerScript script;
    RunnerPad pads[RUNNER_PADS];
    /* Another kind, or the right kind with no match running, does not reach it. */
    RunnerView view = {.owner = RUNNER_OWNER_NONE, .match = 1, .level = 4,
                       .boss_kinds = 1u << (unsigned)(RUNNER_BOSS_MANTID - RUNNER_BOSS_KIND_FIRST)};
    runner_script_begin(&script, &scenario);
    for (int i = 0; i < 10; ++i) runner_script_poll(&script, &view, pads);
    CHECK(script.status == RUNNER_RUNNING, "another kind waits");
    view.boss_kinds = 1u << (unsigned)(RUNNER_BOSS_BOSS - RUNNER_BOSS_KIND_FIRST);
    view.match = 0;
    runner_script_poll(&script, &view, pads);
    CHECK(script.status == RUNNER_RUNNING, "no match, no boss");
    view.match = 1;
    runner_script_poll(&script, &view, pads);
    CHECK(script.status == RUNNER_PASSED, "boss reached: %s", script.failure);
    view.boss_kinds = 0;
    runner_script_begin(&script, &scenario);
    for (int i = 0; i < 100 && script.status == RUNNER_RUNNING; ++i) runner_script_poll(&script, &view, pads);
    CHECK(script.status == RUNNER_FAILED && strstr(script.failure, "never came"), "boss timeout: %s", script.failure);

    /* The four Trials boss scenarios: each starts its own level, waits for its opponent kind, measures the fight, wins
     * through the score limit path and reaches the trial results, in that order. */
    static const struct {
        const char *id;
        int level, kind;
    } bosses[] = {
        {"trials-1p-boss-bastille", RUNNER_LEVEL_CATHEDRAL, RUNNER_BOSS_BASTILLE},
        {"trials-1p-boss-mantid", RUNNER_LEVEL_WAREHOUSE, RUNNER_BOSS_MANTID},
        {"trials-1p-boss-fight", RUNNER_LEVEL_AMPHITHEATER, RUNNER_BOSS_BOSS},
        {"trials-1p-boss-talset", RUNNER_LEVEL_STARLIGHT, RUNNER_BOSS_TALSET},
    };
    for (size_t b = 0; b < sizeof bosses / sizeof bosses[0]; ++b) {
        const RunnerScenario *s = runner_scenario_find(bosses[b].id);
        CHECK(s && s->priority == 1 && s->gated && s->suite == RUNNER_SUITE_GAMEPLAY, "%s in the default set", bosses[b].id);
        if (!s) continue;
        CHECK(s->match.level == bosses[b].level && s->match.humans == 1, "%s match", s->id);
        int level_at = -1, boss_at = -1, measure_at = -1, win_at = -1, results_at = -1, boss_steps = 0;
        const int count = (int)runner_scenario_steps(s);
        for (int i = 0; i < count; ++i) {
            const RunnerStep *step = &s->steps[i];
            if (step->kind == RUNNER_STEP_LEVEL && step->arg == bosses[b].level) level_at = i;
            if (step->kind == RUNNER_STEP_BOSS) {
                boss_at = i;
                boss_steps += step->arg == bosses[b].kind;
            }
            if (step->kind == RUNNER_STEP_MEASURE) measure_at = i;
            if (step->kind == RUNNER_STEP_END_ROUND && step->arg == RUNNER_END_WIN) win_at = i;
            if (step->kind == RUNNER_STEP_OWNER && step->arg == RUNNER_OWNER_TRIAL_RESULTS) results_at = i;
        }
        CHECK(boss_steps == 1, "%s waits for its kind %d", s->id, bosses[b].kind);
        /* The presses on the mission tree follow the cartridge's links between the trials to the trial of the level. */
        static const struct {
            int from;
            unsigned button;
            int to;
        } links[] = {
            {0, RUNNER_DU, 2},   {2, RUNNER_DU, 4},   {4, RUNNER_DU, 13},  {13, RUNNER_DU, 14}, {14, RUNNER_DU, 9},
            {9, RUNNER_DR, 15},  {15, RUNNER_DU, 16}, {16, RUNNER_DU, 19}, {19, RUNNER_DU, 20}, {20, RUNNER_DL, 22},
            {9, RUNNER_DL, 27},  {27, RUNNER_DL, 31}, {31, RUNNER_DU, 32}, {32, RUNNER_DU, 33}, {33, RUNNER_DU, 34},
            {34, RUNNER_DU, 35},
        };
        int trial = -1;
        for (int i = 0; i < count; ++i) {
            const RunnerStep *step = &s->steps[i];
            if (step->kind == RUNNER_STEP_OWNER && step->arg == RUNNER_OWNER_TRIAL_CATALOG) trial = 0;
            if (step->kind != RUNNER_STEP_PRESS || trial < 0) continue;
            if (step->buttons == RUNNER_A) break;
            int next = 1000; /* a press that follows no link */
            for (size_t l = 0; l < sizeof links / sizeof links[0]; ++l)
                if (links[l].from == trial && links[l].button == step->buttons) next = links[l].to;
            trial = next;
        }
        CHECK(trial == bosses[b].level, "%s picks trial %d", s->id, trial);
        CHECK(level_at >= 0 && level_at < boss_at && boss_at < measure_at && measure_at < win_at && win_at < results_at,
              "%s order level %d boss %d measure %d win %d results %d", s->id, level_at, boss_at, measure_at, win_at,
              results_at);
    }

    RunnerStep steps[8];
    int bad = -1;
    CHECK(runner_steps_parse("boss=14", steps, 8, &bad) == 1 && steps[0].kind == RUNNER_STEP_BOSS &&
              steps[0].arg == RUNNER_BOSS_BOSS,
          "boss word");
    CHECK(runner_steps_parse("boss=11", steps, 8, &bad) == -1 && runner_steps_parse("boss=16", steps, 8, &bad) == -1,
          "boss word outside kinds 12 to 15");
}

static void test_runner_list(const char *floors_path, int argc, char **ids)
{
    int defaults = 0;
    for (size_t i = 0; i < runner_scenario_count(); ++i) defaults += runner_scenario(i)->priority == 1;
    CHECK(argc == defaults, "the runner list has %d ids, the catalog's default set %d", argc, defaults);
    for (int i = 0; i < argc && i < defaults; ++i)
        CHECK(!strcmp(ids[i], runner_scenario((size_t)i)->id), "runner id %d is %s, catalog %s", i, ids[i],
              runner_scenario((size_t)i)->id);
    FILE *f = fopen(floors_path, "rb");
    CHECK(f != NULL, "floors %s", floors_path);
    if (!f) return;
    static char text[16384];
    const size_t length = fread(text, 1, sizeof text - 1, f);
    CHECK(!ferror(f) && length < sizeof text - 1, "the floors file is read whole, %zu bytes", length);
    CHECK(fclose(f) == 0, "close floors");
    text[length] = 0;
    RunnerFloor floors[64];
    int bad = 0;
    const int count = runner_floors_parse(text, floors, 64, &bad);
    CHECK(count > 0, "floors parse (line %d)", bad);
    for (size_t i = 0; i < runner_scenario_count(); ++i) {
        const RunnerScenario *s = runner_scenario(i);
        if (s->priority == 1 && s->gated)
            CHECK(runner_floor_find(floors, count, s->id) != NULL, "no floor for gated %s", s->id);
    }
    for (int i = 0; i < count; ++i) CHECK(runner_scenario_find(floors[i].scenario) != NULL, "floor for unknown %s",
                                          floors[i].scenario);
}

/* Which player settings slot a match pins to which weapon: every branch of Runner_SeatWeapon. */
static void test_seat_weapon(void)
{
    RunnerMatch quick = {0}, demo = {0};
    quick.start = RUNNER_QUICKMATCH;
    quick.humans = 2;
    demo.start = RUNNER_ATTRACT;
    for (int i = 0; i < RUNNER_SEATS; ++i) quick.loadouts[i] = demo.loadouts[i] = -1;

    CHECK(Runner_SeatWeapon(NULL, 0) == -1, "no match pins nothing");
    CHECK(Runner_SeatWeapon(&quick, -1) == -1 && Runner_SeatWeapon(&quick, RUNNER_SLOTS) == -1, "slots outside the table");
    for (int s = 0; s < RUNNER_SLOTS; ++s)
        CHECK(Runner_SeatWeapon(&quick, s) == -1 && Runner_SeatWeapon(&demo, s) == -1, "unpinned slot %d", s);

    /* Quickmatch: seat 0 pinned to the shotgun (4), human seat 1 pinned, a bot seat never pinned. */
    quick.loadouts[0] = 4;
    quick.loadouts[1] = 6;
    quick.loadouts[2] = 9;
    CHECK(Runner_SeatWeapon(&quick, 0) == 4, "human seat 0 holds the shotgun");
    CHECK(Runner_SeatWeapon(&quick, 1) == 6, "human seat 1 is pinned too");
    CHECK(Runner_SeatWeapon(&quick, 2) == -1, "a quickmatch bot seat is not pinned");
    CHECK(Runner_SeatWeapon(&quick, 5) == -1, "a quickmatch slot past the humans is not pinned");
    quick.humans = 1;
    CHECK(Runner_SeatWeapon(&quick, 1) == -1, "seat 1 is a bot with one human");
    quick.humans = 6;
    CHECK(Runner_SeatWeapon(&quick, 5) == -1, "human count past the seats never reaches the bot slots");

    /* The attract demo: seats 0 to 3 are slots 4 to 7, seats 4 and 5 are slots 3 and 2. */
    demo.loadouts[0] = 10;
    demo.loadouts[3] = 18;
    CHECK(Runner_SeatWeapon(&demo, 0) == -1 && Runner_SeatWeapon(&demo, 3) == -1, "demo humans slots");
    CHECK(Runner_SeatWeapon(&demo, 4) == 10 && Runner_SeatWeapon(&demo, 7) == 18, "demo bots pinned");
    CHECK(Runner_SeatWeapon(&demo, 5) == -1, "demo bot with no loadout");
    demo.loadouts[4] = 7;
    demo.loadouts[5] = 8;
    CHECK(Runner_SeatWeapon(&demo, 3) == 7 && Runner_SeatWeapon(&demo, 2) == 8 && Runner_SeatWeapon(&demo, 1) == -1,
          "demo seats past four take the next free slots");
}

/* The seed options: weapons by name or id, the arena by name or id, per seat lists, and the refusals. */
static void test_seeds(void)
{
    char err[128] = "";
    const RunnerScenario *hopeless = runner_scenario_find("4bot-demo-hopeless");
    CHECK(hopeless != NULL, "demo scenario");
    if (!hopeless) return;
    RunnerMatch m = hopeless->match;
    CHECK(m.viewports == 0, "a catalog demo asks for no extra views");
    for (int i = 0; i < RUNNER_SEATS; ++i) CHECK(m.loadouts[i] == -1, "catalog loadout %d is unpinned", i);

    /* The ids the cartridge's own weapon names give, read from the running game. */
    CHECK(runner_weapon_find("minigun") == 6 && runner_weapon_find("Minigun") == 6, "minigun by name");
    CHECK(runner_weapon_find("cerebral-bore") == 18 && runner_weapon_find("Cerebral Bore") == 18, "cerebral bore");
    CHECK(runner_weapon_find("razor wind") == 1 && runner_weapon_find("boomerang") == 1, "razor wind");
    CHECK(runner_weapon_find("grenade_launcher") == 10 && runner_weapon_find("grenades") == 10, "grenade launcher");
    CHECK(runner_weapon_find("5") == 5 && runner_weapon_find("21") == 21, "weapon by id");
    CHECK(runner_weapon_find("22") == -1 && runner_weapon_find("-3") == -1, "weapon id range");
    CHECK(runner_weapon_find("no such gun") == -1 && runner_weapon_find("") == -1 && runner_weapon_find(NULL) == -1,
          "unknown weapon");
    for (int w = 0; w < RUNNER_WEAPONS; ++w)
        CHECK(runner_weapon_name(w) && runner_weapon_find(runner_weapon_name(w)) == w, "weapon %d round trips", w);
    CHECK(!runner_weapon_name(-1) && !runner_weapon_name(RUNNER_WEAPONS), "weapon outside");

    CHECK(runner_seed_apply(&m, RUNNER_SEED_LOADOUTS, "grenade-launcher,cerebral-bore,minigun,razor-wind", err, sizeof err),
          "loadouts: %s", err);
    CHECK(m.loadouts[0] == 10 && m.loadouts[1] == 18 && m.loadouts[2] == 6 && m.loadouts[3] == 1, "loadouts seated in order");
    CHECK(runner_seed_apply(&m, RUNNER_SEED_LOADOUTS, "minigun,-", err, sizeof err), "partial loadouts: %s", err);
    CHECK(m.loadouts[0] == 6 && m.loadouts[1] == -1 && m.loadouts[2] == 6 && m.loadouts[3] == 1,
          "a short list leaves the later seats");
    CHECK(!runner_seed_apply(&m, RUNNER_SEED_LOADOUTS, "minigun,nothing", err, sizeof err) && strstr(err, "nothing"),
          "a bad weapon is refused and named: %s", err);
    CHECK(m.loadouts[0] == 6 && m.loadouts[1] == -1, "a refused list changes nothing");
    CHECK(!runner_seed_apply(&m, RUNNER_SEED_LOADOUTS, "1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17", err, sizeof err),
          "seventeen seats are too many");

    CHECK(runner_seed_apply(&m, RUNNER_SEED_CHARACTERS, "0,3,random,5", err, sizeof err), "characters: %s", err);
    CHECK(m.characters[0] == 0 && m.characters[1] == 3 && m.characters[2] == -1 && m.characters[3] == 5, "characters");
    CHECK(runner_seed_apply(&m, RUNNER_SEED_CHARACTERS, "18,1,2,17", err, sizeof err) && m.characters[0] == 18,
          "any valid character id seats");
    CHECK(!runner_seed_apply(&m, RUNNER_SEED_CHARACTERS, "0,19", err, sizeof err), "character 19 is the random pick");

    CHECK(runner_seed_apply(&m, RUNNER_SEED_ARENA, "hopeless", err, sizeof err) && m.level == 27, "arena by name");
    CHECK(runner_seed_apply(&m, RUNNER_SEED_ARENA, "Proving Grounds", err, sizeof err) && m.level == 0, "arena two words");
    CHECK(runner_seed_apply(&m, RUNNER_SEED_ARENA, "35", err, sizeof err) && m.level == 35, "arena by id");
    CHECK(!runner_seed_apply(&m, RUNNER_SEED_ARENA, "36", err, sizeof err) && m.level == 35, "arena id range");
    CHECK(!runner_seed_apply(&m, RUNNER_SEED_ARENA, "nowhere", err, sizeof err), "unknown arena");

    CHECK(runner_seed_apply(&m, RUNNER_SEED_BOTS, "3", err, sizeof err) && m.bots == 3, "bots");
    CHECK(!runner_seed_apply(&m, RUNNER_SEED_BOTS, "1", err, sizeof err) && m.bots == 3, "bots below the demo's two");
    CHECK(!runner_seed_apply(&m, RUNNER_SEED_BOTS, "17", err, sizeof err), "bots above the seats");
    CHECK(runner_seed_apply(&m, RUNNER_SEED_VIEWPORTS, "4", err, sizeof err) && m.viewports == 4, "viewports");
    CHECK(runner_seed_apply(&m, RUNNER_SEED_VIEWPORTS, "0", err, sizeof err) && m.viewports == 0, "viewports back to the draw");
    CHECK(!runner_seed_apply(&m, RUNNER_SEED_VIEWPORTS, "17", err, sizeof err), "viewports above the seats");
    CHECK(!runner_seed_apply(&m, RUNNER_SEED_VIEWPORTS, "x", err, sizeof err), "viewports not a number");
    CHECK(!runner_seed_apply(&m, RUNNER_SEED_BOTS, "", err, sizeof err), "an empty seed");
    CHECK(!runner_seed_apply(NULL, RUNNER_SEED_BOTS, "3", err, sizeof err), "no match");
}

/* Layer 3: the ids CMake registers are the catalog's permutation scenarios, in order, each a Quickmatch match of one
 * player count, level and kind, and none in the default set. */
static void test_permutations(int argc, char **ids)
{
    int perms = 0;
    int demos = 0;
    for (size_t i = 0; i < runner_scenario_count(); ++i) {
        const RunnerScenario *s = runner_scenario(i);
        if (runner_scenario_layer(s) == RUNNER_LAYER_PERMUTATION) {
            ++perms;
            if (strncmp(s->id, "match-", 6) != 0) ++demos;
        }
    }
    CHECK(argc == perms - demos, "CMake lists %d permutations, the catalog has %d", argc, perms - demos);
    int seen = 0;
    for (int i = 0; i < argc; ++i) {
        const RunnerScenario *s = runner_scenario_find(ids[i]);
        CHECK(s != NULL, "permutation %s is in the catalog", ids[i]);
        if (!s) continue;
        ++seen;
        CHECK(runner_scenario_layer(s) == RUNNER_LAYER_PERMUTATION && !s->gated, "%s is a permutation", ids[i]);
        CHECK(s->match.start == RUNNER_QUICKMATCH && s->match.humans >= 1 && s->match.humans <= 4 &&
                  (s->match.kind == 1 || s->match.kind == 2),
              "%s match", ids[i]);
        char want[32];
        snprintf(want, sizeof want, "match-%dp", s->match.humans);
        CHECK(!strncmp(ids[i], want, strlen(want)), "%s id names its player count", ids[i]);
    }
    CHECK(seen == argc, "every permutation id found");
    /* Every level, player count and kind appears once. */
    int combos[RUNNER_LEVELS][5][3] = {{{0}}};
    for (size_t i = 0; i < runner_scenario_count(); ++i) {
        const RunnerScenario *s = runner_scenario(i);
        if (runner_scenario_layer(s) != RUNNER_LAYER_PERMUTATION || strncmp(s->id, "match-", 6) != 0) continue;
        const RunnerMatch *m = &s->match;
        const int counted = m->level >= 0 && m->level < RUNNER_LEVELS && m->humans >= 0 && m->humans <= 4 &&
                            m->kind >= 0 && m->kind <= 2;
        CHECK(counted, "%s has level %d, %d players, kind %d", s->id, m->level, m->humans, m->kind);
        if (counted) ++combos[m->level][m->humans][m->kind];
    }
    for (int l = 0; l < RUNNER_LEVELS; ++l)
        for (int h = 1; h <= 4; ++h)
            for (int k = 1; k <= 2; ++k) CHECK(combos[l][h][k] == 1, "level %d, %d players, kind %d once", l, h, k);
}

/* The runner's demos and seeds are the engine's MatchSpec: one source drives the demos and the console commands. */
static void test_match_spec(void)
{
    Com_MatchSpec spec, back;
    RunnerMatch match;
    char err[128];
    for (size_t i = 0; i < runner_demo_count(); ++i) {
        const RunnerDemo *d = runner_demo(i);
        CHECK(d != NULL, "demo %zu exists", i);
        if (!d) continue;
        CHECK(Com_MatchSpecDemo(i, &spec) && spec.bots == d->bots && spec.map == d->level && !spec.players,
              "demo %zu is the spec's demo", i);
        Runner_MatchFromSpec(&match, &spec);
        CHECK(match.start == RUNNER_ATTRACT && match.bots == d->bots && match.level == d->level &&
                  match.kind == RUNNER_DEMO_KIND && match.humans == 0,
              "demo %zu runs as the runner's attract match", i);
        Runner_MatchToSpec(&back, &match);
        CHECK(!memcmp(&spec, &back, sizeof spec), "demo %zu survives the round trip", i);
    }
    /* A seed applied through the runner flags and through the spec lands in the same match. */
    Com_MatchSpecDefault(&spec);
    CHECK(Com_MatchSpecParse(&spec, "map=cathedral players=2 bots=2 weapons=minigun,-,shotgun chars=0,3", err, sizeof err),
          "spec text: %s", err);
    Runner_MatchFromSpec(&match, &spec);
    CHECK(match.start == RUNNER_QUICKMATCH && match.humans == 2 && match.level == RUNNER_LEVEL_CATHEDRAL &&
              match.loadouts[0] == 6 && match.loadouts[1] == -1 && match.loadouts[2] == 4 && match.characters[1] == 3,
          "a Quickmatch spec seats a Quickmatch match");
    Com_MatchSpec base;
    RunnerMatch seeded;
    Com_MatchSpecDefault(&base);
    base.players = 2;
    base.bots = 2;
    Runner_MatchFromSpec(&seeded, &base);
    CHECK(runner_seed_apply(&seeded, RUNNER_SEED_ARENA, "cathedral", err, sizeof err) &&
              runner_seed_apply(&seeded, RUNNER_SEED_LOADOUTS, "minigun,-,shotgun", err, sizeof err) &&
              runner_seed_apply(&seeded, RUNNER_SEED_CHARACTERS, "0,3", err, sizeof err) &&
              !memcmp(&seeded, &match, sizeof match),
          "the runner flags give the spec's match");
    /* The console request: one pending match, taken once, only from a screen the cartridge starts it from. */
    RunnerMatch taken;
    Com_MatchSpec invalid = spec;
    invalid.map = 99;
    CHECK(!Runner_MatchPending() && !Runner_TakeConsoleMatch(RUNNER_OWNER_MAIN_MENU, &taken),
          "no request, nothing to take");
    CHECK(!Runner_RequestMatch(&invalid, err, sizeof err) && strstr(err, "arena") && !Runner_MatchPending(),
          "an invalid spec is refused and queues nothing");
    CHECK(Runner_RequestMatch(&spec, err, sizeof err) && Runner_MatchPending(), "a valid spec queues");
    CHECK(!Runner_TakeConsoleMatch(RUNNER_OWNER_PAUSE_ROOT, &taken) && Runner_MatchPending(),
          "a Quickmatch request waits out every screen but the main menu");
    CHECK(!Runner_TakeConsoleMatch(RUNNER_OWNER_PRESS_ANY_BUTTON, &taken), "and Press Any Button");
    CHECK(Runner_TakeConsoleMatch(RUNNER_OWNER_MAIN_MENU, &taken) && !memcmp(&taken, &match, sizeof match) &&
              !Runner_MatchPending() && !Runner_TakeConsoleMatch(RUNNER_OWNER_MAIN_MENU, &taken),
          "the main menu takes the match once, as the spec seats it");
    CHECK(Com_MatchSpecDemo(2, &spec) && Runner_RequestMatch(&spec, err, sizeof err) &&
              Runner_TakeConsoleMatch(RUNNER_OWNER_PRESS_ANY_BUTTON, &taken) &&
              taken.start == RUNNER_ATTRACT && taken.level == 27 && taken.bots == 2,
          "a demo also starts from Press Any Button");
    CHECK(Runner_RequestMatch(&spec, err, sizeof err) && (Runner_CancelMatch(), !Runner_MatchPending()) &&
              !Runner_TakeConsoleMatch(RUNNER_OWNER_MAIN_MENU, &taken),
          "a cancelled request never starts");
    Com_MatchSpecDefault(&spec);
    spec.map = 9;
    CHECK(Runner_RequestMatch(&spec, err, sizeof err), "a first request queues");
    spec.map = 10;
    CHECK(Runner_RequestMatch(&spec, err, sizeof err) &&
              Runner_TakeConsoleMatch(RUNNER_OWNER_MAIN_MENU, &taken) && taken.level == 10,
          "a newer request replaces one that has not started");
}

/* The console step and the seated check of the script player, against a fake game that seats what it is told. */
static void test_console_steps(void)
{
    static const RunnerStep steps[] = {
        {RUNNER_STEP_CONSOLE, 1, 0, 0, 20, "mode fragtag"},
        {RUNNER_STEP_CONSOLE, 1, 0, 0, 20, "map cathedral"},
        {RUNNER_STEP_SEATED, 1, 0, 0, 50, "seated"},
        {RUNNER_STEP_END, 0, 0, 0, 0, "end"},
    };
    const RunnerScenario *quick = runner_scenario_find("console-quickmatch-3p-cathedral");
    const RunnerScenario *attract = runner_scenario_find("console-demo-3bot-stronghold");
    CHECK(quick && attract, "console scenarios");
    if (!quick || !attract) return;
    RunnerScenario scenario = *quick;
    scenario.steps = steps;
    RunnerScript script;
    RunnerPad pads[RUNNER_PADS];
    RunnerView view = {.owner = RUNNER_OWNER_MAIN_MENU, .level = -1};
    runner_script_begin(&script, &scenario);
    runner_script_poll(&script, &view, pads);
    CHECK(script.console_requested && !strcmp(script.console_text, "mode fragtag") && script.step == 0,
          "the first poll asks for the first line and waits");
    runner_script_poll(&script, &view, pads);
    CHECK(script.console_requested && script.step == 0, "an untaken line holds the script");
    script.console_requested = 0;
    runner_script_poll(&script, &view, pads);
    CHECK(script.console_requested && !strcmp(script.console_text, "map cathedral"),
          "a taken line passes and the next one is asked in the same poll");
    script.console_requested = 0;
    runner_script_poll(&script, &view, pads);
    CHECK(script.status == RUNNER_RUNNING && script.step == 2, "then the script waits for a seated match");
    /* A match that is not the scenario's fails, naming both. */
    view.seated_known = 1;
    view.seated_humans = 2, view.seated_bots = 2, view.seated_level = 4, view.seated_kind = 1;
    runner_script_poll(&script, &view, pads);
    CHECK(script.status == RUNNER_FAILED && strstr(script.failure, "seated 2 humans and 2 bots on level 4") &&
              strstr(script.failure, "not 3, 1, 4 and 1"),
          "wrong humans: %s", script.failure);
    /* The same match passes, and the mode only counts for Quickmatch. */
    for (int wrong = 0; wrong < 4; ++wrong) {
        runner_script_begin(&script, &scenario);
        script.step = 2;
        view.seated_humans = 3, view.seated_bots = 1, view.seated_level = wrong == 1 ? 27 : 4;
        view.seated_kind = wrong == 2 ? 2 : 1;
        runner_script_poll(&script, &view, pads);
        CHECK((wrong == 0 || wrong == 3) ? script.status == RUNNER_PASSED
                                          : script.status == RUNNER_FAILED,
              "seated check %d: %s", wrong, script.failure);
    }
    RunnerScenario demo = *attract;
    demo.steps = steps;
    runner_script_begin(&script, &demo);
    script.step = 2;
    view.seated_humans = 0, view.seated_bots = 3, view.seated_level = 33, view.seated_kind = 99;
    runner_script_poll(&script, &view, pads);
    CHECK(script.status == RUNNER_PASSED, "a demo's mode is not compared: %s", script.failure);
    /* No match ever seated is a timeout naming it. */
    runner_script_begin(&script, &scenario);
    script.step = 2;
    RunnerView none = {.owner = RUNNER_OWNER_MAIN_MENU, .level = -1};
    for (int i = 0; i < 100 && script.status == RUNNER_RUNNING; ++i) runner_script_poll(&script, &none, pads);
    CHECK(script.status == RUNNER_FAILED && strstr(script.failure, "seated no match"), "never seated: %s", script.failure);
    /* A line nobody takes is a failure, not a hang. */
    runner_script_begin(&script, &scenario);
    for (int i = 0; i < 100 && script.status == RUNNER_RUNNING; ++i) runner_script_poll(&script, &none, pads);
    CHECK(script.status == RUNNER_FAILED && strstr(script.failure, "console line was not taken"), "untaken: %s",
          script.failure);
    int bad = -1;
    RunnerStep words[4];
    CHECK(runner_steps_parse("owner=3 seated", words, 4, &bad) == 2 && words[1].kind == RUNNER_STEP_SEATED,
          "the seated word parses");
}

/* What the pinned weapons of a well behaved game do in one pass. */
static void fake_arms(RunnerArms arms[RUNNER_SEATS], const RunnerMatch *match, int condition, int alternate)
{
    for (int seat = 0; seat < RUNNER_SEATS; ++seat) {
        const unsigned needs = runner_weapon_needs(match->loadouts[seat]);
        const int dry = condition == RUNNER_ARMS_EMPTY && bits_of(needs, RUNNER_PRIMARY_AMMO);
        const int refused = condition == RUNNER_ARMS_LOCKED || !bits_of(needs, RUNNER_ALTERNATE) ||
                            (condition == RUNNER_ARMS_SHORT && bits_of(needs, RUNNER_ALTERNATE_AMMO));
        arms[seat] = (RunnerArms){.seated = 1, .ready = 1, .held = 100};
        if (alternate) {
            arms[seat].alternate = refused ? 0 : 20;
        } else if (!dry && !bits_of(needs, RUNNER_PRIMARY_TARGET)) {
            arms[seat].primary = 20;
            arms[seat].spent = bits_of(needs, RUNNER_PRIMARY_AMMO) ? 3 : 0;
        }
    }
}

/* Plays the weapon check of a scenario against a fake game. In the pass break_at, the seat does what broken says. */
static int play_arms(const RunnerScenario *s, int break_at, int seat, const RunnerArms *broken, RunnerScript *script)
{
    RunnerPad pads[RUNNER_PADS];
    RunnerArms arms[RUNNER_SEATS] = {{0}};
    RunnerView view = {.owner = RUNNER_OWNER_MAIN_MENU, .level = 27, .arms = arms};
    int passes = 0, restarts = 0, last = -1;
    runner_script_begin(script, s);
    for (int i = 0; i < 100000 && script->status == RUNNER_RUNNING; ++i) {
        size_t check = script->step;
        while (s->steps[check].kind != RUNNER_STEP_END && s->steps[check].kind != RUNNER_STEP_ARMS_PRIMARY &&
               s->steps[check].kind != RUNNER_STEP_ARMS_ALTERNATE)
            ++check;
        fake_arms(arms, &s->match, script->arms_condition, s->steps[check].kind == RUNNER_STEP_ARMS_ALTERNATE);
        if (broken && passes == break_at + 1) arms[seat] = *broken;
        runner_script_poll(script, &view, pads);
        if (script->match_requested) script->match_requested = 0, view.owner = RUNNER_OWNER_OPTIONS_TRANSITION;
        if (view.owner == RUNNER_OWNER_OPTIONS_TRANSITION && bits_of(pads[0].buttons, RUNNER_A))
            view.owner = RUNNER_OWNER_NONE, view.match = 1;
        if (script->arms_restart) {
            script->arms_restart = 0;
            if (++restarts % 2 == 1) ++passes;
            CHECK(!pads[0].buttons, "the pads rest while the last shot ends");
        }
        if (script->arms_condition != last) last = script->arms_condition;
    }
    const int again = broken && broken->down;
    CHECK(script->status != RUNNER_PASSED || (passes == 5 + again && last == RUNNER_ARMS_NONE),
          "%d passes, condition %d at the end", passes, last);
    return script->status == RUNNER_PASSED;
}

/* The weapon check holds every weapon once, passes a game that keeps the rules and names the weapon that breaks one. */
static void test_weapon_fire(int argc, char **ids)
{
    unsigned held = 0;
    RunnerScript script;
    CHECK(argc == RUNNER_ARMS_SCENARIOS, "CMake lists %d weapon checks, the catalog has %d", argc, RUNNER_ARMS_SCENARIOS);
    for (int i = 0; i < argc; ++i) {
        const RunnerScenario *s = runner_scenario_find(ids[i]);
        CHECK(s != NULL, "weapon check %s is in the catalog", ids[i]);
        if (!s) continue;
        CHECK(s->match.humans == RUNNER_HUMANS && !s->gated && s->priority == 2, "%s seats four players", ids[i]);
        for (int seat = 0; seat < RUNNER_HUMANS; ++seat) {
            const int weapon = s->match.loadouts[seat];
            CHECK(weapon >= 0 && weapon < RUNNER_WEAPONS, "%s seat %d weapon %d", ids[i], seat, weapon);
            if (weapon >= 0 && weapon < RUNNER_WEAPONS) held |= 1u << (unsigned)weapon;
        }
        CHECK(play_arms(s, -1, 0, NULL, &script), "%s: %s", ids[i], script.failure);
    }
    CHECK(held == (1u << (unsigned)RUNNER_WEAPONS) - 1, "every weapon is held, 0x%x", held);
    CHECK(!runner_weapon_needs(-1) && !runner_weapon_needs(RUNNER_WEAPONS), "no needs outside the weapons");

    /* Seat 1 of the first check holds the razor wind, which spends ammunition in both modes. */
    static const struct {
        int pass;
        RunnerArms arms;
        const char *failure;
    } faults[] = {
        {0, {1, 1, 100, 0, 0, 0, 0, 0}, "did not fire"},
        {0, {1, 1, 100, 9, 0, 0, 0, 0}, "without spending ammunition"},
        {0, {1, 1, 0, 0, 0, 0, 0, 0}, "never held its weapon"},
        {1, {1, 1, 100, 1, 0, 0, 0, 0}, "fired with no ammunition"},
        {2, {1, 1, 100, 9, 0, 9, 0, 0}, "never entered its alternate mode"},
        {3, {1, 1, 100, 9, 1, 9, 0, 0}, "one round short"},
        {4, {1, 1, 100, 9, 1, 9, 0, 0}, "entered its locked alternate mode"},
        {4, {1, 1, 100, 9, 0, 9, 1, 0}, "has its alternate mode unlocked"},
    };
    const RunnerArms never = {.seated = 1, .ready = 0};
    const RunnerScenario *first = runner_scenario_find("weapon-fire-0-3");
    for (size_t i = 0; first && i < sizeof faults / sizeof faults[0]; ++i) {
        CHECK(!play_arms(first, faults[i].pass, 1, &faults[i].arms, &script) && strstr(script.failure, faults[i].failure) &&
                  strstr(script.failure, "seat 1 with weapon 1 "),
              "fault %zu: %s", i, script.failure);
    }
    CHECK(first && !play_arms(first, 1, 1, &never, &script) && strstr(script.failure, "was never ready"), "never ready: %s",
          script.failure);

    /* The Cerebral Bore on seat 2 may find a target or none. A shot takes its round, and an empty bore fires none. */
    const RunnerScenario *bore = runner_scenario_find("weapon-fire-16-19");
    const RunnerArms locked_on = {1, 1, 100, 9, 0, 1, 0, 0}, free_shot = {1, 1, 100, 9, 0, 0, 0, 0};
    CHECK(bore && bore->match.loadouts[2] == 18 && play_arms(bore, 0, 2, &locked_on, &script), "a bore with a target: %s",
          script.failure);
    CHECK(bore && !play_arms(bore, 0, 2, &free_shot, &script) && strstr(script.failure, "without spending"),
          "a bore that spends nothing: %s", script.failure);
    CHECK(bore && !play_arms(bore, 1, 2, &locked_on, &script) && strstr(script.failure, "with no ammunition"),
          "an empty bore: %s", script.failure);

    /* A pass in which a player was shot down counts for nothing: it runs again, and only a few times. */
    const RunnerArms shot_down = {.seated = 1, .ready = 1, .held = 100, .down = 40};
    CHECK(first && play_arms(first, 1, 1, &shot_down, &script), "a pass runs again: %s", script.failure);
    if (first) {
        RunnerPad pads[RUNNER_PADS];
        const RunnerArms down[RUNNER_SEATS] = {shot_down, shot_down, shot_down, shot_down};
        const RunnerView view = {.owner = RUNNER_OWNER_NONE, .match = 1, .level = 27, .arms = down};
        runner_script_begin(&script, first);
        while (first->steps[script.step].kind != RUNNER_STEP_ARMS) ++script.step;
        for (int i = 0; i < 100000 && script.status == RUNNER_RUNNING; ++i) runner_script_poll(&script, &view, pads);
        CHECK(script.status == RUNNER_FAILED && strstr(script.failure, "shot down in every try"), "always down: %s",
              script.failure);
    }
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        (void)fprintf(stderr, "usage: test_runner <fps-floors.txt> <default scenario id>...\n");
        return 2;
    }
    test_catalog();
    test_seeds();
    test_seat_weapon();
    test_match_spec();
    test_console_steps();
    test_stats();
    test_bots_step();
    test_script();
    test_pause_screen_size();
    test_boss_step();
    /* The default ids, then the weapon checks after their word and the permutations after theirs. */
    int fire = argc, perms = argc;
    for (int i = 2; i < argc; ++i) {
        if (!strcmp(argv[i], "--weapon-fire")) fire = i;
        if (!strcmp(argv[i], "--permutations")) perms = i;
    }
    CHECK(fire < perms && perms < argc, "the weapon checks come before the permutations");
    test_runner_list(argv[1], fire - 2, argv + 2);
    if (fire < perms && perms < argc) {
        test_weapon_fire(perms - fire - 1, argv + fire + 1);
        test_permutations(argc - perms - 1, argv + perms + 1);
    }
    if (failures) (void)fprintf(stderr, "%d checks failed\n", failures);
    return failures != 0;
}
