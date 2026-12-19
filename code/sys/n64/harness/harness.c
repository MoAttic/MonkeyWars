/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The scenario harness (harness.h). Three threads meet here, each through its own seam:
 *   the game thread polls the pads (n64c_cont_set_input) and asks for a match (NativeHarness_*, PORT/NATIVE_HARNESS.H);
 *   the window thread presents pictures and runs the frame loop's rig calls (frame_rig.h), which time every picture;
 *   the harness's state crosses between them in atomics, and the report is written on the window thread once the script
 *   ended, after the last picture of the measured window was counted. */
#include "harness.h"
#include "harness_catalog.h"
#include "harness_script.h"
#include "harness_stats.h"
#include "frame_rig.h"
#include "frame.h"
#include "input/n64c_cont.h"
#include "ui/n64c_menu.h"
#include "ui/n64c_screens.h"
#include "os/n64c_host.h"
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
    const HarnessScenario *scenario;
    const char *report_path, *floors_path, *shots_dir;
    int speed;
    /* game thread */
    HarnessScript script;
    int shot_asked; /* the script's shot request was handed to the window thread */
    HarnessPad pads[HARNESS_PADS];
    NativeHarnessMatch seated;
    int seated_known;
    int cheats_matched, cheat_flags, cheats_known;
    /* The stage opponents of kinds 12 to 15 the match placed (NativeHarness_NoteStageOpponent), by kind, and the
     * level the running match plays, so a report names the boss encounter it played. */
    unsigned boss_kinds;
    int boss_control[HARNESS_BOSS_KINDS], boss_shield[HARNESS_BOSS_KINDS], boss_count[HARNESS_BOSS_KINDS];
    int match_was_running, match_level;
    N64cF3dStageStats stage_begin, stage_end;
    int stage_began, stage_ended;
    double cpu_begin, cpu_end; /* process CPU time (ms) at both ends of the measured window */
    /* --harness-pixel-check DIR: compare each picture drawn at alpha 1 with the game's own, keep the first pairs */
    int pixel_on;
    const char *pixel_dir;
    /* --harness-frame-hashes FILE: one line per game frame, the hash of the game's own picture, so two builds of the
     * same scenario can be compared picture for picture. */
    FILE *hash_file;
    unsigned long long hash_frames;
    /* --harness-dump-frame N,DIR: write the game picture of frame N (the number the hash file counts) to DIR as a ppm */
    long long dump_frame;
    const char *dump_dir;
    /* --harness-seal-tile-skip 0|1 and --harness-light-cull 0|1: 0 is unset, 1 is on, 2 is off. Both are on without them. */
    int seal_skip, light_cull, switches_applied;
    int replay_skip; /* --harness-replay-skip 0|1, set the same way: 1 on, 2 off, both on without it */
    char draw_log[1024]; /* --harness-draw-log FILE,SKIP,FRAMES, empty without it */
    int seal_compute;    /* --harness-seal-compute 0|1: 1 on, 2 off, off without it */
    int seal_swap;       /* --harness-seal-swap 0|1: 1 on, 2 off, on without it */
    unsigned long long pixel_compared, pixel_differing, pixel_static;
    int pixel_worst;
    /* --harness-present-hashes FILE: one line per picture the window shows: its number, whether it was interpolated, the
     * game frame it shows, whether the pause menu was up and the hash of its pixels. The pictures of one game frame under
     * the pause are checked against each other (harness_frozen_note) and the report counts the ones that differ. */
    FILE *present_file;
    unsigned long long present_count, game_frames;
    HarnessFrozen frozen;
    atomic_int owner; /* the screen the game showed at the last pad poll */
    /* --harness-present-dump DIR,FROM,TO: the pictures numbered FROM to TO of the present log go to DIR as ppm files */
    char present_dump_dir[900];
    unsigned long long present_dump_from, present_dump_to;
    /* crossing threads */
    atomic_int measuring, ended, reported, status;
    atomic_int shot_wanted; /* the shot number plus 1 while the window thread owes its picture, else 0 */
    /* window thread */
    int shot_pictures; /* presentations since the shot was asked for */
    uint64_t last_picture_ns, start_ns;
    HarnessFrames frames;
    /* The CPU and GPU milliseconds of each picture of the window, from the process CPU time and the sum of the timed
     * passes (CPU wall time of a pass where the GPU timer did not answer) between one picture and the last. */
    HarnessSeries cpu_series, gpu_series;
    double last_cpu_ms, last_gpu_ms;
    char **argv;
} run = {.speed = -1};
static float cpu_series_storage[FRAME_CAPACITY], gpu_series_storage[FRAME_CAPACITY];

static uint32_t frame_storage[FRAME_CAPACITY];
static double process_cpu_ms(void);

/* ---- options */

/* The ids of a layer: default or slice (the default set), permutation (the combination space), or all. A word after it
 * keeps only the ids that hold it, so --harness-list permutation 3p-hopeless picks a piece of the matrix. */
static void print_list(const char *which, const char *filter)
{
    const int all = which && !strcmp(which, "all");
    const int perm = which && !strcmp(which, "permutation");
    for (size_t i = 0; i < harness_scenario_count(); ++i) {
        const HarnessScenario *s = harness_scenario(i);
        const int layer = harness_scenario_layer(s);
        if (!(all || (perm ? layer == HARNESS_LAYER_PERMUTATION : layer == HARNESS_LAYER_SLICE))) continue;
        if (filter && !strstr(s->id, filter)) continue;
        printf("%s\n", s->id);
    }
}

static void print_match(FILE *f, const NativeHarnessMatch *m)
{
    fprintf(f, "{\"start\": \"%s\", \"humans\": %d, \"bots\": %d, \"level\": %d, \"level_name\": ",
            m->start == NATIVE_HARNESS_ATTRACT ? "attract" : "quickplay", m->humans, m->bots, m->level);
    harness_json_string(f, harness_level_name(m->level));
    fprintf(f, ", \"kind\": %d, \"minutes\": %d, \"characters\": [%d, %d, %d, %d]", m->kind, m->minutes,
            m->characters[0], m->characters[1], m->characters[2], m->characters[3]);
    fprintf(f, ", \"viewports\": %d, \"loadouts\": [%d, %d, %d, %d]}", m->viewports, m->loadouts[0], m->loadouts[1],
            m->loadouts[2], m->loadouts[3]);
}

static const char *suite_name(HarnessSuite suite)
{
    return suite == HARNESS_SUITE_DEMO ? "demo" : suite == HARNESS_SUITE_MENU ? "menu" : "gameplay";
}

static void print_catalog(void)
{
    printf("{\n  \"demos\": [\n");
    for (size_t i = 0; i < harness_demo_count(); ++i) {
        const HarnessDemo *d = harness_demo(i);
        printf("    {\"id\": %d, \"slug\": \"%s\", \"bots\": %d, \"level\": %d, \"level_name\": ", d->id, d->slug,
               d->bots, d->level);
        harness_json_string(stdout, harness_level_name(d->level));
        printf(", \"kind\": %d, \"humans\": 0, \"inputs\": \"bot AI\", \"seconds\": %d}%s\n", HARNESS_DEMO_KIND,
               HARNESS_DEMO_SECONDS, i + 1 < harness_demo_count() ? "," : "");
    }
    printf("  ],\n  \"scenarios\": [\n");
    for (size_t i = 0; i < harness_scenario_count(); ++i) {
        const HarnessScenario *s = harness_scenario(i);
        printf("    {\"id\": \"%s\", \"name\": ", s->id);
        harness_json_string(stdout, s->name);
        printf(", \"suite\": \"%s\", \"default\": %s, \"gated\": %s, \"speed\": %d, \"steps\": %zu, \"title\": ",
               suite_name(s->suite), s->priority == 1 ? "true" : "false", s->gated ? "true" : "false", s->speed,
               harness_scenario_steps(s));
        harness_json_string(stdout, s->title);
        printf(", \"covers\": ");
        harness_json_string(stdout, s->covers);
        printf(", \"match\": ");
        print_match(stdout, &s->match);
        printf("}%s\n", i + 1 < harness_scenario_count() ? "," : "");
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
        fprintf(stderr, "harness: cannot write %s\n", path);
        return 1;
    }
    int failed = 0, ran = 0;
    fprintf(out, "{\"scenarios\": [");
    printf("%-26s %-48s %-6s %8s %8s %8s %8s %8s %8s %8s %8s %8s\n", "scenario", "name", "result", "min fps", "max fps",
           "p1", "p5", "median", "mean", "p99 ms", "frames", "rss MiB");
    for (size_t i = 0; i < harness_scenario_count(); ++i) {
        const HarnessScenario *s = harness_scenario(i);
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
    printf("harness: %d scenarios, %d failed\n", ran, failed);
    return ran == 0 || failed != 0;
}

int RageHarness_Boot(int *argc, char ***argv)
{
    const char *scenario = NULL, *steps_text = NULL, *audio_wav = NULL;
    const char *seeds[HARNESS_SEED_KINDS] = {NULL};
    int seeded = 0;
    char **in = *argv;
    int n = *argc;
    for (int i = 1; i < n; ++i) {
        const char *value = i + 1 < n ? in[i + 1] : NULL;
        if (!strcmp(in[i], "--harness-list")) {
            print_list(value, i + 2 < n && strncmp(in[i + 2], "--", 2) ? in[i + 2] : NULL);
            return 0;
        }
        if (!strcmp(in[i], "--harness-catalog")) {
            print_catalog();
            return 0;
        }
        if (!strcmp(in[i], "--harness-summary") && value) return summarize(value);
    }
    /* Copy every argument but the harness's own, then add the run's settings to the run line. */
    char **out = calloc((size_t)n + ARGS_EXTRA, sizeof *out);
    if (!out) return 1;
    int count = 0;
    for (int i = 0; i < n; ++i) {
        const char *value = i + 1 < n ? in[i + 1] : NULL;
        if (!strcmp(in[i], "--harness") && value) scenario = in[++i];
        else if (!strcmp(in[i], "--harness-report") && value) run.report_path = in[++i];
        else if (!strcmp(in[i], "--harness-audio-wav") && value) audio_wav = in[++i];
        else if (!strcmp(in[i], "--harness-pixel-check") && value) run.pixel_dir = in[++i], run.pixel_on = 1;
        else if (!strcmp(in[i], "--harness-seal-tile-skip") && value) run.seal_skip = atoi(in[++i]) ? 1 : 2;
        else if (!strcmp(in[i], "--harness-light-cull") && value) run.light_cull = atoi(in[++i]) ? 1 : 2;
        else if (!strcmp(in[i], "--harness-replay-skip") && value) run.replay_skip = atoi(in[++i]) ? 1 : 2;
        else if (!strcmp(in[i], "--harness-seal-compute") && value) run.seal_compute = atoi(in[++i]) ? 1 : 2;
        else if (!strcmp(in[i], "--harness-seal-swap") && value) run.seal_swap = atoi(in[++i]) ? 1 : 2;
        else if (!strcmp(in[i], "--harness-draw-log") && value) {
            /* FILE,SKIP,FRAMES: one line a draw for FRAMES frames after the first SKIP, to measure overdraw offline */
            snprintf(run.draw_log, sizeof run.draw_log, "%s", in[++i]);
        }
        else if (!strcmp(in[i], "--harness-frame-hashes") && value) {
            run.hash_file = fopen(in[++i], "w");
            if (run.hash_file) setvbuf(run.hash_file, NULL, _IOLBF, 0);
            else fprintf(stderr, "harness: cannot write %s\n", in[i]);
        }
        else if (!strcmp(in[i], "--harness-present-hashes") && value) {
            run.present_file = fopen(in[++i], "w");
            if (run.present_file) setvbuf(run.present_file, NULL, _IOLBF, 0);
            else fprintf(stderr, "harness: cannot write %s\n", in[i]);
        }
        else if (!strcmp(in[i], "--harness-present-dump") && value) {
            /* DIR,FROM,TO, read from the end so a directory may hold a comma */
            char *last = strrchr(in[++i], ',');
            char *first = NULL;
            if (last) {
                *last = 0;
                first = strrchr(in[i], ',');
            }
            if (last && first) {
                run.present_dump_to = strtoull(last + 1, NULL, 10);
                run.present_dump_from = strtoull(first + 1, NULL, 10);
                snprintf(run.present_dump_dir, sizeof run.present_dump_dir, "%.*s", (int)(first - in[i]), in[i]);
            } else {
                fprintf(stderr, "harness: --harness-present-dump wants DIR,FROM,TO\n");
            }
        }
        else if (!strcmp(in[i], "--harness-dump-frame") && value) {
            char *comma = strchr(in[++i], ',');
            run.dump_frame = comma ? atoll(in[i]) : -1;
            run.dump_dir = comma ? comma + 1 : NULL;
        }
        else if (!strcmp(in[i], "--harness-floors") && value) run.floors_path = in[++i];
        else if (!strcmp(in[i], "--harness-speed") && value) run.speed = atoi(in[++i]);
        else if (!strcmp(in[i], "--harness-virtual-clock") && value) n64c_frame_virtual_clock((unsigned)atoi(in[++i]));
        else if (!strcmp(in[i], "--harness-hang") && value) n64c_crash_hang_set((unsigned)strtoul(in[++i], NULL, 10));
        else if (!strcmp(in[i], "--harness-steps") && value) steps_text = in[++i];
        else if (!strcmp(in[i], "--harness-shots") && value) run.shots_dir = in[++i];
        else if (!strcmp(in[i], "--harness-bots") && value) seeds[HARNESS_SEED_BOTS] = in[++i], seeded = 1;
        else if (!strcmp(in[i], "--harness-arena") && value) seeds[HARNESS_SEED_ARENA] = in[++i], seeded = 1;
        else if (!strcmp(in[i], "--harness-characters") && value) seeds[HARNESS_SEED_CHARACTERS] = in[++i], seeded = 1;
        else if (!strcmp(in[i], "--harness-loadouts") && value) seeds[HARNESS_SEED_LOADOUTS] = in[++i], seeded = 1;
        else if (!strcmp(in[i], "--harness-viewports") && value) seeds[HARNESS_SEED_VIEWPORTS] = in[++i], seeded = 1;
        else out[count++] = in[i];
    }
    if (!scenario) {
        free(out);
        return -1;
    }
    run.scenario = harness_scenario_find(scenario);
    if (!run.scenario) {
        fprintf(stderr, "harness: no scenario %s (--harness-list all names them)\n", scenario);
        free(out);
        return 2;
    }
    if (steps_text) {
        /* The scenario's match with steps given as words: an exploration or a script under authoring. */
        static HarnessStep steps[STEPS_MAX];
        static HarnessScenario scripted;
        int bad = 0;
        if (harness_steps_parse(steps_text, steps, STEPS_MAX, &bad) < 0) {
            fprintf(stderr, "harness: --harness-steps word %d is no step\n", bad + 1);
            free(out);
            return 2;
        }
        scripted = *run.scenario;
        scripted.steps = steps;
        scripted.gated = 0;
        run.scenario = &scripted;
    }
    if (audio_wav && !n64c_boot_frame_audio_wav(audio_wav)) {
        /* No device is opened for a capture, so the file holds exactly the mixer's blocks, tick for tick. */
        fprintf(stderr, "harness: --harness-audio-wav needs the native mixer build and a usable path\n");
        free(out);
        return 2;
    }
    if (seeded) {
        /* The scenario's match with the seeds the command line gives: a demo seated as asked, not a floor reference. */
        static HarnessScenario seed_scenario;
        char err[128] = "";
        seed_scenario = *run.scenario;
        seed_scenario.gated = 0;
        for (int kind = 0; kind < HARNESS_SEED_KINDS; ++kind) {
            if (seeds[kind] && !harness_seed_apply(&seed_scenario.match, (HarnessSeedKind)kind, seeds[kind], err, sizeof err)) {
                fprintf(stderr, "harness: %s\n", err);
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
    for (size_t i = 0; i < sizeof settings / sizeof settings[0]; ++i) out[count++] = settings[i];
    out[count] = NULL;
    run.argv = out;
    *argc = count;
    *argv = out;
    harness_frames_init(&run.frames, frame_storage, FRAME_CAPACITY);
    harness_series_init(&run.cpu_series, cpu_series_storage, FRAME_CAPACITY);
    harness_series_init(&run.gpu_series, gpu_series_storage, FRAME_CAPACITY);
    harness_script_begin(&run.script, run.scenario);
    atomic_store(&run.status, 1);
    fprintf(stderr, "harness: scenario %s, %s (%s), speed %d\n", run.scenario->id, run.scenario->name,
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
    if (!SDL_PushEvent(&event)) fprintf(stderr, "harness: cannot queue a console key: %s\n", SDL_GetError());
}
static void push_console_line(const char *line)
{
    push_console_key(SDL_SCANCODE_GRAVE, SDLK_GRAVE);
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.text = line; /* static scenario text: it outlives the queue */
    if (!SDL_PushEvent(&event)) fprintf(stderr, "harness: cannot queue console text: %s\n", SDL_GetError());
    push_console_key(SDL_SCANCODE_RETURN, SDLK_RETURN);
    push_console_key(SDL_SCANCODE_GRAVE, SDLK_GRAVE);
    fprintf(stderr, "harness: console line typed at poll %ld: %s\n", run.script.poll, line);
}

static void pad_input(int port, OSContPad *pad, void *user)
{
    (void)user;
    if (port == 0) {
        HarnessView view = {HARNESS_OWNER_NONE, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0};
        const N64cMenuPresentation shown = n64c_menu_presentation();
        view.owner = shown.owner;
        atomic_store(&run.owner, shown.owner);
        view.match = shown.in_match;
        view.level = shown.in_match ? shown.level : -1;
        view.screen_w = shown.screen_width;
        view.screen_h = shown.screen_height;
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
            fprintf(stderr, "harness: match on level %d %s at poll %ld\n", view.level,
                    harness_level_name(view.level) ? harness_level_name(view.level) : "?", run.script.poll);
        }
        view.boss_kinds = run.boss_kinds;
        if (run.script.status == HARNESS_RUNNING) {
            if (view.screen_w != run.script.last.screen_w || view.screen_h != run.script.last.screen_h)
                fprintf(stderr, "harness: the game's screen is %dx%d at poll %ld, owner %d\n", view.screen_w,
                        view.screen_h, run.script.poll, view.owner);
            harness_script_poll(&run.script, &view, run.pads);
            if (run.script.console_requested) {
                run.script.console_requested = 0;
                if (run.script.console_text) push_console_line(run.script.console_text);
            }
            /* A shot crosses to the window thread, which owns the picture, and the step waits until it is written. A run
             * that keeps no shots (no --harness-shots) passes the step at once. */
            if (run.script.shot_requested) {
                if (!run.shots_dir) {
                    run.script.shot_requested = 0;
                } else if (!run.shot_asked) {
                    atomic_store(&run.shot_wanted, run.script.shot_number + 1);
                    run.shot_asked = 1;
                } else if (!atomic_load(&run.shot_wanted)) {
                    run.shot_asked = 0;
                    run.script.shot_requested = 0;
                }
            }
            if (!run.switches_applied && n64c_frame_f3d()) {
                /* The report's pass times come from GPU stamps, which a played game does not take. */
                n64c_f3d_time_passes(n64c_frame_f3d(), 1);
                if (run.seal_skip) n64c_f3d_seal_tile_skip(n64c_frame_f3d(), run.seal_skip == 1);
                if (run.light_cull) n64c_f3d_light_cull(n64c_frame_f3d(), run.light_cull == 1);
                if (run.replay_skip) n64c_f3d_replay_skip(n64c_frame_f3d(), run.replay_skip == 1);
                if (run.seal_compute) n64c_f3d_seal_compute(n64c_frame_f3d(), run.seal_compute == 1);
                if (run.seal_swap) n64c_f3d_seal_swap(n64c_frame_f3d(), run.seal_swap == 1);
                if (run.draw_log[0]) {
                    char *skip_text = strchr(run.draw_log, ','), *frames_text = NULL;
                    if (skip_text) *skip_text++ = 0;
                    if (skip_text && (frames_text = strchr(skip_text, ','))) *frames_text++ = 0;
                    if (!n64c_f3d_draw_log(run.draw_log, skip_text ? (unsigned)atoi(skip_text) : 0,
                                           frames_text ? (unsigned)atoi(frames_text) : 1))
                        fprintf(stderr, "harness: cannot write the draw log %s\n", run.draw_log);
                    run.draw_log[0] = 0;
                }
                run.switches_applied = 1;
            }
            /* The graphics totals at both ends of the measured window, so the stage report covers only it. */
            if (run.script.measuring && !run.stage_began) {
                n64c_f3d_stage_stats(n64c_frame_f3d(), &run.stage_begin);
                run.cpu_begin = process_cpu_ms();
                run.stage_began = 1;
            }
            if (run.script.status != HARNESS_RUNNING && run.stage_began && !run.stage_ended) {
                n64c_f3d_stage_stats(n64c_frame_f3d(), &run.stage_end);
                run.cpu_end = process_cpu_ms();
                run.stage_ended = 1;
            }
            atomic_store(&run.measuring, run.script.measuring);
            if (run.script.status != HARNESS_RUNNING) atomic_store(&run.ended, 1);
        } else {
            memset(run.pads, 0, sizeof run.pads);
        }
    }
    if (port < 0 || port >= HARNESS_PADS) return;
    pad->button = run.pads[port].buttons;
    pad->stick_x = run.pads[port].x;
    pad->stick_y = run.pads[port].y;
    pad->errno_ = 0;
}

static int pad_present(int port, void *user)
{
    (void)user;
    return port >= 0 && port < HARNESS_PADS;
}

static void attach_pads(void)
{
    if (!run.scenario) return;
    n64c_cont_set_presence(pad_present, NULL);
    n64c_cont_set_input(pad_input, NULL);
}

int NativeHarness_TakeMatch(int owner, NativeHarnessMatch *match)
{
    if (!run.scenario || !run.script.match_requested) return 0;
    /* The idle demo starts from the main menu or Press Any Button; Quickplay is a main menu choice. */
    const int ready = run.scenario->match.start == NATIVE_HARNESS_ATTRACT
                          ? owner == HARNESS_OWNER_MAIN_MENU || owner == HARNESS_OWNER_PRESS_ANY_BUTTON
                          : owner == HARNESS_OWNER_MAIN_MENU;
    if (!ready) return 0;
    run.script.match_requested = 0;
    *match = run.scenario->match;
    return 1;
}

int NativeHarness_TakeCheats(void)
{
    if (!run.scenario || !run.script.cheats_requested) return 0;
    run.script.cheats_requested = 0;
    return 1;
}

int NativeHarness_TakeRoundEnd(int kind)
{
    if (!run.scenario || run.script.round_end_requested != kind) return 0;
    run.script.round_end_requested = NATIVE_HARNESS_END_NONE;
    fprintf(stderr, "harness: round end taken (%s) at poll %ld\n", kind == NATIVE_HARNESS_END_WIN ? "win" : "time up",
            run.script.poll);
    return 1;
}

void NativeHarness_NoteMatch(const NativeHarnessMatch *seated)
{
    run.seated = *seated;
    run.seated_known = 1;
    fprintf(stderr, "harness: match seated: %d humans, %d bots, level %d %s, characters %d %d %d %d, %d viewports, loadouts %d %d %d %d\n",
            seated->humans, seated->bots, seated->level,
            harness_level_name(seated->level) ? harness_level_name(seated->level) : "?", seated->characters[0],
            seated->characters[1], seated->characters[2], seated->characters[3], seated->viewports, seated->loadouts[0],
            seated->loadouts[1], seated->loadouts[2], seated->loadouts[3]);
}

/* A pinned seat's weapon, logged when the one it has selected changes. */
void NativeHarness_NoteWeapon(int seat, int pinned, int selected, const char *name)
{
    static int last[8] = {-2, -2, -2, -2, -2, -2, -2, -2};
    if (seat < 0 || seat >= 8 || last[seat] == selected) return;
    last[seat] = selected;
    fprintf(stderr, "harness: seat %d pinned to weapon %d (%.24s), has %d selected\n", seat, pinned, name ? name : "?",
            selected);
}

void NativeHarness_NoteStageOpponent(int kind, int control_mode, int shield)
{
    if (!run.scenario) return;
    const int bit = kind - HARNESS_BOSS_KIND_FIRST;
    fprintf(stderr, "harness: stage opponent kind %d, control mode %d, bastille shield %d at poll %ld\n", kind,
            control_mode, shield, run.script.poll);
    if (bit < 0 || bit >= HARNESS_BOSS_KINDS) return;
    run.boss_kinds |= 1u << bit;
    run.boss_control[bit] = control_mode;
    run.boss_shield[bit] = shield;
    ++run.boss_count[bit];
}

void NativeHarness_NoteCheats(int matched, int flags)
{
    run.cheats_matched = matched;
    run.cheat_flags = flags;
    run.cheats_known = 1;
    fprintf(stderr, "harness: %d of 12 cheat codes matched, cheat word 0x%08x\n", matched, (unsigned)flags);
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
    const HarnessScript *script = &run.script;
    HarnessStats stats;
    (void)harness_stats_compute(&run.frames, &stats);
    int passed = script->status == HARNESS_PASSED;
    char why[512];
    snprintf(why, sizeof why, "%s", script->failure);
    if (passed && run.scenario->gated && stats.frames == 0) {
        passed = 0;
        snprintf(why, sizeof why, "no frame was measured");
    }
    HarnessFloor floors[FLOORS_MAX];
    int floor_count = 0;
    const HarnessFloor *floor = NULL;
    if (run.floors_path) {
        char *text = read_text(run.floors_path);
        int bad = 0;
        floor_count = text ? harness_floors_parse(text, floors, FLOORS_MAX, &bad) : -1;
        free(text);
        if (floor_count < 0) {
            passed = 0;
            snprintf(why, sizeof why, "floor policy %s unreadable (line %d)", run.floors_path, bad);
            floor_count = 0;
        }
        floor = harness_floor_find(floors, floor_count, run.scenario->id);
        if (passed && run.scenario->gated && floor && !harness_floor_met(floor, &stats)) {
            passed = 0;
            snprintf(why, sizeof why, "FPS under the floor: min %.1f (floor %.1f), p1 %.1f (floor %.1f)", stats.min_fps,
                     floor->min_fps, stats.p1_fps, floor->p1_fps);
        }
    }
    atomic_store(&run.status, passed ? 0 : 1);
    const double wall = (double)(SDL_GetTicksNS() - run.start_ns) / 1e9;
    const long rss = peak_rss_kib();
    fprintf(stderr,
            "harness: %s %s in %.1f s, %ld polls: %zu frames, min %.1f max %.1f p1 %.1f p5 %.1f median %.1f mean %.1f "
            "FPS, p99 %.2f ms, peak RSS %.1f MiB%s%s\n",
            run.scenario->id, passed ? "passed" : "FAILED", wall, script->poll, stats.frames, stats.min_fps,
            stats.max_fps, stats.p1_fps, stats.p5_fps, stats.median_fps, stats.mean_fps, stats.p99_ms, rss / 1024.0,
            passed ? "" : ": ", passed ? "" : why);
    if (!run.report_path) return;
    FILE *f = fopen(run.report_path, "w");
    if (!f) {
        fprintf(stderr, "harness: cannot write %s\n", run.report_path);
        atomic_store(&run.status, 1);
        return;
    }
    fprintf(f, "{\"scenario\": \"%s\", \"name\": ", run.scenario->id);
    harness_json_string(f, run.scenario->name);
    fputs(", \"title\": ", f);
    harness_json_string(f, run.scenario->title);
    fprintf(f, ", \"suite\": \"%s\", \"status\": \"%s\", \"failure\": ", suite_name(run.scenario->suite),
            passed ? "passed" : "failed");
    harness_json_string(f, passed ? "" : why);
    fprintf(f, ",\n \"speed\": %d, \"unlock\": 1, \"cap\": \"max\", \"vsync\": 0, \"wall_seconds\": %.2f, \"polls\": %ld, "
               "\"peak_rss_kib\": %ld, \"dropped_frames\": %llu,\n \"fps\": ",
            run.speed, wall, script->poll, rss, (unsigned long long)run.frames.dropped);
    harness_json_stats(f, &stats);
    fputs(",\n \"frame_ms\": {\"cpu\": ", f);
    harness_json_series(f, &run.cpu_series);
    fputs(", \"gpu\": ", f);
    harness_json_series(f, &run.gpu_series);
    fputc('}', f);
    unsigned long long gbi_tasks = 0, gbi_commands = 0;
    n64c_boot_frame_gbi(&gbi_tasks, &gbi_commands);
    const unsigned long long gbi_generated = n64c_boot_frame_gbi_generated();
    fprintf(f,
            ",\n \"gbi\": {\"tasks\": %llu, \"commands\": %llu, \"commands_per_task\": %.1f, \"generated\": %llu, "
            "\"run_per_task\": %.1f}",
            gbi_tasks, gbi_commands, gbi_tasks ? (double)gbi_commands / (double)gbi_tasks : 0.0, gbi_generated,
            gbi_tasks ? (double)(gbi_commands + gbi_generated) / (double)gbi_tasks : 0.0);
    unsigned long long gbi_ops[256];
    n64c_boot_frame_gbi_ops(gbi_ops);
    fprintf(f, ",\n \"gbi_ops\": {");
    for (int op = 0, first = 1; op < 256; ++op) {
        if (!gbi_ops[op])
            continue;
        fprintf(f, "%s\"0x%02x\": %llu", first ? "" : ", ", op, gbi_ops[op]);
        first = 0;
    }
    fprintf(f, "}");
    unsigned long long tex_switch[8];
    n64c_boot_frame_texture_switches(tex_switch);
    fprintf(f, ",\n \"texture_switches\": {\"switches\": %llu, \"same_content\": %llu, \"revisits\": %llu, "
               "\"names_per_task_sum\": %llu, \"cover_tasks\": %llu, \"draws_before_cover\": %llu, "
               "\"rocks_held_back\": %llu, \"rocks_played_again\": %llu}",
            tex_switch[0], tex_switch[1], tex_switch[2], tex_switch[3], tex_switch[4], tex_switch[5], tex_switch[6],
            tex_switch[7]);
    unsigned long long gbi_ns[512], gbi_calls[512], gbi_flushes[512], gbi_flush_tris[512];
    n64c_boot_frame_gbi_times(gbi_ns, gbi_calls, gbi_flushes, gbi_flush_tris);
    /* Per slot: [nanoseconds, commands, draws submitted, their triangles]. A slot is an opcode, or 256 plus the kind of
     * a host marker, which all share opcode 0xFD. */
    fprintf(f, ",\n \"gbi_ns\": {");
    for (int slot = 0, first = 1; slot < 512; ++slot) {
        if (!gbi_calls[slot])
            continue;
        fprintf(f, "%s\"%s0x%02x\": [%llu, %llu, %llu, %llu]", first ? "" : ", ", slot >= 256 ? "marker" : "",
                slot & 0xff, gbi_ns[slot], gbi_calls[slot], gbi_flushes[slot], gbi_flush_tris[slot]);
        first = 0;
    }
    fprintf(f, "}");
    unsigned long long flush_causes[17], all_causes[17];
    n64c_boot_frame_flush_causes(flush_causes, all_causes);
    /* Index order is f3d_widescreen.h FlushCause. */
    static const char *const cause_names[17] = {
        "other", "texture_import", "sampler", "shader", "blend", "depth", "decal", "viewport", "scissor",
        "dynamic_light", "draw_2d_state", "marker", "framebuffer_texture", "fill", "buffer_full", "combiner",
        "frame_end"};
    fprintf(f, ",\n \"texrect_draw_causes\": {");
    for (int c = 0; c < 17; ++c)
        fprintf(f, "%s\"%s\": %llu", c ? ", " : "", cause_names[c], flush_causes[c]);
    fprintf(f, "},\n \"draw_causes\": {");
    for (int c = 0; c < 17; ++c)
        fprintf(f, "%s\"%s\": %llu", c ? ", " : "", cause_names[c], all_causes[c]);
    fprintf(f, "}");
    /* Where the graphics time went over the measured window, beside the picture times above: one object every
     * environment writes the same way. Times are totals in ms, the per picture figures divide by the pictures measured. */
    N64cF3dStageStats stage = {0};
    if (run.stage_began) {
        if (!run.stage_ended) {
            n64c_f3d_stage_stats(n64c_frame_f3d(), &run.stage_end);
            run.cpu_end = process_cpu_ms();
        }
        stage.translate_ms = run.stage_end.translate_ms - run.stage_begin.translate_ms;
        stage.run_ms = run.stage_end.run_ms - run.stage_begin.run_ms;
        stage.present_ms = run.stage_end.present_ms - run.stage_begin.present_ms;
        stage.gl_draw_ms = run.stage_end.gl_draw_ms - run.stage_begin.gl_draw_ms;
        stage.present_copy_ms = run.stage_end.present_copy_ms - run.stage_begin.present_copy_ms;
        stage.present_swap_ms = run.stage_end.present_swap_ms - run.stage_begin.present_swap_ms;
        stage.runs = run.stage_end.runs - run.stage_begin.runs;
        stage.presents = run.stage_end.presents - run.stage_begin.presents;
        stage.draws = run.stage_end.draws - run.stage_begin.draws;
        stage.target_binds = run.stage_end.target_binds - run.stage_begin.target_binds;
        stage.world_seals = run.stage_end.world_seals - run.stage_begin.world_seals;
        stage.groups = run.stage_end.groups - run.stage_begin.groups;
        stage.usable_groups = run.stage_end.usable_groups - run.stage_begin.usable_groups;
        for (int kind = 0; kind < N64C_F3D_PASS_KINDS; ++kind) {
            stage.pass_count[kind] = run.stage_end.pass_count[kind] - run.stage_begin.pass_count[kind];
            stage.pass_gpu_ms[kind] = run.stage_end.pass_gpu_ms[kind] - run.stage_begin.pass_gpu_ms[kind];
            stage.pass_wall_ms[kind] = run.stage_end.pass_wall_ms[kind] - run.stage_begin.pass_wall_ms[kind];
        }
        stage.pass_gpu_timer = run.stage_end.pass_gpu_timer;
    }
    const double pictures = stats.frames ? (double)stats.frames : 1.0;
    fprintf(f, ",\n \"stages\": {\"translate_ms\": %.1f, \"run_ms\": %.1f, \"present_ms\": %.1f, \"runs\": %llu, "
               "\"presents\": %llu, \"draws\": %llu, \"target_binds\": %llu, \"world_seals\": %llu, "
               "\"groups\": %llu, \"interpolable_groups\": %llu, \"run_ms_per_picture\": %.2f, "
               "\"present_ms_per_picture\": %.2f, \"draws_per_picture\": %.1f, \"present_copy_ms_per_picture\": %.2f, "
               "\"present_swap_ms_per_picture\": %.2f, \"gl_draw_ms\": %.1f, \"gl_draw_ms_per_run\": %.2f}",
            stage.translate_ms, stage.run_ms, stage.present_ms, (unsigned long long)stage.runs,
            (unsigned long long)stage.presents, (unsigned long long)stage.draws,
            (unsigned long long)stage.target_binds, (unsigned long long)stage.world_seals,
            (unsigned long long)stage.groups, (unsigned long long)stage.usable_groups, stage.run_ms / pictures,
            stage.present_ms / pictures, (double)stage.draws / pictures, stage.present_copy_ms / pictures,
            stage.present_swap_ms / pictures, stage.gl_draw_ms, stage.runs ? stage.gl_draw_ms / (double)stage.runs : 0.0);
    /* The passes the renderer timed over the same window: how many ran, their GPU time when the context has timer
     * queries (timer "gpu", else "wall" and gpu_ms is zero) and the time their calls took to issue, in total and by
     * picture. Present is the picture composed into the window before the buffer swap, whose time is in the stages. */
    {
        static const char *const pass_names[N64C_F3D_PASS_KINDS] = {"task", "seal", "depth_clear", "area", "present",
                                                                "menu_cover", "replay"};
        fprintf(f, ",\n \"passes\": {\"timer\": \"%s\"", stage.pass_gpu_timer ? "gpu" : "wall");
        for (int kind = 0; kind < N64C_F3D_PASS_KINDS; ++kind)
            fprintf(f, ", \"%s\": {\"n\": %llu, \"gpu_ms\": %.2f, \"wall_ms\": %.2f, \"gpu_ms_per_picture\": %.3f, "
                       "\"wall_ms_per_picture\": %.3f}",
                    pass_names[kind], (unsigned long long)stage.pass_count[kind], stage.pass_gpu_ms[kind],
                    stage.pass_wall_ms[kind], stage.pass_gpu_ms[kind] / pictures, stage.pass_wall_ms[kind] / pictures);
        fprintf(f, "}");
    }
    /* The CPU the process spent over the same window, by picture and by game frame: the cost of one picture that
     * does not move with the load on the host. */
    const double cpu_ms = run.stage_began ? run.cpu_end - run.cpu_begin : 0.0;
    fprintf(f, ",\n \"cpu\": {\"ms\": %.1f, \"ms_per_picture\": %.2f, \"ms_per_game_frame\": %.2f, "
               "\"game_frames\": %llu}",
            cpu_ms, cpu_ms / pictures, stage.groups ? cpu_ms / (double)stage.groups : 0.0,
            (unsigned long long)stage.groups);
    /* The interpolated pictures not drawn because they repeated the last one: the replay skip's hits over the window. */
    fprintf(f, ",\n \"replay_skip\": {\"skipped\": %llu, \"pictures\": %llu}",
            (unsigned long long)(run.stage_end.replay_skips - run.stage_begin.replay_skips), (unsigned long long)stats.frames);
    if (run.pixel_on)
        fprintf(f, ",\n \"pixel_check\": {\"compared\": %llu, \"differing\": %llu, \"worst_pixels\": %d, "
                   "\"skipped_static\": %llu, \"width\": %d, \"height\": %d}",
                run.pixel_compared, run.pixel_differing, run.pixel_worst, run.pixel_static, PIXEL_W, PIXEL_H);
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
    for (int bit = 0, listed = 0; bit < HARNESS_BOSS_KINDS; ++bit) {
        if (!run.boss_count[bit]) continue;
        fprintf(f, "%s{\"kind\": %d, \"placed\": %d, \"control_mode\": %d, \"shield\": %d}", listed++ ? ", " : "",
                HARNESS_BOSS_KIND_FIRST + bit, run.boss_count[bit], run.boss_control[bit], run.boss_shield[bit]);
    }
    fprintf(f, "],\n \"level\": %d", run.match_level);
    fprintf(f, ",\n \"covers\": ");
    harness_json_string(f, run.scenario->covers);
    fprintf(f, ",\n \"screens\": [");
    for (size_t i = 0; i < script->visited_count; ++i) {
        const N64cScreen *screen = n64c_screen_find(script->visited[i]);
        fprintf(f, "%s{\"owner\": %d, \"name\": ", i ? ", " : "", script->visited[i]);
        harness_json_string(f, screen ? screen->name : "unregistered");
        fputc('}', f);
    }
    fprintf(f, "],\n \"trace\": [");
    for (size_t i = 0; i < script->traced; ++i)
        fprintf(f, "%s[%ld, %d, %d, %d]", i ? ", " : "", script->trace[i].poll, script->trace[i].owner,
                script->trace[i].match, script->trace[i].step);
    fprintf(f, "]}\n");
    if (fclose(f)) atomic_store(&run.status, 1);
}

int n64c_frame_rig_speed(u32 *speed)
{
    *speed = run.scenario ? (u32)run.speed : 1u;
    return 1;
}

void n64c_frame_rig_unlock(N64cPresentationSettings *presentation)
{
    if (!run.scenario) return;
    presentation->unlock = 1;
    presentation->vsync = 0;
    presentation->cap_policy = N64C_CAP_MAX;
    presentation->cap_hz = 0;
    attach_pads();
}

void n64c_frame_rig_live_open(void)
{
    run.start_ns = SDL_GetTicksNS();
    attach_pads();
}

static void write_ppm(const char *path, const uint32_t *pixels, int width, int height);

/* The picture the window just showed, hashed (FNV-1a over the pixels read at the size of the pixel check), and checked
 * against the one before it when the pause menu is up. */
static void note_presented_picture(int interpolated)
{
    uint32_t *picture = n64c_frame_read_presented(PIXEL_W, PIXEL_H, 1, 1);
    if (!picture) return;
    unsigned long long hash = 1469598103934665603ull;
    for (int i = 0; i < PIXEL_W * PIXEL_H; ++i) {
        hash ^= picture[i];
        hash *= 1099511628211ull;
    }
    if (run.present_dump_dir[0] && run.present_count >= run.present_dump_from && run.present_count <= run.present_dump_to) {
        char path[1000];
        snprintf(path, sizeof path, "%s/present-%05llu.ppm", run.present_dump_dir, run.present_count);
        write_ppm(path, picture, PIXEL_W, PIXEL_H);
    }
    free(picture);
    const int paused = atomic_load(&run.owner) == HARNESS_OWNER_PAUSE_ROOT;
    const int flicker = harness_frozen_note(&run.frozen, run.game_frames, paused, hash);
    fprintf(run.present_file, "%llu %d %llu %d %016llx%s\n", run.present_count++, interpolated, run.game_frames, paused, hash,
            flicker ? " flicker" : "");
}

void n64c_frame_rig_picture(int interpolated)
{
    if (!run.scenario) return;
    if (run.present_file) note_presented_picture(interpolated);
    const uint64_t now = SDL_GetTicksNS();
    const N64cF3d *f3d = n64c_frame_f3d();
    double cpu_ms = process_cpu_ms(), gpu_ms = run.last_gpu_ms;
    if (f3d) {
        N64cF3dStageStats passes;
        n64c_f3d_stage_stats(f3d, &passes);
        gpu_ms = 0.0;
        for (int kind = 0; kind < N64C_F3D_PASS_KINDS; ++kind)
            gpu_ms += passes.pass_gpu_timer ? passes.pass_gpu_ms[kind] : passes.pass_wall_ms[kind];
    }
    if (atomic_load(&run.measuring) && run.last_picture_ns) {
        harness_frames_add(&run.frames, now - run.last_picture_ns);
        harness_series_add(&run.cpu_series, cpu_ms - run.last_cpu_ms);
        harness_series_add(&run.gpu_series, gpu_ms - run.last_gpu_ms);
    }
    run.last_picture_ns = now;
    run.last_cpu_ms = cpu_ms;
    run.last_gpu_ms = gpu_ms;
}

/* Before each frame: once the script ended, the report, then the window closes. */
void n64c_frame_rig_interval(void)
{
    if (!run.scenario || !atomic_load(&run.ended) || atomic_exchange(&run.reported, 1)) return;
    write_report();
    SDL_Event quit = {.type = SDL_EVENT_QUIT};
    if (!SDL_PushEvent(&quit)) fprintf(stderr, "harness: cannot queue the quit: %s\n", SDL_GetError());
}

void n64c_frame_rig_live_close(void)
{
    if (run.scenario && !atomic_load(&run.reported)) {
        /* The game ended before the script did. */
        if (run.script.status == HARNESS_RUNNING) {
            run.script.status = HARNESS_FAILED;
            snprintf(run.script.failure, sizeof run.script.failure, "the game ended at step %zu", run.script.step + 1);
        }
        atomic_store(&run.reported, 1);
        write_report();
    }
}

void n64c_frame_rig_first_gfx(void *data_ptr, u32 data_size)
{
    (void)data_ptr;
    (void)data_size;
}
/* At each presentation: the shot a step asked for, once the pictures drawn before the request have left the window. */
void n64c_frame_rig_shot(void)
{
    enum { SHOT_SETTLE_PICTURES = 3 };
    const int wanted = atomic_load(&run.shot_wanted);
    if (!wanted) {
        run.shot_pictures = 0;
        return;
    }
    if (++run.shot_pictures < SHOT_SETTLE_PICTURES) return;
    uint32_t width = 0, height = 0, render_w = 0, render_h = 0;
    n64c_f3d_sizes(n64c_frame_f3d(), &width, &height, &render_w, &render_h);
    char path[1024];
    snprintf(path, sizeof path, "%s/shot-%03d.ppm", run.shots_dir, wanted - 1);
    uint32_t *pixels = width && height ? n64c_frame_read_presented(width, height, 0, 1) : NULL;
    FILE *out = pixels ? fopen(path, "wb") : NULL;
    int ok = out && fprintf(out, "P6\n%u %u\n255\n", (unsigned)width, (unsigned)height) > 0;
    for (size_t i = 0; ok && i < (size_t)width * height; ++i) {
        const unsigned char rgb[3] = {(unsigned char)pixels[i], (unsigned char)(pixels[i] >> 8),
                                      (unsigned char)(pixels[i] >> 16)};
        ok = fwrite(rgb, 1, 3, out) == 3;
    }
    if (out && fclose(out)) ok = 0;
    free(pixels);
    fprintf(stderr, "harness: shot %d %s %s (%ux%u)\n", wanted - 1, ok ? "written to" : "NOT written to", path,
            (unsigned)width, (unsigned)height);
    atomic_store(&run.shot_wanted, 0);
}
void n64c_frame_rig_view(int force) { (void)force; }
int n64c_frame_rig_traces_cursor(void) { return 0; }
/* The alpha 1 check, as the frame rig does it for a debug run: with --harness-pixel-check, each picture the unlock
 * machinery draws at alpha 1 is compared with the game's own, and the first differing pairs go to the directory. */
static void write_ppm(const char *path, const uint32_t *pixels, int width, int height)
{
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", width, height);
    for (int i = 0; i < width * height; ++i) {
        const unsigned char rgb[3] = {(unsigned char)(pixels[i] & 255u), (unsigned char)(pixels[i] >> 8 & 255u),
                                      (unsigned char)(pixels[i] >> 16 & 255u)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

/* The game's own picture of the frame, hashed (FNV-1a over the pixels read at the size of the pixel check). */
static void hash_game_picture(N64cF3d *f3d)
{
    static uint32_t picture[PIXEL_W * PIXEL_H];
    if (!n64c_f3d_read(f3d, n64c_f3d_surface(f3d), picture, PIXEL_W, PIXEL_H, 0)) return;
    unsigned long long hash = 1469598103934665603ull;
    for (int i = 0; i < PIXEL_W * PIXEL_H; ++i) {
        hash ^= picture[i];
        hash *= 1099511628211ull;
    }
    if (run.dump_dir && (long long)run.hash_frames == run.dump_frame) {
        char path[1024];
        snprintf(path, sizeof path, "%s/frame-%lld.ppm", run.dump_dir, run.dump_frame);
        write_ppm(path, picture, PIXEL_W, PIXEL_H);
    }
    fprintf(run.hash_file, "%llu %016llx\n", run.hash_frames++, hash);
}

void n64c_frame_rig_unlock_check(int live)
{
    if (live) ++run.game_frames;
    N64cF3d *f3d = (run.pixel_on || run.hash_file) && live ? n64c_frame_f3d() : NULL;
    if (!f3d || !n64c_f3d_interp_draw(f3d, 1.0f)) return; /* at alpha 1 the game's picture is drawn, deferred or not */
    if (run.hash_file) hash_game_picture(f3d);
    if (!run.pixel_on) return;
    static uint32_t drawn[PIXEL_W * PIXEL_H], game[PIXEL_W * PIXEL_H];
    const int bad = n64c_f3d_interp_check(f3d, PIXEL_W, PIXEL_H, drawn, game);
    if (bad == -2) ++run.pixel_static; /* shown from the game's own picture, nothing replayed */
    if (bad < 0) return;
    ++run.pixel_compared;
    if (!bad) return;
    ++run.pixel_differing;
    if (bad > run.pixel_worst) run.pixel_worst = bad;
    if (run.pixel_dir && run.pixel_differing <= 12) {
        char path[1100];
        snprintf(path, sizeof path, "%s/drawn-%03llu.ppm", run.pixel_dir, run.pixel_differing);
        write_ppm(path, drawn, PIXEL_W, PIXEL_H);
        snprintf(path, sizeof path, "%s/game-%03llu.ppm", run.pixel_dir, run.pixel_differing);
        write_ppm(path, game, PIXEL_W, PIXEL_H);
    }
}
void n64c_frame_rig_report(void) {}
void n64c_frame_rig_flush(void) {}

int RageHarness_Exit(int status)
{
    if (!run.scenario) return status;
    free(run.argv);
    run.argv = NULL;
    return atomic_load(&run.status);
}
