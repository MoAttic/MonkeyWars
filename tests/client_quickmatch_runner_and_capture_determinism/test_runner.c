/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The runner's options, seeds, script, match requests, frame statistics, measured run and early
 * shutdown at every odd size and rate, with fakes at the game, pad, screen and SDL seams. The run
 * reports go into the folder of the runs. No window opens. */
#include "../test_text.h"
#include "client/cl_runner.h"
#include "client/cl_runner_catalog.h"
#include "client/cl_runner_match.h"
#include "client/cl_runner_rig.h"
#include "client/cl_runner_script.h"
#include "client/cl_runner_stats.h"
#include "game/include/PORT/RUNNER_MATCH.H"
#include "input/in_script.h"
#include "motech/status.h"
#include "poisoned.h"
#include "qcommon/com_rng.h"
#include "ui/ui_screen.h"
#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>

enum { WORDS_MAX = 16, WORD_BYTES = 512, FRAMES = 64, REPORT_BYTES = 65536, MEASURED_POLLS = 101 };

static uint64_t now_ns = 1;
static unsigned quits;
static int match_runs;
static Digest *sink;

Uint64 SDL_GetTicksNS(void) {
    return now_ns;
}

/** No device of this test is a real controller. */
bool SDL_IsJoystickVirtual(SDL_JoystickID id) {
    (void)id;
    return true;
}

bool SDL_PushEvent(SDL_Event *event) {
    quits += event->type == SDL_EVENT_QUIT;
    return true;
}

const char *SDL_GetError(void) {
    return "";
}

int UI_ScreenTop(int layer) {
    (void)layer;
    return -1;
}

int Runner_MatchInPlay(void) {
    return match_runs;
}

int Runner_LevelInPlay(void) {
    return match_runs ? RUNNER_LEVEL_HOPELESS : -1;
}

int Runner_BotsSeated(void) {
    return 0;
}

int Chickens_Alive(void) {
    return 0;
}

int Chickens_Apart(void) {
    return 0;
}

int Runner_ConsoleOpen(void) {
    return 0;
}

void Weapon_CheckArms(int condition, int restart, RunnerArms arms[RUNNER_SEATS]) {
    (void)condition;
    (void)restart;
    (void)arms;
}

int IN_ScriptPad(int player, uint16_t buttons, int stick_x, int stick_y) {
    Digest_Int(sink, player);
    Digest_Int(sink, buttons);
    Digest_Int(sink, stick_x);
    Digest_Int(sink, stick_y);
    return 0;
}

uint64_t Com_RngSharedStep(void) {
    return 0;
}

int Com_RngSharedWrite(uint8_t *bytes) {
    (void)bytes;
    return MOTECH_OK;
}

/* Boots the runner with the words after the program name. The words live until the process ends. */
static int boot(const char *const *words, size_t count) {
    static char text[WORDS_MAX][WORD_BYTES];
    static char *line[WORDS_MAX + 1];
    Test_Check(count < WORDS_MAX, "the words fit");
    Test_Text(text[0], WORD_BYTES, "game");
    for (size_t i = 0; i < count; ++i)
        Test_Text(text[i + 1], WORD_BYTES, "%s", words[i]);
    for (size_t i = 0; i <= count; ++i)
        line[i] = text[i];
    line[count + 1] = nullptr;
    int argc = (int)count + 1;
    char **argv = line;
    return RageRunner_Boot(&argc, &argv);
}

static void refused_lines(Digest *digest) {
    static const char *const lines[][5] = {
        {"+set", "a", "1"},
        {"--runner"},
        {"--runner", "menus", "--runner-report"},
        {"--runner-summary"},
        {"--runner", "no-such"},
        {"--runner", "menus", "--runner-speed", "1001"},
        {"--runner", "menus", "--runner-speed", "2147483648"},
        {"--runner", "menus", "--runner-steps", "start nonsense"},
        {"--runner", "menus", "--runner-arena", "nowhere"},
        {"--runner", "menus", "--runner-bots", "1"},
        {"--runner", "menus", "--runner-viewports", "65"},
    };
    for (size_t i = 0; i < sizeof lines / sizeof lines[0]; ++i) {
        size_t count = 0;
        while (count < 5 && lines[i][count])
            ++count;
        const int answer = boot(lines[i], count);
        Test_Check(answer == (i == 0 ? -1 : 2), "a wrong line is refused");
        Digest_Int(digest, answer);
    }
    Test_Check(RageRunner_Speed() == 1 && RageRunner_Exit(7) == 7, "no scenario runs");
}

static void take_match(Digest *digest, const RunnerMatch *match) {
    Digest_Bytes(digest, match, sizeof *match);
}

static void catalog_and_seeds(Digest *digest, const Cell *cell) {
    for (size_t i = 0; i < runner_scenario_count(); ++i) {
        const RunnerScenario *scenario = runner_scenario(i);
        Digest_Text(digest, scenario->id);
        take_match(digest, &scenario->match);
        Digest_Int(digest, (int64_t)runner_scenario_steps(scenario));
    }
    RunnerMatch match = runner_scenario_find("menus")->match;
    static const struct {
        const char *value;
        RunnerSeedKind kind;
        int taken;
    } seeds[] = {
        {"4", RUNNER_SEED_BOTS, 1},
        {"16", RUNNER_SEED_BOTS, 1},
        {"33", RUNNER_SEED_BOTS, 1},
        {"64", RUNNER_SEED_BOTS, 1},
        {"65", RUNNER_SEED_BOTS, 0},
        {"35", RUNNER_SEED_ARENA, 1},
        {"36", RUNNER_SEED_ARENA, 0},
        {"0,-,random,18", RUNNER_SEED_CHARACTERS, 1},
        {"19", RUNNER_SEED_CHARACTERS, 0},
        {"21,0", RUNNER_SEED_LOADOUTS, 1},
        {"2147483647", RUNNER_SEED_LOADOUTS, 0},
        {"0", RUNNER_SEED_VIEWPORTS, 1},
        {"", RUNNER_SEED_VIEWPORTS, 0},
    };
    for (size_t i = 0; i < sizeof seeds / sizeof seeds[0]; ++i) {
        char error[128];
        memset(error, cell->poison, sizeof error);
        Test_Check(runner_seed_apply(&match, seeds[i].kind, seeds[i].value, error, sizeof error) ==
                       seeds[i].taken,
                   "a seed is taken or refused");
        if (!seeds[i].taken)
            Digest_Text(digest, error);
        take_match(digest, &match);
    }
}

/* A script that marks the screen, idles one poll and requires the size again. change is taken off
 * the height. */
static void screen_script(Digest *digest, const Cell *cell, int change) {
    RunnerStep steps[8];
    int bad = 0;
    memset(steps, cell->poison, sizeof steps);
    Test_Check(runner_steps_parse("mark idle=1 same", steps, 8, &bad) == 3, "the steps parse");
    const RunnerScenario scenario = {.id = "screen", .steps = steps};
    static RunnerScript script;
    memset(&script, cell->poison, sizeof script);
    runner_script_begin(&script, &scenario);
    RunnerView view = {
        .owner = RUNNER_OWNER_NONE, .screen_w = cell->width, .screen_h = cell->height};
    RunnerPad pads[RUNNER_PADS];
    while (script.status == RUNNER_RUNNING) {
        memset(pads, cell->poison, sizeof pads);
        runner_script_poll(&script, &view, pads);
        view.screen_h = cell->height - change;
        Digest_Int(digest, pads[0].buttons);
        Test_Check(script.poll < 1000, "the script ends");
    }
    Test_Check(script.status == (change ? RUNNER_FAILED : RUNNER_PASSED),
               "a changed screen size fails");
    Digest_Int(digest, script.poll);
    Digest_Text(digest, script.failure);
}

static void match_requests(Digest *digest, const Cell *cell) {
    Com_MatchSpec spec, back;
    memset(&spec, cell->poison, sizeof spec);
    Com_MatchSpecDefault(&spec);
    spec.map = cell->width % COM_MATCH_LEVELS;
    char error[128];
    memset(error, cell->poison, sizeof error);
    Test_Check(Runner_RequestMatch(&spec, error, sizeof error) && Runner_MatchPending(),
               "requested");
    RunnerMatch match;
    memset(&match, cell->poison, sizeof match);
    Test_Check(!Runner_TakeMatch(RUNNER_OWNER_OPTIONS, &match) &&
                   Poison_Untouched(&match, sizeof match, cell->poison),
               "not from another screen");
    Test_Check(Runner_TakeMatch(RUNNER_OWNER_MAIN_MENU, &match) &&
                   !Runner_TakeMatch(RUNNER_OWNER_MAIN_MENU, &match),
               "taken once");
    take_match(digest, &match);
    memset(&back, cell->poison, sizeof back);
    Runner_MatchToSpec(&back, &match);
    char first[256], second[256];
    Test_Check(Com_MatchSpecFormat(&spec, first, sizeof first) &&
                   Com_MatchSpecFormat(&back, second, sizeof second) && strcmp(first, second) == 0,
               "the request is the spec");
    Digest_Text(digest, second);

    Test_Check(Runner_RequestMatch(&spec, error, sizeof error), "requested again");
    Runner_CancelMatch();
    Test_Check(!Runner_MatchPending(), "cancelled");
    spec.map = COM_MATCH_LEVELS;
    Test_Check(!Runner_RequestMatch(&spec, error, sizeof error) && !Runner_MatchPending(),
               "an invalid spec");
    Digest_Text(digest, error);

    Test_Check(!Runner_RequestRoundEnd(false, error, sizeof error), "no match is in play");
    Digest_Text(digest, error);
    Test_Check(Runner_RequestRoundEnd(true, error, sizeof error) &&
                   Runner_TakeRoundEnd(RUNNER_END_TIME_UP) &&
                   !Runner_TakeRoundEnd(RUNNER_END_TIME_UP),
               "one round end a request");
    Test_Check(Runner_RequestRoundEnd(true, error, sizeof error), "requested");
    Runner_CancelRoundEnd();
    Test_Check(!Runner_TakeRoundEnd(RUNNER_END_TIME_UP), "dropped");
}

static void frame_statistics(Digest *digest, const Cell *cell) {
    uint32_t us[FRAMES];
    float ms[FRAMES];
    memset(us, cell->poison, sizeof us);
    memset(ms, cell->poison, sizeof ms);
    RunnerFrames frames;
    RunnerSeries series;
    runner_frames_init(&frames, us, FRAMES);
    runner_series_init(&series, ms, FRAMES);
    runner_frames_add(&frames, 0);
    runner_frames_add(&frames, UINT64_MAX);
    const double odd[] = {(double)NAN, -1.0, (double)INFINITY, 1e300};
    for (size_t i = 0; i < sizeof odd / sizeof odd[0]; ++i)
        runner_series_add(&series, odd[i]);
    for (int i = 0; i < FRAMES; ++i) {
        runner_frames_add(&frames, UINT64_C(1000000000) / (uint64_t)cell->hz);
        runner_series_add(&series, 1000.0 / cell->hz);
    }
    Test_Check(frames.count == FRAMES && frames.dropped == 2 && series.dropped == 4,
               "a full buffer drops");
    RunnerStats stats;
    RunnerSeriesStats series_stats;
    memset(&stats, cell->poison, sizeof stats);
    memset(&series_stats, cell->poison, sizeof series_stats);
    Test_Check(runner_stats_compute(&frames, &stats) &&
                   runner_series_compute(&series, &series_stats),
               "computed");
    Test_Check(us[0] == 1 && us[FRAMES - 1] == UINT32_MAX && ms[0] == 0.0f,
               "the extremes are clamped");
    Digest_Bytes(digest, us, sizeof us);
    Digest_Bytes(digest, ms, sizeof ms);
    Digest_Bytes(digest, &stats, sizeof stats);
    Digest_Bytes(digest, &series_stats, sizeof series_stats);

    RunnerFloor floors[2];
    memset(floors, cell->poison, sizeof floors);
    int bad = 0;
    Test_Check(runner_floors_parse("# floors\nmenus 37 60\n", floors, 2, &bad) == 1 &&
                   !runner_floor_met(&floors[0], &stats),
               "the slowest frame is under the floor");
    Test_Check(runner_floors_parse("menus 60 37\n", floors, 2, &bad) == -1 && bad == 1,
               "p1 under min");
}

static const char *slurp(const char *path) {
    static char text[REPORT_BYTES];
    FILE *f = fopen(path, "rb");
    if (!f)
        abort(); /* no report to read */
    text[fread(text, 1, sizeof text - 1, f)] = 0;
    Test_Close(f);
    return text;
}

/* Digests the report from the key to the first closer, or to its end. The host's times and memory
 * stay out. */
static void take_part(Digest *digest, const char *report, const char *key, char closer) {
    const char *at = strstr(report, key);
    if (!at)
        abort(); /* the report lost a part */
    const char *end = closer ? strchr(at, closer) : nullptr;
    Digest_Bytes(digest, at, end ? (size_t)(end - at) : strlen(at));
}

static const char *start_run(const char *steps, const char *name) {
    static char report[WORD_BYTES];
    Test_Text(report, sizeof report, "%s/%s", poisoned_folder, name);
    const char *const words[] = {"--runner",       "menus", "--runner-speed",  "0",
                                 "--runner-steps", steps,   "--runner-report", report};
    Test_Check(boot(words, sizeof words / sizeof words[0]) == -1 && RageRunner_Speed() == 0,
               "the run starts");
    RunnerPresentation presentation = {.unlock = 0, .vsync = 1, .cap_max = 0};
    RageRunner_Unlock(&presentation);
    Test_Check(presentation.unlock == 1 && presentation.vsync == 0 && presentation.cap_max == 1,
               "unlocked");
    RageRunner_LiveOpen();
    return report;
}

static void one_frame(const Cell *cell, int poll) {
    RageRunner_Poll();
    /* Two long stalls among the frames of the cell's rate. */
    now_ns += UINT64_C(1000000000) / (uint64_t)(poll == 40 || poll == 80 ? 7 : cell->hz);
    RageRunner_UnlockCheck(1);
    RageRunner_Picture();
    RageRunner_Interval();
}

static void measured_run(Digest *digest, const Cell *cell) {
    match_runs = 1;
    const char *path = start_run("measure=101", "run.json");
    for (int poll = 1; poll <= MEASURED_POLLS + 1 && !quits; ++poll)
        one_frame(cell, poll);
    Test_Check(quits == 1, "the window is asked to close once");
    RageRunner_Interval();
    RageRunner_LiveClose();
    Test_Check(quits == 1 && RageRunner_Exit(5) == 0, "the run passed");
    const char *report = slurp(path);
    take_part(digest, report, "\"status\": ", ',');
    take_part(digest, report, "\"fps\": ", '}');
    take_part(digest, report, "\"screens\": ", 0);
    Test_Check(strstr(report, "\"frames\": 100, \"seconds\"") != nullptr, "100 frames");
}

static void early_close(Digest *digest, const Cell *cell) {
    sink = digest;
    const char *path = start_run("measure=101", "early.json");
    for (int poll = 1; poll <= 10; ++poll)
        one_frame(cell, poll);
    RageRunner_LiveClose();
    RageRunner_LiveClose();
    Test_Check(quits == 0 && RageRunner_Exit(0) == 1, "a run cut short fails");
    const char *report = slurp(path);
    take_part(digest, report, "\"failure\": ", ',');
    take_part(digest, report, "\"fps\": ", '}');
    take_part(digest, report, "\"screens\": ", 0);
    Test_Check(strstr(report, "the game ended at step 1") != nullptr, "the reason");
}

static void scenario(Digest *digest, const Cell *cell) {
    sink = digest;
    refused_lines(digest);
    catalog_and_seeds(digest, cell);
    screen_script(digest, cell, 0);
    screen_script(digest, cell, 1);
    match_requests(digest, cell);
    frame_statistics(digest, cell);
    measured_run(digest, cell);
}

static size_t rate_cells(Cell cells[CELLS_MAX]) {
    for (size_t rate = 0; rate < MATRIX_RATES; ++rate)
        cells[rate] = (Cell){.hz = Matrix_Rate(rate)};
    return MATRIX_RATES;
}

/* The log holds host times and memory, so it stays out of the digest. */
static const PoisonedMatrix matrices[] = {{"scenario", scenario, Matrix_Fill, false},
                                          {"early_close", early_close, rate_cells, false}};
const PoisonedSuite poisoned_suite = {matrices, 2};
