/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scenario runner (cl_runner.h). Three threads meet here, each through its own seam:
 *   the game thread runs the script once per tick (RageRunner_Poll, which presses the scripted pads through the input
 *   map) and asks for a match (Runner_*, PORT/RUNNER_MATCH.H);
 *   the window thread presents pictures and runs the frame loop's rig calls (cl_runner_rig.h), which time every picture;
 *   the runner's state crosses between them in atomics, and the report is written on the window thread once the script
 *   ended, after the last picture of the measured window was counted. */
#include "cl_runner.h"
#include "cl_runner_catalog.h"
#include "cl_runner_match.h"
#include "cl_runner_script.h"
#include "cl_runner_stats.h"
#include "cl_runner_render.h"
#include "cl_runner_rig.h"
#include "input/in_script.h"
#include "qcommon/com_rng.h"
#include "motech/status.h"
#include "ui/screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include <SDL3/SDL.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32)
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#endif

enum { FRAME_CAPACITY = 1u << 18, FLOORS_MAX = 64, ARGS_EXTRA = 24, STEPS_MAX = 256, PIXEL_W = 284, PIXEL_H = 222 };

static struct {
    const RunnerScenario *scenario;
    const char *report_path, *floors_path;
    int speed;
    /* game thread */
    RunnerScript script;
    RunnerPad pads[RUNNER_PADS];
    const char *console_queue[16];
    int console_head, console_tail, console_open;
    RunnerMatch seated;
    int seated_known;
    int cheats_matched, cheat_flags, cheats_known;
    /* The stage opponents of kinds 12 to 15 the match placed (Runner_NoteStageOpponent), by kind, and the
     * level the running match plays, so a report names the boss encounter it played. */
    unsigned boss_kinds;
    int boss_control[RUNNER_BOSS_KINDS], boss_shield[RUNNER_BOSS_KINDS], boss_count[RUNNER_BOSS_KINDS];
    int match_was_running, match_level;
    RunnerArms arms[RUNNER_SEATS]; /* what the pinned weapons did in the running weapon check */
    /* The renderer's diagnostics (cl_runner_render.h) summed over the measured window, and the game frames at both ends of it. */
    RunnerRenderTotals render_totals;
    int window_began, window_ended;
    unsigned long long frames_begin, frames_end;
    double cpu_begin, cpu_end; /* process CPU time (ms) at both ends of the measured window */
    /* --runner-frame-hashes FILE: one line per game frame, the hash of the game's own picture, so two builds of the
     * same scenario can be compared picture for picture. */
    FILE *hash_file;
    unsigned long long hash_frames;
    /* --runner-present-hashes FILE: one line per picture the window shows: its number, whether it was interpolated, the
     * game frame it shows, whether the pause menu was up and the hash of its pixels. The pictures of one game frame under
     * the pause are checked against each other (runner_frozen_note) and the report counts the ones that differ. */
    FILE *present_file;
    unsigned long long present_count, game_frames;
    RunnerFrozen frozen;
    atomic_int owner; /* the screen the game showed at the last pad poll */
    /* crossing threads */
    atomic_int measuring, ended, reported, status;
    /* window thread */
    uint64_t last_picture_ns, start_ns;
    RunnerFrames frames;
    /* The CPU and GPU milliseconds of each picture of the window, from the process CPU time and the sum of the timed
     * passes (CPU wall time of a pass where the GPU timer did not answer) between one picture and the last. */
    RunnerSeries cpu_series, gpu_series;
    double last_cpu_ms, last_gpu_ms;
    char **argv;
} run = {.speed = -1};
static float cpu_series_storage[FRAME_CAPACITY], gpu_series_storage[FRAME_CAPACITY];

static uint32_t frame_storage[FRAME_CAPACITY];
static double process_cpu_ms(void);

/* ---- the renderer's diagnostics (cl_runner_render.h) */

static RunnerRenderHooks render_hooks;

void runner_render_install(const RunnerRenderHooks *hooks)
{
    render_hooks = hooks ? *hooks : (RunnerRenderHooks){0};
}

static int runner_render_last(RunnerRenderFrame *out)
{
    return render_hooks.last && render_hooks.last(out);
}

static void runner_render_add(RunnerRenderTotals *totals, const RunnerRenderFrame *frame)
{
    ++totals->pictures;
    totals->frame.items += frame->items;
    totals->frame.fills += frame->fills;
    totals->frame.texrects += frame->texrects;
    totals->frame.draws += frame->draws;
    totals->frame.passes += frame->passes;
    totals->frame.skipped_unsupported += frame->skipped_unsupported;
    totals->frame.skipped_missing += frame->skipped_missing;
}

/* ---- options */

/* The ids of a layer: default or slice (the default set), permutation (the combination space), or all. A word after it
 * keeps only the ids that hold it, so --runner-list permutation 3p-hopeless picks a piece of the matrix. */
static void print_list(const char *which, const char *filter)
{
    const int all = which && !strcmp(which, "all");
    const int perm = which && !strcmp(which, "permutation");
    for (size_t i = 0; i < runner_scenario_count(); ++i) {
        const RunnerScenario *s = runner_scenario(i);
        const int layer = runner_scenario_layer(s);
        if (!(all || (perm ? layer == RUNNER_LAYER_PERMUTATION : layer == RUNNER_LAYER_SLICE))) continue;
        if (filter && !strstr(s->id, filter)) continue;
        printf("%s\n", s->id);
    }
}

static void print_match(FILE *f, const RunnerMatch *m)
{
    fprintf(f, "{\"start\": \"%s\", \"humans\": %d, \"bots\": %d, \"level\": %d, \"level_name\": ",
            m->start == RUNNER_ATTRACT ? "attract" : "quickmatch", m->humans, m->bots, m->level);
    runner_json_string(f, runner_level_name(m->level));
    fprintf(f, ", \"kind\": %d, \"minutes\": %d, \"characters\": [%d, %d, %d, %d]", m->kind, m->minutes,
            m->characters[0], m->characters[1], m->characters[2], m->characters[3]);
    fprintf(f, ", \"viewports\": %d, \"loadouts\": [%d, %d, %d, %d]}", m->viewports, m->loadouts[0], m->loadouts[1],
            m->loadouts[2], m->loadouts[3]);
}

static const char *suite_name(RunnerSuite suite)
{
    return suite == RUNNER_SUITE_DEMO ? "demo" : suite == RUNNER_SUITE_MENU ? "menu" : "gameplay";
}

static void print_catalog(void)
{
    printf("{\n  \"demos\": [\n");
    for (size_t i = 0; i < runner_demo_count(); ++i) {
        const RunnerDemo *d = runner_demo(i);
        printf("    {\"id\": %d, \"slug\": \"%s\", \"bots\": %d, \"level\": %d, \"level_name\": ", d->id, d->slug,
               d->bots, d->level);
        runner_json_string(stdout, runner_level_name(d->level));
        printf(", \"kind\": %d, \"humans\": 0, \"inputs\": \"bot AI\", \"seconds\": %d}%s\n", RUNNER_DEMO_KIND,
               RUNNER_DEMO_SECONDS, i + 1 < runner_demo_count() ? "," : "");
    }
    printf("  ],\n  \"scenarios\": [\n");
    for (size_t i = 0; i < runner_scenario_count(); ++i) {
        const RunnerScenario *s = runner_scenario(i);
        printf("    {\"id\": \"%s\", \"name\": ", s->id);
        runner_json_string(stdout, s->name);
        printf(", \"suite\": \"%s\", \"default\": %s, \"gated\": %s, \"speed\": %d, \"steps\": %zu, \"title\": ",
               suite_name(s->suite), s->priority == 1 ? "true" : "false", s->gated ? "true" : "false", s->speed,
               runner_scenario_steps(s));
        runner_json_string(stdout, s->title);
        printf(", \"covers\": ");
        runner_json_string(stdout, s->covers);
        printf(", \"match\": ");
        print_match(stdout, &s->match);
        printf("}%s\n", i + 1 < runner_scenario_count() ? "," : "");
    }
    printf("  ]\n}\n");
}

static char *read_text(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    char *text = NULL;
    size_t length = 0;
    for (;;) {
        char *grown = realloc(text, length + 4097);
        if (!grown) {
            free(text);
            fclose(f);
            return NULL;
        }
        text = grown;
        const size_t got = fread(text + length, 1, 4096, f);
        length += got;
        if (got < 4096) break;
    }
    fclose(f);
    text[length] = 0;
    return text;
}

/* A number after "key": in our own report text. */
static int report_number(const char *text, const char *key, double *value)
{
    char pattern[64];
    snprintf(pattern, sizeof pattern, "\"%s\": ", key);
    const char *at = strstr(text, pattern);
    return at && sscanf(at + strlen(pattern), "%lf", value) == 1;
}

static int summarize(const char *dir)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/summary.json", dir);
    FILE *out = fopen(path, "w");
    if (!out) {
        fprintf(stderr, "runner: cannot write %s\n", path);
        return 1;
    }
    int failed = 0, ran = 0;
    fprintf(out, "{\"scenarios\": [");
    printf("%-26s %-48s %-6s %8s %8s %8s %8s %8s %8s %8s %8s %8s\n", "scenario", "name", "result", "min fps", "max fps",
           "p1", "p5", "median", "mean", "p99 ms", "frames", "rss MiB");
    for (size_t i = 0; i < runner_scenario_count(); ++i) {
        const RunnerScenario *s = runner_scenario(i);
        snprintf(path, sizeof path, "%s/%s.json", dir, s->id);
        char *text = read_text(path);
        if (!text) continue;
        double min = 0, max = 0, p1 = 0, p5 = 0, median = 0, mean = 0, p99 = 0, frames = 0, rss = 0;
        const int passed = strstr(text, "\"status\": \"passed\"") != NULL;
        (void)report_number(text, "min_fps", &min);
        (void)report_number(text, "max_fps", &max);
        (void)report_number(text, "p1_fps", &p1);
        (void)report_number(text, "p5_fps", &p5);
        (void)report_number(text, "median_fps", &median);
        (void)report_number(text, "mean_fps", &mean);
        (void)report_number(text, "p99_ms", &p99);
        (void)report_number(text, "frames", &frames);
        (void)report_number(text, "peak_rss_kib", &rss);
        printf("%-26s %-48s %-6s %8.1f %8.1f %8.1f %8.1f %8.1f %8.1f %8.2f %8.0f %8.1f\n", s->id, s->name,
               passed ? "pass" : "FAIL", min, max, p1, p5, median, mean, p99, frames, rss / 1024.0);
        fprintf(out, "%s%s", ran ? ",\n" : "\n", text);
        free(text);
        ++ran;
        failed += !passed;
    }
    fprintf(out, "\n], \"ran\": %d, \"failed\": %d}\n", ran, failed);
    fclose(out);
    printf("runner: %d scenarios, %d failed\n", ran, failed);
    return ran == 0 || failed != 0;
}

int RageRunner_Boot(int *argc, char ***argv)
{
    const char *scenario = NULL, *steps_text = NULL;
    const char *seeds[RUNNER_SEED_KINDS] = {NULL};
    int seeded = 0;
    char **in = *argv;
    int n = *argc;
    for (int i = 1; i < n; ++i) {
        const char *value = i + 1 < n ? in[i + 1] : NULL;
        if (!strcmp(in[i], "--runner-list")) {
            print_list(value, i + 2 < n && strncmp(in[i + 2], "--", 2) ? in[i + 2] : NULL);
            return 0;
        }
        if (!strcmp(in[i], "--runner-catalog")) {
            print_catalog();
            return 0;
        }
        if (!strcmp(in[i], "--runner-summary") && value) return summarize(value);
    }
    /* Copy every argument but the runner's own, then add the run's settings to the run line. */
    char **out = calloc((size_t)n + ARGS_EXTRA, sizeof *out);
    if (!out) return 1;
    int count = 0;
    for (int i = 0; i < n; ++i) {
        const char *value = i + 1 < n ? in[i + 1] : NULL;
        if (!strcmp(in[i], "--runner") && value) scenario = in[++i];
        else if (!strcmp(in[i], "--runner-report") && value) run.report_path = in[++i];
        else if (!strcmp(in[i], "--runner-frame-hashes") && value) {
            run.hash_file = fopen(in[++i], "w");
            if (run.hash_file) setvbuf(run.hash_file, NULL, _IOLBF, 0);
            else fprintf(stderr, "runner: cannot write %s\n", in[i]);
        }
        else if (!strcmp(in[i], "--runner-present-hashes") && value) {
            run.present_file = fopen(in[++i], "w");
            if (run.present_file) setvbuf(run.present_file, NULL, _IOLBF, 0);
            else fprintf(stderr, "runner: cannot write %s\n", in[i]);
        }
        else if (!strcmp(in[i], "--runner-floors") && value) run.floors_path = in[++i];
        else if (!strcmp(in[i], "--runner-speed") && value) run.speed = atoi(in[++i]);
        else if (!strcmp(in[i], "--runner-steps") && value) steps_text = in[++i];
        else if (!strcmp(in[i], "--runner-bots") && value) seeds[RUNNER_SEED_BOTS] = in[++i], seeded = 1;
        else if (!strcmp(in[i], "--runner-arena") && value) seeds[RUNNER_SEED_ARENA] = in[++i], seeded = 1;
        else if (!strcmp(in[i], "--runner-characters") && value) seeds[RUNNER_SEED_CHARACTERS] = in[++i], seeded = 1;
        else if (!strcmp(in[i], "--runner-loadouts") && value) seeds[RUNNER_SEED_LOADOUTS] = in[++i], seeded = 1;
        else if (!strcmp(in[i], "--runner-viewports") && value) seeds[RUNNER_SEED_VIEWPORTS] = in[++i], seeded = 1;
        else out[count++] = in[i];
    }
    if (!scenario) {
        free(out);
        return -1;
    }
    run.scenario = runner_scenario_find(scenario);
    if (!run.scenario) {
        fprintf(stderr, "runner: no scenario %s (--runner-list all names them)\n", scenario);
        free(out);
        return 2;
    }
    if (steps_text) {
        /* The scenario's match with steps given as words: an exploration or a script under authoring. */
        static RunnerStep steps[STEPS_MAX];
        static RunnerScenario scripted;
        int bad = 0;
        if (runner_steps_parse(steps_text, steps, STEPS_MAX, &bad) < 0) {
            fprintf(stderr, "runner: --runner-steps word %d is no step\n", bad + 1);
            free(out);
            return 2;
        }
        scripted = *run.scenario;
        scripted.steps = steps;
        scripted.gated = 0;
        run.scenario = &scripted;
    }
    if (seeded) {
        /* The scenario's match with the seeds the command line gives: a demo seated as asked, not a floor reference. */
        static RunnerScenario seed_scenario;
        char err[128] = "";
        seed_scenario = *run.scenario;
        seed_scenario.gated = 0;
        for (int kind = 0; kind < RUNNER_SEED_KINDS; ++kind) {
            if (seeds[kind] && !runner_seed_apply(&seed_scenario.match, (RunnerSeedKind)kind, seeds[kind], err, sizeof err)) {
                fprintf(stderr, "runner: %s\n", err);
                free(out);
                return 2;
            }
        }
        run.scenario = &seed_scenario;
    }
    if (run.speed < 0 || run.speed > 1000) run.speed = run.scenario->speed;
    static char *const settings[] = {
        "+set", "g_skipIntro", "1", "+set", "g_enableAllCheats", "1", "+set", "g_enableAllUnlocks", "1",
        "+set", "r_fpsUnlock", "1", "+set", "r_fpsCap", "max", "+set", "r_vsync", "0",
        "+set", "com_updateCheck", "0", "+set", "r_msaa", "0",
    };
    /* Place runner defaults ahead of caller +set flags so a caller can override e.g. +set g_enableAllUnlocks 0. */
    const size_t n_settings = sizeof settings / sizeof settings[0];
    if (count > 1)
        memmove(out + 1 + n_settings, out + 1, (count - 1) * sizeof out[0]);
    for (size_t i = 0; i < n_settings; ++i) out[1 + i] = settings[i];
    count += n_settings;
    out[count] = NULL;
    run.argv = out;
    *argc = count;
    *argv = out;
    runner_frames_init(&run.frames, frame_storage, FRAME_CAPACITY);
    runner_series_init(&run.cpu_series, cpu_series_storage, FRAME_CAPACITY);
    runner_series_init(&run.gpu_series, gpu_series_storage, FRAME_CAPACITY);
    runner_script_begin(&run.script, run.scenario);
    atomic_store(&run.status, 1);
    fprintf(stderr, "runner: scenario %s, %s (%s), speed %d\n", run.scenario->id, run.scenario->name,
            run.scenario->title, run.speed);
    return -1;
}

/* ---- the game thread: pads and match requests */

/* A console line typed as a player types it: the key that opens the console, the line as typed text, Enter, and the key that
 * closes it. They are window events, so the window thread's own key path (console_input.c, the console model, the game's
 * command queue) runs them, and the game thread only goes on playing its script. SDL_PushEvent is safe from any thread. */
static void push_console_key(SDL_Scancode scancode, SDL_Keycode key)
{
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.scancode = scancode;
    event.key.key = key;
    event.key.down = true;
    if (!SDL_PushEvent(&event)) fprintf(stderr, "runner: cannot queue a console key: %s\n", SDL_GetError());
    event.type = SDL_EVENT_KEY_UP;
    event.key.down = false;
    if (!SDL_PushEvent(&event)) fprintf(stderr, "runner: cannot queue a console key release: %s\n", SDL_GetError());
}
static void enqueue_console_line(const char *line)
{
    const int next = (run.console_tail + 1) & 15;
    if (next == run.console_head) {
        fprintf(stderr, "runner: console line queue full, dropping %s\n", line);
        return;
    }
    run.console_queue[run.console_tail] = line;
    run.console_tail = next;
}
static void step_console_queue(void)
{
    if (run.console_head == run.console_tail) return;
    if (!run.console_open) {
        /* Open the console first so the next frame's Sys_PollInput -> motech_engine_pump_input opens it before text arrives. */
        push_console_key(SDL_SCANCODE_GRAVE, SDLK_GRAVE);
        run.console_open = 1;
        return;
    }
    const char *line = run.console_queue[run.console_head];
    run.console_head = (run.console_head + 1) & 15;
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.text = line; /* static scenario text: it outlives the queue */
    if (!SDL_PushEvent(&event)) fprintf(stderr, "runner: cannot queue console text: %s\n", SDL_GetError());
    push_console_key(SDL_SCANCODE_RETURN, SDLK_RETURN);
    if (run.console_head == run.console_tail) {
        push_console_key(SDL_SCANCODE_GRAVE, SDLK_GRAVE);
        run.console_open = 0;
    }
    fprintf(stderr, "runner: console line typed at poll %ld: %s\n", run.script.poll, line);
}

/* The tick of a match whose Shared record is printed, so two runs of one seed can be compared by
 * their lines. */
enum { RNG_REPORT_STEP = 600 };

/* Prints the Shared record at step RNG_REPORT_STEP of a match. A poll runs once a tick, so a match
 * prints it once. */
static void print_match_rng(void) {
    if (Com_RngSharedStep() != RNG_REPORT_STEP)
        return;
    uint8_t bytes[COM_RNG_SNAPSHOT_BYTES];
    if (Com_RngSharedWrite(bytes) != MOTECH_OK) {
        fprintf(stderr, "runner: the Shared random record was not written at step %d\n",
                RNG_REPORT_STEP);
        abort();
    }
    char hex[2 * COM_RNG_SNAPSHOT_BYTES + 1];
    for (size_t i = 0; i < COM_RNG_SNAPSHOT_BYTES; ++i)
        snprintf(hex + 2 * i, 3, "%02x", bytes[i]);
    fprintf(stderr, "rng: step %d %s\n", RNG_REPORT_STEP, hex);
}

/* Runs the script's weapon check on the game for this tick. A script that ended, or a match that did, ends the check. */
static void check_arms(RunnerScript *script, int match)
{
    const int runs = match && script->status == RUNNER_RUNNING;
    Weapon_CheckArms(runs ? script->arms_condition : RUNNER_ARMS_NONE, script->arms_restart, run.arms);
    script->arms_restart = 0;
}

/* Logs what every seat of the match did in a pass of the weapon check the script just left or failed on. */
static void print_arms(const RunnerScript *script, size_t left)
{
    const size_t end = script->step + (script->status == RUNNER_FAILED);
    if (script->step < left)
        fprintf(stderr, "runner: a player was shot down, again: %s\n", script->scenario->steps[script->step].note);
    for (; left < end; ++left) {
        const RunnerStep *step = &script->scenario->steps[left];
        if (step->kind != RUNNER_STEP_ARMS_PRIMARY && step->kind != RUNNER_STEP_ARMS_ALTERNATE) continue;
        for (int seat = 0; seat < RUNNER_SEATS; ++seat) {
            const RunnerArms *a = &run.arms[seat];
            const char *name = runner_weapon_name(script->scenario->match.loadouts[seat]);
            fprintf(stderr, "runner: %s: seat %d %s held %d, primary %d, alternate %d, spent %d\n", step->note, seat,
                    name ? name : "?", a->held, a->primary, a->alternate, a->spent);
        }
    }
}

/**
 * Once per simulation tick: runs the script against what the game shows and presses the scripted pads through the map.
 */
void RageRunner_Poll(void)
{
    if (!run.scenario) return;
    {
        RunnerView view = {.owner = RUNNER_OWNER_NONE, .level = -1};
        /* The highest open notice or menu screen is the owner. The game says whether a match is in play and on which
         * level. The HUD layer holds the title backdrop between matches, so it cannot say. */
        const int notice = UI_ScreenTop(UI_LAYER_NOTICE);
        view.owner = notice >= 0 ? notice : UI_ScreenTop(UI_LAYER_MENU);
        atomic_store(&run.owner, view.owner);
        view.match = Runner_MatchInPlay() != 0;
        if (view.match) print_match_rng();
        view.level = Runner_LevelInPlay();
        view.bots = Runner_BotsSeated();
        if (run.seated_known) {
            view.seated_known = 1;
            view.seated_humans = run.seated.humans;
            view.seated_bots = run.seated.bots;
            view.seated_level = run.seated.level;
            view.seated_kind = run.seated.kind;
        }
        if (run.match_was_running && !view.match) {
            /* The match ended: its boss encounter went with it. */
            run.boss_kinds = 0;
        }
        run.match_was_running = view.match;
        if (view.match && view.level != run.match_level) {
            run.match_level = view.level;
            fprintf(stderr, "runner: match on level %d %s at poll %ld\n", view.level,
                    runner_level_name(view.level) ? runner_level_name(view.level) : "?", run.script.poll);
        }
        view.boss_kinds = run.boss_kinds;
        if (run.script.status == RUNNER_RUNNING) {
            if (view.screen_w != run.script.last.screen_w || view.screen_h != run.script.last.screen_h)
                fprintf(stderr, "runner: the game's screen is %dx%d at poll %ld, owner %d\n", view.screen_w,
                        view.screen_h, run.script.poll, view.owner);
            view.arms = run.arms;
            const size_t step = run.script.step;
            runner_script_poll(&run.script, &view, run.pads);
            print_arms(&run.script, step);
            check_arms(&run.script, view.match);
            if (run.script.console_requested) {
                run.script.console_requested = 0;
                if (run.script.console_text) enqueue_console_line(run.script.console_text);
            }
            step_console_queue();
            /* The game frames and the process CPU time at both ends of the measured window. */
            if (run.script.measuring && !run.window_began) {
                run.frames_begin = __atomic_load_n(&run.game_frames, __ATOMIC_RELAXED);
                run.cpu_begin = process_cpu_ms();
                run.window_began = 1;
            }
            if (run.script.status != RUNNER_RUNNING && run.window_began && !run.window_ended) {
                run.frames_end = __atomic_load_n(&run.game_frames, __ATOMIC_RELAXED);
                run.cpu_end = process_cpu_ms();
                run.window_ended = 1;
            }
            atomic_store(&run.measuring, run.script.measuring);
            if (run.script.status != RUNNER_RUNNING) atomic_store(&run.ended, 1);
        } else {
            memset(run.pads, 0, sizeof run.pads);
        }
    }
    for (int port = 0; port < RUNNER_PADS; ++port) {
        const int status = IN_ScriptPad(port, run.pads[port].buttons, run.pads[port].x, run.pads[port].y);
        if (status != 0) fprintf(stderr, "runner: the scripted pad of port %d was refused, status %d\n", port, status);
    }
}

int Runner_TakeMatch(int owner, RunnerMatch *match)
{
    if (Runner_TakeConsoleMatch(owner, match)) return 1;
    if (!run.scenario || !run.script.match_requested) return 0;
    /* The idle demo starts from the main menu or Press Any Button; Quickmatch is a main menu choice. */
    const int ready = run.scenario->match.start == RUNNER_ATTRACT
                          ? owner == RUNNER_OWNER_MAIN_MENU || owner == RUNNER_OWNER_PRESS_ANY_BUTTON
                          : owner == RUNNER_OWNER_MAIN_MENU;
    if (!ready) return 0;
    run.script.match_requested = 0;
    *match = run.scenario->match;
    return 1;
}

int Runner_TakeCheats(void)
{
    if (!run.scenario || !run.script.cheats_requested) return 0;
    run.script.cheats_requested = 0;
    return 1;
}

int Runner_TakeRoundEnd(int kind)
{
    if (kind == RUNNER_END_TIME_UP && Runner_TakeConsoleRoundEnd()) {
        fprintf(stderr, "runner: round end taken (endmatch)\n");
        return 1;
    }
    if (!run.scenario || run.script.round_end_requested != kind) return 0;
    run.script.round_end_requested = RUNNER_END_NONE;
    fprintf(stderr, "runner: round end taken (%s) at poll %ld\n", kind == RUNNER_END_WIN ? "win" : "time up",
            run.script.poll);
    return 1;
}

void Runner_NoteMatch(const RunnerMatch *seated)
{
    if (!run.scenario) return;
    run.seated = *seated;
    run.seated_known = 1;
    fprintf(stderr, "runner: match seated: %d humans, %d bots, level %d %s, characters %d %d %d %d, %d viewports, loadouts %d %d %d %d\n",
            seated->humans, seated->bots, seated->level,
            runner_level_name(seated->level) ? runner_level_name(seated->level) : "?", seated->characters[0],
            seated->characters[1], seated->characters[2], seated->characters[3], seated->viewports, seated->loadouts[0],
            seated->loadouts[1], seated->loadouts[2], seated->loadouts[3]);
}

/* A pinned seat's weapon, logged when the one it has selected changes. */
void Runner_NoteWeapon(int seat, int pinned, int selected, const char *name)
{
    static int last[8] = {-2, -2, -2, -2, -2, -2, -2, -2};
    if (!run.scenario || seat < 0 || seat >= 8 || last[seat] == selected) return;
    last[seat] = selected;
    fprintf(stderr, "runner: seat %d pinned to weapon %d (%.24s), has %d selected\n", seat, pinned, name ? name : "?",
            selected);
}

void Runner_NoteStageOpponent(int kind, int control_mode, int shield)
{
    if (!run.scenario) return;
    const int bit = kind - RUNNER_BOSS_KIND_FIRST;
    fprintf(stderr, "runner: stage opponent kind %d, control mode %d, bastille shield %d at poll %ld\n", kind,
            control_mode, shield, run.script.poll);
    if (bit < 0 || bit >= RUNNER_BOSS_KINDS) return;
    run.boss_kinds |= 1u << bit;
    run.boss_control[bit] = control_mode;
    run.boss_shield[bit] = shield;
    ++run.boss_count[bit];
}

void Runner_NoteCheats(int matched, int flags)
{
    if (!run.scenario) return;
    run.cheats_matched = matched;
    run.cheat_flags = flags;
    run.cheats_known = 1;
    fprintf(stderr, "runner: %d of 12 cheat codes matched, cheat word 0x%08x\n", matched, (unsigned)flags);
}

/* ---- the window thread: the frame loop's rig */

static long peak_rss_kib(void)
{
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS counters;
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof counters))
        return (long)(counters.PeakWorkingSetSize / 1024);
    return 0;
#else
    struct rusage usage;
    if (getrusage(RUSAGE_SELF, &usage)) return 0;
#if defined(__APPLE__)
    return (long)(usage.ru_maxrss / 1024);
#else
    return (long)usage.ru_maxrss;
#endif
#endif
}

/* CPU time of the whole process (every thread, the rasteriser's workers included) in ms. Unlike the wall time of a
 * picture it does not grow when other work shares the host, so it compares runs taken under different load. */
static double process_cpu_ms(void)
{
#if defined(_WIN32)
    FILETIME created, exited, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) return 0.0;
    ULARGE_INTEGER k, u;
    k.LowPart = kernel.dwLowDateTime, k.HighPart = kernel.dwHighDateTime;
    u.LowPart = user.dwLowDateTime, u.HighPart = user.dwHighDateTime;
    return (double)(k.QuadPart + u.QuadPart) / 10000.0; /* 100 ns units */
#else
    struct rusage usage;
    if (getrusage(RUSAGE_SELF, &usage)) return 0.0;
    return (double)(usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1e3 +
           (double)(usage.ru_utime.tv_usec + usage.ru_stime.tv_usec) / 1e3;
#endif
}

static void write_report(void)
{
    const RunnerScript *script = &run.script;
    RunnerStats stats;
    (void)runner_stats_compute(&run.frames, &stats);
    int passed = script->status == RUNNER_PASSED;
    char why[512];
    snprintf(why, sizeof why, "%s", script->failure);
    if (passed && run.scenario->gated && stats.frames == 0) {
        passed = 0;
        snprintf(why, sizeof why, "no frame was measured");
    }
    RunnerFloor floors[FLOORS_MAX];
    int floor_count = 0;
    const RunnerFloor *floor = NULL;
    if (run.floors_path) {
        char *text = read_text(run.floors_path);
        int bad = 0;
        floor_count = text ? runner_floors_parse(text, floors, FLOORS_MAX, &bad) : -1;
        free(text);
        if (floor_count < 0) {
            passed = 0;
            snprintf(why, sizeof why, "floor policy %s unreadable (line %d)", run.floors_path, bad);
            floor_count = 0;
        }
        floor = runner_floor_find(floors, floor_count, run.scenario->id);
        if (passed && run.scenario->gated && floor && !runner_floor_met(floor, &stats)) {
            passed = 0;
            snprintf(why, sizeof why, "FPS under the floor: min %.1f (floor %.1f), p1 %.1f (floor %.1f)", stats.min_fps,
                     floor->min_fps, stats.p1_fps, floor->p1_fps);
        }
    }
    atomic_store(&run.status, passed ? 0 : 1);
    const double wall = (double)(SDL_GetTicksNS() - run.start_ns) / 1e9;
    const long rss = peak_rss_kib();
    fprintf(stderr,
            "runner: %s %s in %.1f s, %ld polls: %zu frames, min %.1f max %.1f p1 %.1f p5 %.1f median %.1f mean %.1f "
            "FPS, p99 %.2f ms, peak RSS %.1f MiB%s%s\n",
            run.scenario->id, passed ? "passed" : "FAILED", wall, script->poll, stats.frames, stats.min_fps,
            stats.max_fps, stats.p1_fps, stats.p5_fps, stats.median_fps, stats.mean_fps, stats.p99_ms, rss / 1024.0,
            passed ? "" : ": ", passed ? "" : why);
    if (!run.report_path) return;
    FILE *f = fopen(run.report_path, "w");
    if (!f) {
        fprintf(stderr, "runner: cannot write %s\n", run.report_path);
        atomic_store(&run.status, 1);
        return;
    }
    fprintf(f, "{\"scenario\": \"%s\", \"name\": ", run.scenario->id);
    runner_json_string(f, run.scenario->name);
    fputs(", \"title\": ", f);
    runner_json_string(f, run.scenario->title);
    fprintf(f, ", \"suite\": \"%s\", \"status\": \"%s\", \"failure\": ", suite_name(run.scenario->suite),
            passed ? "passed" : "failed");
    runner_json_string(f, passed ? "" : why);
    fprintf(f, ",\n \"speed\": %d, \"unlock\": 1, \"cap\": \"max\", \"vsync\": 0, \"wall_seconds\": %.2f, \"polls\": %ld, "
               "\"peak_rss_kib\": %ld, \"dropped_frames\": %llu,\n \"fps\": ",
            run.speed, wall, script->poll, rss, (unsigned long long)run.frames.dropped);
    runner_json_stats(f, &stats);
    fputs(",\n \"frame_ms\": {\"cpu\": ", f);
    runner_json_series(f, &run.cpu_series);
    fputs(", \"gpu\": ", f);
    runner_json_series(f, &run.gpu_series);
    fputc('}', f);
    /* What the renderer drew over the measured window (cl_runner_render.h), summed over the pictures shown. All zero,
     * with available 0, in a run that has no renderer installed. */
    fprintf(f, ",\n \"render\": {\"available\": %d, \"pictures\": %llu, \"items\": %llu, \"fills\": %llu, "
               "\"texrects\": %llu, \"draws\": %llu, \"passes\": %llu, "
               "\"skipped_unsupported\": %llu, \"skipped_missing\": %llu}",
            run.render_totals.pictures ? 1 : 0, run.render_totals.pictures, run.render_totals.frame.items,
            run.render_totals.frame.fills, run.render_totals.frame.texrects, run.render_totals.frame.draws,
            run.render_totals.frame.passes,
            run.render_totals.frame.skipped_unsupported, run.render_totals.frame.skipped_missing);
    const double pictures = stats.frames ? (double)stats.frames : 1.0;
    /* The CPU the process spent over the same window, by picture and by game frame: the cost of one picture that
     * does not move with the load on the host. */
    const double cpu_ms = run.window_began ? (run.window_ended ? run.cpu_end : process_cpu_ms()) - run.cpu_begin : 0.0;
    const unsigned long long game_frames = run.window_began ? (run.window_ended ? run.frames_end : run.game_frames) - run.frames_begin : 0;
    fprintf(f, ",\n \"cpu\": {\"ms\": %.1f, \"ms_per_picture\": %.2f, \"ms_per_game_frame\": %.2f, "
               "\"game_frames\": %llu}",
            cpu_ms, cpu_ms / pictures, game_frames ? cpu_ms / (double)game_frames : 0.0, game_frames);
    if (run.present_file)
        fprintf(f, ",\n \"pause_flicker\": {\"presents\": %llu, \"compared\": %llu, \"flickers\": %llu, \"pictures\": %llu}",
                (unsigned long long)run.frozen.presents, (unsigned long long)run.frozen.compared,
                (unsigned long long)run.frozen.flickers, run.present_count);
    if (floor) fprintf(f, ",\n \"floor\": {\"min_fps\": %.2f, \"p1_fps\": %.2f}", floor->min_fps, floor->p1_fps);
    fprintf(f, ",\n \"requested\": ");
    print_match(f, &run.scenario->match);
    if (run.seated_known) {
        fprintf(f, ",\n \"seated\": ");
        print_match(f, &run.seated);
    }
    if (run.cheats_known)
        fprintf(f, ",\n \"cheats\": {\"matched\": %d, \"flags\": %d}", run.cheats_matched, run.cheat_flags);
    /* The boss encounter the run placed: for each opponent kind 12 to 15, how many were placed, the control mode of the
     * last and the Bastille shield the counters held after it. Empty for a run with no boss. */
    fprintf(f, ",\n \"boss\": [");
    for (int bit = 0, listed = 0; bit < RUNNER_BOSS_KINDS; ++bit) {
        if (!run.boss_count[bit]) continue;
        fprintf(f, "%s{\"kind\": %d, \"placed\": %d, \"control_mode\": %d, \"shield\": %d}", listed++ ? ", " : "",
                RUNNER_BOSS_KIND_FIRST + bit, run.boss_count[bit], run.boss_control[bit], run.boss_shield[bit]);
    }
    fprintf(f, "],\n \"level\": %d", run.match_level);
    fprintf(f, ",\n \"covers\": ");
    runner_json_string(f, run.scenario->covers);
    fprintf(f, ",\n \"screens\": [");
    for (size_t i = 0; i < script->visited_count; ++i) {
        const MwuiScreen *screen = screen_find(script->visited[i]);
        fprintf(f, "%s{\"owner\": %d, \"name\": ", i ? ", " : "", script->visited[i]);
        runner_json_string(f, screen ? screen->name : "unregistered");
        fputc('}', f);
    }
    fprintf(f, "],\n \"trace\": [");
    for (size_t i = 0; i < script->traced; ++i)
        fprintf(f, "%s[%ld, %d, %d, %d]", i ? ", " : "", script->trace[i].poll, script->trace[i].owner,
                script->trace[i].match, script->trace[i].step);
    fprintf(f, "]}\n");
    if (fclose(f)) atomic_store(&run.status, 1);
}

static RunnerFrameHost frame_host;

/**
 * Binds the frame owner's picture reader.
 * @param host The reader table, copied. nullptr removes it.
 */
void RageRunner_BindFrame(const RunnerFrameHost *host)
{
    frame_host = host ? *host : (RunnerFrameHost){0};
}

/**
 * Reads the presented picture through the bound frame owner.
 * @param width Width of the scaled picture.
 * @param height Height of the scaled picture.
 * @param quiet Nonzero to suppress the log line of a missing picture.
 * @param shown Nonzero for the window's picture.
 * @return The picture (caller frees), or nullptr when none was rendered or no frame owner is bound.
 */
static uint32_t *read_presented(uint32_t width, uint32_t height, int quiet, int shown)
{
    return frame_host.read_presented ? frame_host.read_presented(width, height, quiet, shown) : nullptr;
}

/**
 * Gives the speed of the run.
 * @return The simulation speed multiplier, 1 when no scenario runs.
 */
uint32_t RageRunner_Speed(void)
{
    return run.scenario ? (uint32_t)run.speed : 1u;
}

/**
 * Forces the presentation of a measured run.
 * @param presentation Edited in place when a scenario runs.
 */
void RageRunner_Unlock(RunnerPresentation *presentation)
{
    if (!run.scenario) return;
    presentation->unlock = 1;
    presentation->vsync = 0;
    presentation->cap_max = 1;
}

/** The window opened: the run clock starts. */
void RageRunner_LiveOpen(void)
{
    run.start_ns = SDL_GetTicksNS();
}

/* The picture the window just showed, hashed (FNV-1a over the pixels read at the size of the pixel check), and checked
 * against the one before it when the pause menu is up. */
static void note_presented_picture(int interpolated)
{
    uint32_t *picture = read_presented(PIXEL_W, PIXEL_H, 1, 1);
    if (!picture) return;
    unsigned long long hash = 1469598103934665603ull;
    for (int i = 0; i < PIXEL_W * PIXEL_H; ++i) {
        hash ^= picture[i];
        hash *= 1099511628211ull;
    }
    free(picture);
    const int paused = atomic_load(&run.owner) == RUNNER_OWNER_PAUSE_ROOT;
    const int flicker = runner_frozen_note(&run.frozen, run.game_frames, paused, hash);
    fprintf(run.present_file, "%llu %d %llu %d %016llx%s\n", run.present_count++, interpolated, run.game_frames, paused, hash,
            flicker ? " flicker" : "");
}

void RageRunner_Picture(int interpolated)
{
    if (!run.scenario) return;
    if (run.present_file) note_presented_picture(interpolated);
    const uint64_t now = SDL_GetTicksNS();
    /* The renderer's own diagnostics of the picture, summed over the measured window. The renderer times no GPU
     * pass the runner can read, so the GPU series stays zero. */
    const double cpu_ms = process_cpu_ms(), gpu_ms = run.last_gpu_ms;
    RunnerRenderFrame drawn = {0};
    const int have_render = runner_render_last(&drawn);
    if (atomic_load(&run.measuring) && run.last_picture_ns) {
        if (have_render) runner_render_add(&run.render_totals, &drawn);
        runner_frames_add(&run.frames, now - run.last_picture_ns);
        runner_series_add(&run.cpu_series, cpu_ms - run.last_cpu_ms);
        runner_series_add(&run.gpu_series, gpu_ms - run.last_gpu_ms);
    }
    run.last_picture_ns = now;
    run.last_cpu_ms = cpu_ms;
    run.last_gpu_ms = gpu_ms;
}

/* Before each frame: once the script ended, the report, then the window closes. */
void RageRunner_Interval(void)
{
    if (!run.scenario || !atomic_load(&run.ended) || atomic_exchange(&run.reported, 1)) return;
    write_report();
    SDL_Event quit = {.type = SDL_EVENT_QUIT};
    if (!SDL_PushEvent(&quit)) fprintf(stderr, "runner: cannot queue the quit: %s\n", SDL_GetError());
}

void RageRunner_LiveClose(void)
{
    if (run.scenario && !atomic_load(&run.reported)) {
        /* The game ended before the script did. */
        if (run.script.status == RUNNER_RUNNING) {
            run.script.status = RUNNER_FAILED;
            snprintf(run.script.failure, sizeof run.script.failure, "the game ended at step %zu", run.script.step + 1);
        }
        atomic_store(&run.reported, 1);
        write_report();
    }
}

/* The game's own picture of the frame, hashed (FNV-1a over the pixels read at PIXEL_W x PIXEL_H). */
static void hash_game_picture(void)
{
    uint32_t *picture = read_presented(PIXEL_W, PIXEL_H, 1, 0);
    if (!picture) return;
    unsigned long long hash = 1469598103934665603ull;
    for (int i = 0; i < PIXEL_W * PIXEL_H; ++i) {
        hash ^= picture[i];
        hash *= 1099511628211ull;
    }
    fprintf(run.hash_file, "%llu %016llx\n", run.hash_frames++, hash);
    free(picture);
}

void RageRunner_UnlockCheck(int live)
{
    if (live) __atomic_fetch_add(&run.game_frames, 1ull, __ATOMIC_RELAXED);
    if (live && run.hash_file) hash_game_picture();
}

int RageRunner_Exit(int status)
{
    if (!run.scenario) return status;
    free(run.argv);
    run.argv = NULL;
    return atomic_load(&run.status);
}
