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
#include "input/in_runner.h"
#include "input/in_script.h"
#include "qcommon/com_format.h"
#include "qcommon/com_opaque.h"
#include "qcommon/com_rng.h"
#include "motech/status.h"
#include "ui/screens.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"
#include <SDL3/SDL.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdarg.h>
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

enum { FRAME_CAPACITY = 262144, FLOORS_MAX = 64, ARGS_EXTRA = 30, STEPS_MAX = 256 };
enum { WINDOWS_MAX = 8, PREVIEWS_MAX = 1024 };
enum { CONSOLE_QUEUE = 16, SPEED_MAX = 1000, TEXT_CHUNK = 4096, TEXT_MAX = 64 * 1024 * 1024 };

/* One measure step: its pictures among all of the run, and what was made while it ran. */
typedef struct {
    size_t first, count;
    RunnerRenderWork begin, end;
    double rss_mib;          /* at its last picture */
    double shown_max_ms;     /* the longest wait from the cursor on a preview to its picture */
    int shown_worst;         /* and that preview */
    uint32_t worst_us[PREVIEWS_MAX]; /* the longest picture while the cursor was on each preview */
    int previews;
    RunnerStats stats;
} RunnerWindow;

static struct {
    const RunnerScenario *scenario;
    const char *report_path, *floors_path;
    int speed;
    /* game thread */
    RunnerScript script;
    RunnerPad pads[RUNNER_PADS];
    const char *console_queue[CONSOLE_QUEUE];
    unsigned console_head, console_tail;
    int console_open;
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
    atomic_ullong game_frames; /* the frames that ran the simulation */
    /* crossing threads */
    atomic_int measuring, ended, reported, status; /* measuring holds the number of the window, 0 for none */
    atomic_int preview; /* the preview the cursor is on */
    atomic_int previews;
    /* game thread: the wait for the picture of the preview taken last */
    int preview_shown, preview_waits;
    uint64_t preview_taken_ns;
    RunnerWindow windows[WINDOWS_MAX];
    /* window thread */
    int window;
    unsigned long long pictures_drawn; /* when the last picture counted */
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

/* ---- output: a line that cannot be written has nowhere else to go, and a file's errors stay on its stream */

#if defined(__MINGW32__)
#define PRINTF_LIKE [[gnu::format(gnu_printf, 2, 3)]]
#else
#define PRINTF_LIKE [[gnu::format(printf, 2, 3)]]
#endif

PRINTF_LIKE static void put(FILE *f, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    (void)vfprintf(f, format, args);
    va_end(args);
}

#define say(...) put(stderr, __VA_ARGS__)

/* ---- the renderer's diagnostics (cl_runner_render.h) */

static RunnerRenderHooks render_hooks;

void runner_render_install(const RunnerRenderHooks *hooks)
{
    render_hooks = hooks ? *hooks : (RunnerRenderHooks){0};
}

static RunnerRenderWork runner_render_work(void)
{
    RunnerRenderWork work = {0};
    if (!render_hooks.work || !render_hooks.work(&work)) return (RunnerRenderWork){0};
    return work;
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
        put(stdout, "%s\n", s->id);
    }
}

static void print_match(FILE *f, const RunnerMatch *m)
{
    put(f, "{\"start\": \"%s\", \"humans\": %d, \"bots\": %d, ", m->start == RUNNER_ATTRACT ? "attract" : "quickmatch",
        m->humans, m->bots);
    /* A pack arena is named, never numbered. */
    if (m->level < RUNNER_LEVELS) put(f, "\"level\": %d, ", m->level);
    put(f, "\"level_name\": ");
    runner_json_string(f, runner_level_name(m->level));
    put(f, ", \"kind\": %d, \"minutes\": %d, \"characters\": [", m->kind, m->minutes);
    for (int seat = 0; seat < RUNNER_SEATS; ++seat) put(f, "%s%d", seat ? ", " : "", m->characters[seat]);
    put(f, "], \"viewports\": %d, \"loadouts\": [", m->viewports);
    for (int seat = 0; seat < RUNNER_SEATS; ++seat) put(f, "%s%d", seat ? ", " : "", m->loadouts[seat]);
    put(f, "]}");
}

static const char *suite_name(RunnerSuite suite)
{
    if (suite == RUNNER_SUITE_DEMO)
        return "demo";
    return suite == RUNNER_SUITE_MENU ? "menu" : "gameplay";
}

static void print_catalog(void)
{
    put(stdout, "{\n  \"demos\": [\n");
    for (size_t i = 0; i < runner_demo_count(); ++i) {
        const RunnerDemo *d = runner_demo(i);
        put(stdout, "    {\"id\": %d, \"slug\": \"%s\", \"bots\": %d, \"level\": %d, \"level_name\": ", d->id, d->slug,
            d->bots, d->level);
        runner_json_string(stdout, runner_level_name(d->level));
        put(stdout, ", \"kind\": %d, \"humans\": 0, \"inputs\": \"bot AI\", \"seconds\": %d}%s\n", RUNNER_DEMO_KIND,
            RUNNER_DEMO_SECONDS, i + 1 < runner_demo_count() ? "," : "");
    }
    put(stdout, "  ],\n  \"scenarios\": [\n");
    for (size_t i = 0; i < runner_scenario_count(); ++i) {
        const RunnerScenario *s = runner_scenario(i);
        put(stdout, "    {\"id\": \"%s\", \"name\": ", s->id);
        runner_json_string(stdout, s->name);
        const char *is_default = s->priority == 1 ? "true" : "false";
        put(stdout, ", \"suite\": \"%s\", \"default\": %s, \"gated\": %s, \"speed\": %d, \"steps\": %zu, \"title\": ",
            suite_name(s->suite), is_default, s->gated ? "true" : "false", s->speed,
            runner_scenario_steps(s));
        runner_json_string(stdout, s->title);
        put(stdout, ", \"covers\": ");
        runner_json_string(stdout, s->covers);
        put(stdout, ", \"match\": ");
        print_match(stdout, &s->match);
        put(stdout, "}%s\n", i + 1 < runner_scenario_count() ? "," : "");
    }
    put(stdout, "  ]\n}\n");
}

/* The text of a file, or NULL. missing is set when there is no such file, which is not the case of a file that cannot be
 * read whole, is larger than TEXT_MAX or holds a zero byte. */
static char *read_text(const char *path, int *missing)
{
    errno = 0;
    FILE *f = fopen(path, "rb");
    if (missing) *missing = !f && errno == ENOENT;
    if (!f) return NULL;
    char *text = NULL;
    size_t length = 0;
    int whole = 0;
    while (length < TEXT_MAX) {
        char *grown = (char *)realloc(text, length + TEXT_CHUNK + 1);
        if (!grown) break;
        text = grown;
        const size_t got = fread(text + length, 1, TEXT_CHUNK, f);
        length += got;
        if (got < TEXT_CHUNK) {
            whole = !ferror(f);
            break;
        }
    }
    if (fclose(f) != 0) whole = 0;
    if (!whole || !text || memchr(text, 0, length)) {
        free(text);
        return NULL;
    }
    text[length] = 0;
    return text;
}

/* Whether text is one object whose braces and brackets close at its end, which a report cut short is not. */
static int whole_object(const char *text)
{
    while (isspace((unsigned char)*text)) ++text;
    if (*text != '{') return 0;
    long depth = 0;
    int quoted = 0;
    for (; *text; ++text) {
        if (quoted) {
            if (*text == '\\' && text[1]) ++text;
            else if (*text == '"') quoted = 0;
        } else if (*text == '"') {
            quoted = 1;
        } else if (*text == '{' || *text == '[') {
            ++depth;
        } else if (*text == '}' || *text == ']') {
            if (!--depth) {
                ++text;
                while (isspace((unsigned char)*text)) ++text;
                return !*text;
            }
        }
    }
    return 0;
}

/* A number after "key": in our own report text. */
static int report_number(const char *text, const char *key, double *value)
{
    char pattern[64];
    if (!Com_Format(pattern, sizeof pattern, "\"%s\": ", key)) return 0;
    const char *at = strstr(text, pattern);
    if (!at) return 0;
    at += strlen(pattern);
    char *end = NULL;
    const double number = strtod(at, &end);
    if (end == at || !isfinite(number)) return 0;
    *value = number;
    return 1;
}

static int summarize(const char *dir)
{
    char path[1024];
    /* Room for the longest name under the folder, a scenario id of the permutation set. */
    if (strlen(dir) >= sizeof path - 160) {
        say("runner: the report folder name is too long\n");
        return 1;
    }
    Com_Text(path, sizeof path, "%s/summary.json", dir);
    FILE *out = fopen(path, "w");
    if (!out) {
        say("runner: cannot write %s\n", path);
        return 1;
    }
    int failed = 0, ran = 0;
    put(out, "{\"scenarios\": [");
    put(stdout, "%-26s %-48s %-6s %8s %8s %8s %8s %8s %8s %8s %8s %8s\n", "scenario", "name", "result", "min fps",
        "max fps", "p1", "p5", "median", "mean", "p99 ms", "frames", "rss MiB");
    for (size_t i = 0; i < runner_scenario_count(); ++i) {
        const RunnerScenario *s = runner_scenario(i);
        Com_Text(path, sizeof path, "%s/%s.json", dir, s->id);
        int missing = 0;
        char *text = read_text(path, &missing);
        if (!text && missing) continue;
        double min = 0, max = 0, p1 = 0, p5 = 0, median = 0, mean = 0, p99 = 0, frames = 0, rss = 0;
        const int whole = text && whole_object(text);
        const int passed = whole && strstr(text, "\"status\": \"passed\"") != NULL;
        if (whole) {
            (void)report_number(text, "min_fps", &min);
            (void)report_number(text, "max_fps", &max);
            (void)report_number(text, "p1_fps", &p1);
            (void)report_number(text, "p5_fps", &p5);
            (void)report_number(text, "median_fps", &median);
            (void)report_number(text, "mean_fps", &mean);
            (void)report_number(text, "p99_ms", &p99);
            (void)report_number(text, "frames", &frames);
            (void)report_number(text, "peak_rss_kib", &rss);
        } else {
            say("runner: %s is no whole report\n", path);
        }
        put(stdout, "%-26s %-48s %-6s %8.1f %8.1f %8.1f %8.1f %8.1f %8.1f %8.2f %8.0f %8.1f\n", s->id, s->name,
            passed ? "pass" : "FAIL", min, max, p1, p5, median, mean, p99, frames, rss / 1024.0);
        put(out, "%s", ran ? ",\n" : "\n");
        if (whole) put(out, "%s", text);
        else put(out, "{\"scenario\": \"%s\", \"status\": \"failed\", \"failure\": \"malformed report\"}", s->id);
        free(text);
        ++ran;
        failed += !passed;
    }
    put(out, "\n], \"ran\": %d, \"failed\": %d}\n", ran, failed);
    const int broken = ferror(out);
    if (fclose(out) || broken) {
        say("runner: cannot write %s/summary.json\n", dir);
        return 1;
    }
    put(stdout, "runner: %d scenarios, %d failed\n", ran, failed);
    return ran == 0 || failed != 0;
}

/* The --runner options of one command line. */
typedef struct {
    const char *scenario, *report, *floors, *speed, *steps, *vibration_pad;
    const char *seeds[RUNNER_SEED_KINDS];
} RunnerOptions;

/* The run's own copy of its scenario, with the match that the command line describes. */
static RunnerScenario seeded;
/* The lists of the command line that name an entry of a pack, "<pack>:<id>". The first tick reads them, since no pack is mounted
 * when the command line is. */
static const char *pack_seeds[RUNNER_SEED_KINDS];

/* The option arg names when it takes a value, or NULL. */
static const char **option_slot(RunnerOptions *options, const char *arg)
{
    static const char *const seed_names[RUNNER_SEED_KINDS] = {
        [RUNNER_SEED_BOTS] = "--runner-bots",
        [RUNNER_SEED_ARENA] = "--runner-arena",
        [RUNNER_SEED_CHARACTERS] = "--runner-characters",
        [RUNNER_SEED_LOADOUTS] = "--runner-loadouts",
        [RUNNER_SEED_VIEWPORTS] = "--runner-viewports",
        [RUNNER_SEED_MODE] = "--runner-mode",
    };
    if (!strcmp(arg, "--runner")) return &options->scenario;
    if (!strcmp(arg, "--runner-report")) return &options->report;
    if (!strcmp(arg, "--runner-floors")) return &options->floors;
    if (!strcmp(arg, "--runner-speed")) return &options->speed;
    if (!strcmp(arg, "--runner-steps")) return &options->steps;
    if (!strcmp(arg, "--runner-vibration-pad")) return &options->vibration_pad;
    for (int kind = 0; kind < RUNNER_SEED_KINDS; ++kind)
        if (!strcmp(arg, seed_names[kind])) return &options->seeds[kind];
    return NULL;
}

/* The scenario the options ask for, with their steps and seeds in place of its own, or NULL after saying why not. */
static const RunnerScenario *chosen_scenario(const RunnerOptions *options)
{
    const RunnerScenario *scenario = runner_scenario_find(options->scenario);
    if (!scenario) {
        say("runner: no scenario %s (--runner-list all names them)\n", options->scenario);
        return NULL;
    }
    if (options->steps) {
        /* The scenario's match with steps given as words: an exploration or a script under authoring. */
        static RunnerStep steps[STEPS_MAX];
        static RunnerScenario scripted;
        int bad = 0;
        if (runner_steps_parse(options->steps, steps, STEPS_MAX, &bad) < 0) {
            say("runner: --runner-steps word %d is no step\n", bad + 1);
            return NULL;
        }
        scripted = *scenario;
        scripted.steps = steps;
        scripted.gated = 0;
        scenario = &scripted;
    }
    for (int kind = 0; kind < RUNNER_SEED_KINDS; ++kind) {
        pack_seeds[kind] = NULL;
        if (!options->seeds[kind]) continue;
        /* The scenario's match with the seeds the command line gives: a demo seated as asked, not a floor reference. */
        char err[128] = "";
        if (scenario != &seeded) seeded = *scenario;
        seeded.gated = 0;
        scenario = &seeded;
        if (strchr(options->seeds[kind], ':')) {
            pack_seeds[kind] = options->seeds[kind];
            continue;
        }
        if (!runner_seed_apply(&seeded.match, (RunnerSeedKind)kind, options->seeds[kind], err, sizeof err)) {
            say("runner: %s\n", err);
            return NULL;
        }
    }
    return scenario;
}

/* Answers the options that only print and end the program. -1 when there is none. */
static int boot_query(int n, char **in)
{
    for (int i = 1; i < n; ++i) {
        const char *value = i + 1 < n ? in[i + 1] : NULL;
        if (!strcmp(in[i], "--runner-list")) {
            const char *word = i + 2 < n ? in[i + 2] : NULL;
            print_list(value, word && strncmp(word, "--", 2) != 0 ? word : NULL);
            return 0;
        }
        if (!strcmp(in[i], "--runner-catalog")) {
            print_catalog();
            return 0;
        }
        if (!strcmp(in[i], "--runner-summary")) {
            if (value) return summarize(value);
            say("runner: --runner-summary needs a folder\n");
            return 2;
        }
    }
    return -1;
}

/* Takes the runner's own options and copies every other argument to out. Answers how many, 0 after saying which option has no
 * value. */
static size_t boot_options(int n, char **in, char **out, RunnerOptions *options)
{
    size_t count = 0;
    for (int i = 0; i < n; ++i) {
        const char **slot = option_slot(options, in[i]);
        if (!slot) {
            out[count++] = in[i];
        } else if (i + 1 < n) {
            *slot = in[++i];
        } else {
            say("runner: %s needs a value\n", in[i]);
            return 0;
        }
    }
    return count;
}

/* The scenario and the speed of the run, or NULL after saying what was refused. */
static const RunnerScenario *boot_scenario(const RunnerOptions *options, int *speed)
{
    const RunnerScenario *scenario = chosen_scenario(options);
    if (!scenario) return NULL;
    *speed = scenario->speed;
    if (options->speed && !Com_MatchParseInt(options->speed, 0, SPEED_MAX, speed)) {
        say("runner: --runner-speed takes 0 to %d, not %s\n", SPEED_MAX, options->speed);
        return NULL;
    }
    /* Last, so a refused command line starts no rule: from here no real controller opens and only a named virtual pad
     * vibrates, whatever the saved config says. */
    if (IN_RunnerBegin(options->vibration_pad) != MOTECH_OK) {
        say("runner: --runner-vibration-pad takes a virtual pad, seat 1 to " COM_SEAT_LOCAL_MAX_TEXT " or xbox, ps5 or switch, not %s\n",
            options->vibration_pad);
        return NULL;
    }
    return scenario;
}

/* Puts the settings of a run behind the program's name. Answers the new count. */
static size_t boot_settings(char **out, size_t count)
{
    static const char *const settings[] = {
        "+set", "g_skipIntro", "1", "+set", "g_enableAllCheats", "1", "+set", "g_unlockAllCharacters", "1",
        "+set", "g_unlockAllWeapons", "1", "+set", "g_unlockAllTrials", "1",
        "+set", "r_fpsUnlock", "1", "+set", "r_fpsCap", "max", "+set", "r_vsync", "0",
        "+set", "com_updateCheck", "0", "+set", "r_msaa", "0",
    };
    _Static_assert(sizeof settings / sizeof settings[0] <= ARGS_EXTRA, "the run line holds the runner's settings");
    /* Place runner defaults ahead of caller +set flags so a caller can override e.g. +set g_unlockAllCharacters 0. */
    const size_t n_settings = sizeof settings / sizeof settings[0];
    if (count > 1)
        memmove((void *)(out + 1 + n_settings), (const void *)(out + 1), (count - 1) * sizeof out[0]);
    for (size_t i = 0; i < n_settings; ++i) out[1 + i] = Com_Opaque(settings[i]);
    count += n_settings;
    out[count] = NULL;
    return count;
}

int RageRunner_Boot(int *argc, char ***argv)
{
    RunnerOptions options = {0};
    char **in = *argv;
    const int n = *argc;
    const int answered = boot_query(n, in);
    if (answered >= 0) return answered;
    /* Copy every argument but the runner's own, then add the run's settings to the run line. */
    char **out = (char **)calloc((size_t)(n > 0 ? n : 0) + ARGS_EXTRA + 1, sizeof *out);
    if (!out) return 1;
    size_t count = boot_options(n, in, out, &options);
    if (n > 0 && count == 0) {
        free((void *)out);
        return 2;
    }
    if (!options.scenario) {
        free((void *)out);
        if (!options.vibration_pad) return -1;
        say("runner: --runner-vibration-pad needs --runner <scenario>\n");
        return 2;
    }
    int speed = 0;
    const RunnerScenario *scenario = boot_scenario(&options, &speed);
    if (!scenario) {
        free((void *)out);
        return 2;
    }
    count = boot_settings(out, count);
    run.scenario = scenario;
    run.speed = speed;
    run.report_path = options.report;
    run.floors_path = options.floors;
    run.argv = out;
    *argc = (int)count;
    *argv = out;
    runner_frames_init(&run.frames, frame_storage, FRAME_CAPACITY);
    runner_series_init(&run.cpu_series, cpu_series_storage, FRAME_CAPACITY);
    runner_series_init(&run.gpu_series, gpu_series_storage, FRAME_CAPACITY);
    runner_script_begin(&run.script, run.scenario);
    atomic_store(&run.status, 1);
    say("runner: scenario %s, %s (%s), speed %d\n", run.scenario->id, run.scenario->name, run.scenario->title,
        run.speed);
    return -1;
}

/* ---- the game thread: pads and match requests */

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

/* A console line typed as a player types it: the key that opens the console, the line as typed text, Enter, and the key that
 * closes it. They are window events, so the key path of the Input plugin (in_sdl.c) hands them to the MoTech console, and the
 * script only goes on playing. SDL_PushEvent is safe from any thread. */
static void push_console_key(SDL_Scancode scancode, SDL_Keycode key)
{
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.scancode = scancode;
    event.key.key = key;
    event.key.down = true;
    if (!SDL_PushEvent(&event)) say("runner: cannot queue a console key: %s\n", SDL_GetError());
    event.type = SDL_EVENT_KEY_UP;
    event.key.down = false;
    if (!SDL_PushEvent(&event)) say("runner: cannot queue a console key release: %s\n", SDL_GetError());
}
static void enqueue_console_line(const char *line)
{
    const unsigned next = (run.console_tail + 1U) % CONSOLE_QUEUE;
    if (next == run.console_head) {
        say("runner: console line queue full, dropping %s\n", line);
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
    run.console_head = (run.console_head + 1U) % CONSOLE_QUEUE;
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_EVENT_TEXT_INPUT;
    event.text.text = line; /* static scenario text: it outlives the queue */
    if (!SDL_PushEvent(&event)) say("runner: cannot queue console text: %s\n", SDL_GetError());
    push_console_key(SDL_SCANCODE_RETURN, SDLK_RETURN);
    if (run.console_head == run.console_tail) {
        push_console_key(SDL_SCANCODE_GRAVE, SDLK_GRAVE);
        run.console_open = 0;
    }
    say("runner: console line typed at poll %ld: %s\n", run.script.poll, line);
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
        say("runner: the Shared random record was not written at step %d\n", RNG_REPORT_STEP);
        abort();
    }
    char hex[2 * COM_RNG_SNAPSHOT_BYTES + 1];
    for (size_t i = 0; i < COM_RNG_SNAPSHOT_BYTES; ++i)
        Com_Text(hex + 2 * i, 3, "%02x", bytes[i]);
    say("rng: step %d %s\n", RNG_REPORT_STEP, hex);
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
        say("runner: a player was shot down, again: %s\n", script->scenario->steps[script->step].note);
    for (; left < end; ++left) {
        const RunnerStep *step = &script->scenario->steps[left];
        if (step->kind != RUNNER_STEP_ARMS_PRIMARY && step->kind != RUNNER_STEP_ARMS_ALTERNATE) continue;
        for (int seat = 0; seat < RUNNER_ARMS_SEATS; ++seat) {
            const RunnerArms *a = &run.arms[seat];
            const char *name = runner_weapon_name(script->scenario->match.loadouts[seat]);
            say("runner: %s: seat %d %s held %d, primary %d, alternate %d, spent %d\n", step->note, seat,
                name ? name : "?", a->held, a->primary, a->alternate, a->spent);
        }
    }
}

/* A cartridge level reads as its number and name, a pack arena as its name alone. */
static const char *level_label(int level)
{
    static char label[192];
    const char *name = runner_level_name(level);
    if (level >= 0 && level < RUNNER_LEVELS)
        Com_Text(label, sizeof label, "%d %s", level, name ? name : "?");
    else
        Com_Text(label, sizeof label, "%s", name ? name : "?");
    return label;
}

/* The seats of a match as the log writes them, one number each. */
static const char *seat_list(const int seats[RUNNER_SEATS], char *out, size_t size)
{
    size_t used = 0;
    out[0] = 0;
    for (int seat = 0; seat < RUNNER_SEATS && used < size; ++seat) {
        const int n = snprintf(out + used, size - used, "%s%d", seat ? " " : "", seats[seat]);
        used += n > 0 ? (size_t)n : 0;
    }
    return out;
}

/* What the game shows on this tick. */
static RunnerView view_now(void)
{
    RunnerView view = {.owner = RUNNER_OWNER_NONE, .level = -1};
    /* The highest open notice or menu screen is the owner. The game says whether a match is in play and on which
     * level. The HUD layer holds the title backdrop between matches, so it cannot say. */
    const int notice = UI_ScreenTop(UI_LAYER_NOTICE);
    view.owner = notice >= 0 ? notice : UI_ScreenTop(UI_LAYER_MENU);
    view.match = Runner_MatchInPlay() != 0;
    if (view.match) print_match_rng();
    view.level = Runner_LevelInPlay();
    view.bots = Runner_BotsSeated();
    view.chickens = Chickens_Alive();
    view.chickens_apart = Chickens_Apart();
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
        say("runner: match on level %s at poll %ld\n", level_label(view.level), run.script.poll);
    }
    view.boss_kinds = run.boss_kinds;
    view.previews = atomic_load(&run.previews);
    view.preview_shown = run.preview_shown;
    return view;
}

/* Notes the game frames and the process CPU time at both ends of the measured window. */
static void mark_window(void)
{
    if (run.script.measuring && !run.window_began) {
        run.frames_begin = atomic_load_explicit(&run.game_frames, memory_order_relaxed);
        run.cpu_begin = process_cpu_ms();
        run.window_began = 1;
    }
    if (run.script.status != RUNNER_RUNNING && run.window_began && !run.window_ended) {
        run.frames_end = atomic_load_explicit(&run.game_frames, memory_order_relaxed);
        run.cpu_end = process_cpu_ms();
        run.window_ended = 1;
    }
    atomic_store(&run.measuring, run.script.measuring ? run.script.window : 0);
}

/* Runs the script for this tick. */
static void run_script(RunnerView *view)
{
    if (view->screen_w != run.script.last.screen_w || view->screen_h != run.script.last.screen_h)
        say("runner: the game's screen is %dx%d at poll %ld, owner %d\n", view->screen_w, view->screen_h,
            run.script.poll, view->owner);
    view->arms = run.arms;
    const size_t step = run.script.step;
    runner_script_poll(&run.script, view, run.pads);
    print_arms(&run.script, step);
    check_arms(&run.script, view->match);
    if (run.script.console_requested) {
        run.script.console_requested = 0;
        if (run.script.console_text) enqueue_console_line(run.script.console_text);
    }
    step_console_queue();
    mark_window();
    if (run.script.status != RUNNER_RUNNING) atomic_store(&run.ended, 1);
}

/* Reads the lists that name an entry of a pack, once the packs are mounted. A name that no pack has fails the run. */
static void seat_pack_entries(void)
{
    for (int kind = 0; kind < RUNNER_SEED_KINDS; ++kind) {
        char err[128] = "";
        const char *value = pack_seeds[kind];
        pack_seeds[kind] = NULL;
        if (!value || runner_seed_apply(&seeded.match, (RunnerSeedKind)kind, value, err, sizeof err)) continue;
        say("runner: %s\n", err);
        run.script.status = RUNNER_FAILED;
        Com_Text(run.script.failure, sizeof run.script.failure, "%s", err);
        atomic_store(&run.ended, 1);
    }
}

/**
 * Once per simulation tick: runs the script against what the game shows and presses the scripted pads through the map.
 */
void RageRunner_Poll(void)
{
    if (!run.scenario) return;
    seat_pack_entries();
    RunnerView view = view_now();
    if (run.script.status == RUNNER_RUNNING)
        run_script(&view);
    else
        memset(run.pads, 0, sizeof run.pads);
    for (int port = 0; port < RUNNER_PADS; ++port) {
        const int status = IN_ScriptPad(port, run.pads[port].buttons, run.pads[port].x, run.pads[port].y);
        if (status != 0) say("runner: the scripted pad of port %d was refused, status %d\n", port, status);
    }
}

int Runner_TakeMatch(int owner, RunnerMatch *match)
{
    if (!match) return 0;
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

int Runner_TakePreview(int owner, int count, int shown, int *place)
{
    (void)owner;
    if (!run.scenario) return 0;
    atomic_store(&run.previews, count);
    run.preview_shown = shown;
    const int window = run.script.window;
    const int in_window = window > 0 && window <= WINDOWS_MAX;
    if (shown && run.preview_waits && in_window) {
        RunnerWindow *w = &run.windows[window - 1];
        const double waited = (double)(SDL_GetTicksNS() - run.preview_taken_ns) / 1e6;
        if (waited > w->shown_max_ms) {
            w->shown_max_ms = waited;
            w->shown_worst = atomic_load(&run.preview);
        }
        run.preview_waits = 0;
    }
    if (!run.script.preview_requested) return 0;
    run.script.preview_requested = 0;
    *place = run.script.preview_place;
    atomic_store(&run.preview, *place);
    run.preview_shown = 0;
    run.preview_waits = 1;
    run.preview_taken_ns = SDL_GetTicksNS();
    return 1;
}

int Runner_BotPilot(void)
{
    return run.scenario && runner_match_bot_pilot(&run.scenario->match);
}

int RageRunner_TakeShot(uint32_t *number)
{
    if (!run.scenario || run.script.shot_requested == 0) return 0;
    *number = (uint32_t)run.script.shot_requested - 1u;
    run.script.shot_requested = 0;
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
        say("runner: round end taken (endmatch)\n");
        return 1;
    }
    if (!run.scenario || run.script.round_end_requested != kind) return 0;
    run.script.round_end_requested = RUNNER_END_NONE;
    say("runner: round end taken (%s) at poll %ld\n", kind == RUNNER_END_WIN ? "win" : "time up", run.script.poll);
    return 1;
}

void Runner_NoteMatch(const RunnerMatch *seated)
{
    if (!run.scenario || !seated) return;
    run.seated = *seated;
    run.seated_known = 1;
    char characters[RUNNER_SEATS * 12], loadouts[RUNNER_SEATS * 12];
    say("runner: match seated: %d humans, %d bots, level %s, characters %s, %d viewports, loadouts %s\n",
        seated->humans, seated->bots, level_label(seated->level),
        seat_list(seated->characters, characters, sizeof characters), seated->viewports,
        seat_list(seated->loadouts, loadouts, sizeof loadouts));
}

/* A pinned seat's weapon, logged when the one it has selected changes. */
void Runner_NoteWeapon(int seat, int pinned, int selected, const char *name)
{
    static struct {
        bool noted;
        int selected;
    } last[RUNNER_SLOTS];
    if (!run.scenario || seat < 0 || seat >= RUNNER_SLOTS) return;
    if (last[seat].noted && last[seat].selected == selected) return;
    last[seat].noted = true;
    last[seat].selected = selected;
    say("runner: seat %d pinned to weapon %d (%.24s), has %d selected\n", seat, pinned, name ? name : "?", selected);
}

void Runner_NoteStageOpponent(int kind, int control_mode, int shield)
{
    if (!run.scenario) return;
    say("runner: stage opponent kind %d, control mode %d, bastille shield %d at poll %ld\n", kind, control_mode, shield,
        run.script.poll);
    if (kind < RUNNER_BOSS_KIND_FIRST || kind >= RUNNER_BOSS_KIND_FIRST + RUNNER_BOSS_KINDS) return;
    const int bit = kind - RUNNER_BOSS_KIND_FIRST;
    run.boss_kinds |= 1U << (unsigned)bit;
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
    say("runner: %d of 12 cheat codes matched, cheat word 0x%08x\n", matched, (unsigned)flags);
}

/* ---- the window thread: the frame loop's rig */

/* The memory the process holds now, in MiB, 0 where the system does not say it in /proc. */
static double rss_mib(void)
{
    FILE *f = fopen("/proc/self/status", "r");
    char line[256];
    long kib = 0;
    while (f && !kib && fgets(line, sizeof line, f))
        if (!strncmp(line, "VmRSS:", 6)) kib = strtol(line + 6, NULL, 10);
    if (f && fclose(f) != 0) return 0.0;
    return (double)kib / 1024.0;
}

/* Ends the window that is open: the memory is read once, after its last picture. */
static void close_window(void)
{
    if (run.window > 0 && run.window <= WINDOWS_MAX) run.windows[run.window - 1].rss_mib = rss_mib();
    run.window = 0;
}

/* Works out the frame times of each measure step. Sorts those of a step in place. */
static void compute_windows(void)
{
    for (int i = 0; i < WINDOWS_MAX; ++i) {
        RunnerWindow *w = &run.windows[i];
        RunnerFrames frames = {.us = run.frames.us + w->first, .count = w->count, .capacity = w->count};
        (void)runner_stats_compute(&frames, &w->stats);
    }
}

/* What each measure step saw and made. */
static void write_windows(FILE *f)
{
    put(f, ",\n \"windows\": [");
    for (int i = 0; i < WINDOWS_MAX && run.windows[i].count; ++i) {
        const RunnerWindow *w = &run.windows[i];
        const RunnerStep *step = run.scenario->steps;
        for (int measures = 0; step->kind != RUNNER_STEP_END; ++step)
            if (step->kind == RUNNER_STEP_MEASURE && measures++ == i) break;
        put(f, "%s\n  {\"step\": ", i ? "," : "");
        runner_json_string(f, step->note);
        put(f, ", \"fps\": ");
        runner_json_stats(f, &w->stats);
        put(f,
            ", \"before\": {\"textures\": %llu, \"pipelines\": %llu, \"models\": %llu}, \"textures_made\": %llu, \"pipelines_made\": %llu, \"models_made\": %llu, \"texture_bytes_held\": %llu, "
            "\"rss_mib\": %.1f, \"previews\": %d, \"shown_max_ms\": %.1f, \"shown_worst\": %d, \"worst_ms\": [",
            w->begin.textures, w->begin.pipelines, w->begin.models, w->end.textures - w->begin.textures,
            w->end.pipelines - w->begin.pipelines, w->end.models - w->begin.models, w->end.texture_bytes, w->rss_mib, w->previews, w->shown_max_ms, w->shown_worst);
        for (int k = 0; k < w->previews; ++k) put(f, "%s%.2f", k ? ", " : "", (double)w->worst_us[k] / 1000.0);
        put(f, "]}");
        say("runner: window %d, %s: %zu pictures, p95 %.2f p99 %.2f max %.2f ms, %llu textures, %llu pipelines and %llu models "
            "made, %.1f MiB of textures held, RSS %.1f MiB, longest wait for a picture %.0f ms (preview %d)\n",
            i + 1, step->note, w->stats.frames, w->stats.p95_ms, w->stats.p99_ms, w->stats.max_ms, w->end.textures - w->begin.textures,
            w->end.pipelines - w->begin.pipelines, w->end.models - w->begin.models,
            (double)w->end.texture_bytes / 1048576.0, w->rss_mib, w->shown_max_ms, w->shown_worst);
    }
    put(f, "]");
}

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

/* The floor of the running scenario from the policy file, or NULL. A policy that cannot be read or parsed fails the
 * run with the reason in why. */
static const RunnerFloor *scenario_floor(int *passed, char *why, size_t why_size)
{
    static RunnerFloor floors[FLOORS_MAX];
    if (!run.floors_path) return NULL;
    char *text = read_text(run.floors_path, NULL);
    int bad = 0;
    const int count = text ? runner_floors_parse(text, floors, FLOORS_MAX, &bad) : -1;
    free(text);
    if (count < 0) {
        *passed = 0;
        Com_Text(why, why_size, "floor policy %s unreadable (line %d)", run.floors_path, bad);
        return NULL;
    }
    return runner_floor_find(floors, count, run.scenario->id);
}

/* The end of a run: whether it passed, why not, and the floor it was held to, or NULL. */
typedef struct {
    int passed;
    char why[512];
    const RunnerFloor *floor;
    double wall; /* seconds */
    long rss;    /* KiB */
} Verdict;

static Verdict judge_run(const RunnerStats *stats)
{
    Verdict verdict = {.passed = run.script.status == RUNNER_PASSED};
    Com_Text(verdict.why, sizeof verdict.why, "%s", run.script.failure);
    if (verdict.passed && run.scenario->gated && stats->frames == 0) {
        verdict.passed = 0;
        Com_Text(verdict.why, sizeof verdict.why, "no frame was measured");
    }
    const RunnerFloor *floor = scenario_floor(&verdict.passed, verdict.why, sizeof verdict.why);
    const bool judged = verdict.passed && run.scenario->gated;
    if (judged && floor && !runner_floor_met(floor, stats)) {
        verdict.passed = 0;
        Com_Text(verdict.why, sizeof verdict.why, "FPS under the floor: min %.1f (floor %.1f), p1 %.1f (floor %.1f)",
                       stats->min_fps, floor->min_fps, stats->p1_fps, floor->p1_fps);
    }
    verdict.floor = floor;
    return verdict;
}

static void say_verdict(const Verdict *verdict, const RunnerStats *stats)
{
    const char *result = verdict->passed ? "passed" : "FAILED";
    const char *separator = verdict->passed ? "" : ": ";
    say("runner: %s %s in %.1f s, %ld polls: %zu frames, min %.1f max %.1f p1 %.1f p5 %.1f median %.1f mean %.1f "
        "FPS, p99 %.2f ms, peak RSS %.1f MiB%s%s\n",
        run.scenario->id, result, verdict->wall, run.script.poll, stats->frames, stats->min_fps, stats->max_fps,
        stats->p1_fps, stats->p5_fps, stats->median_fps, stats->mean_fps, stats->p99_ms, (double)verdict->rss / 1024.0,
        separator, verdict->passed ? "" : verdict->why);
}

static void write_head(FILE *f, const Verdict *verdict, const RunnerStats *stats)
{
    put(f, "{\"scenario\": \"%s\", \"name\": ", run.scenario->id);
    runner_json_string(f, run.scenario->name);
    put(f, ", \"title\": ");
    runner_json_string(f, run.scenario->title);
    put(f, ", \"suite\": \"%s\", \"status\": \"%s\", \"failure\": ", suite_name(run.scenario->suite),
        verdict->passed ? "passed" : "failed");
    runner_json_string(f, verdict->passed ? "" : verdict->why);
    put(f,
        ",\n \"speed\": %d, \"unlock\": 1, \"cap\": \"max\", \"vsync\": 0, \"wall_seconds\": %.2f, \"polls\": %ld, "
        "\"peak_rss_kib\": %ld, \"dropped_frames\": %llu,\n \"fps\": ",
        run.speed, verdict->wall, run.script.poll, verdict->rss, (unsigned long long)run.frames.dropped);
    runner_json_stats(f, stats);
    put(f, ",\n \"frame_ms\": {\"cpu\": ");
    runner_json_series(f, &run.cpu_series);
    put(f, ", \"gpu\": ");
    runner_json_series(f, &run.gpu_series);
    put(f, "}");
}

/* What the renderer drew over the measured window (cl_runner_render.h), summed over the pictures shown. All zero,
 * with available 0, in a run that has no renderer installed. */
static void write_render(FILE *f)
{
    put(f,
        ",\n \"render\": {\"available\": %d, \"pictures\": %llu, \"items\": %llu, \"fills\": %llu, "
        "\"texrects\": %llu, \"draws\": %llu, \"passes\": %llu, "
        "\"skipped_unsupported\": %llu, \"skipped_missing\": %llu}",
        run.render_totals.pictures ? 1 : 0, run.render_totals.pictures, run.render_totals.frame.items,
        run.render_totals.frame.fills, run.render_totals.frame.texrects, run.render_totals.frame.draws,
        run.render_totals.frame.passes, run.render_totals.frame.skipped_unsupported,
        run.render_totals.frame.skipped_missing);
}

/* The CPU the process spent over the same window, by picture and by game frame: the cost of one picture that
 * does not move with the load on the host. */
static void write_cpu(FILE *f, const RunnerStats *stats)
{
    const double pictures = stats->frames ? (double)stats->frames : 1.0;
    double cpu_ms = 0.0;
    if (run.window_began) {
        const double cpu_end = run.window_ended ? run.cpu_end : process_cpu_ms();
        cpu_ms = cpu_end - run.cpu_begin;
    }
    const unsigned long long frames_now =
        run.window_ended ? run.frames_end : atomic_load_explicit(&run.game_frames, memory_order_relaxed);
    const unsigned long long game_frames = run.window_began ? frames_now - run.frames_begin : 0;
    put(f,
        ",\n \"cpu\": {\"ms\": %.1f, \"ms_per_picture\": %.2f, \"ms_per_game_frame\": %.2f, "
        "\"game_frames\": %llu}",
        cpu_ms, cpu_ms / pictures, game_frames ? cpu_ms / (double)game_frames : 0.0, game_frames);
}

/* The boss encounter the run placed: for each opponent kind 12 to 15, how many were placed, the control mode of the
 * last and the Bastille shield the counters held after it. Empty for a run with no boss. */
static void write_boss(FILE *f)
{
    put(f, ",\n \"boss\": [");
    for (int bit = 0, listed = 0; bit < RUNNER_BOSS_KINDS; ++bit) {
        if (!run.boss_count[bit]) continue;
        put(f, "%s{\"kind\": %d, \"placed\": %d, \"control_mode\": %d, \"shield\": %d}", listed++ ? ", " : "",
            RUNNER_BOSS_KIND_FIRST + bit, run.boss_count[bit], run.boss_control[bit], run.boss_shield[bit]);
    }
    put(f, "],\n \"level\": ");
}

/* The screens the script saw and the owners it passed through. */
static void write_trace(FILE *f, const RunnerScript *script)
{
    put(f, ",\n \"screens\": [");
    for (size_t i = 0; i < script->visited_count; ++i) {
        const MwuiScreen *screen = screen_find(script->visited[i]);
        put(f, "%s{\"owner\": %d, \"name\": ", i ? ", " : "", script->visited[i]);
        runner_json_string(f, screen ? screen->name : "unregistered");
        put(f, "}");
    }
    put(f, "],\n \"trace\": [");
    for (size_t i = 0; i < script->traced; ++i)
        put(f, "%s[%ld, %d, %d, %d]", i ? ", " : "", script->trace[i].poll, script->trace[i].owner,
            script->trace[i].match, script->trace[i].step);
    put(f, "]}\n");
}

static void write_report(void)
{
    RunnerStats stats;
    close_window();
    compute_windows(); /* first: a step finds its frame times by place, and the statistics of the run sort them all */
    (void)runner_stats_compute(&run.frames, &stats);
    Verdict verdict = judge_run(&stats);
    atomic_store(&run.status, verdict.passed ? 0 : 1);
    verdict.wall = (double)(SDL_GetTicksNS() - run.start_ns) / 1e9;
    verdict.rss = peak_rss_kib();
    say_verdict(&verdict, &stats);
    if (!run.report_path) return;
    FILE *f = fopen(run.report_path, "w");
    if (!f) {
        say("runner: cannot write %s\n", run.report_path);
        atomic_store(&run.status, 1);
        return;
    }
    write_head(f, &verdict, &stats);
    write_render(f);
    write_windows(f);
    write_cpu(f, &stats);
    if (verdict.floor)
        put(f, ",\n \"floor\": {\"min_fps\": %.2f, \"p1_fps\": %.2f}", verdict.floor->min_fps, verdict.floor->p1_fps);
    put(f, ",\n \"requested\": ");
    print_match(f, &run.scenario->match);
    if (run.seated_known) {
        put(f, ",\n \"seated\": ");
        print_match(f, &run.seated);
    }
    if (run.cheats_known)
        put(f, ",\n \"cheats\": {\"matched\": %d, \"flags\": %d}", run.cheats_matched, run.cheat_flags);
    write_boss(f);
    if (run.match_level < RUNNER_LEVELS)
        put(f, "%d", run.match_level);
    else
        runner_json_string(f, runner_level_name(run.match_level));
    put(f, ",\n \"covers\": ");
    runner_json_string(f, run.scenario->covers);
    write_trace(f, &run.script);
    const int broken = ferror(f);
    if (fclose(f) || broken) {
        say("runner: cannot write %s\n", run.report_path);
        atomic_store(&run.status, 1);
    }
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
    if (!run.scenario || !presentation) return;
    presentation->unlock = 1;
    presentation->vsync = 0;
    presentation->cap_max = 1;
}

/** The window opened: the run clock starts. */
void RageRunner_LiveOpen(void)
{
    run.start_ns = SDL_GetTicksNS();
}

/* Counts a picture into its window before the frame times take it. */
static void window_picture(RunnerWindow *w, uint64_t took_ns)
{
    const int preview = atomic_load(&run.preview), previews = atomic_load(&run.previews);
    const uint64_t us = took_ns / 1000u;
    if (run.frames.count < run.frames.capacity) ++w->count;
    w->previews = previews < PREVIEWS_MAX ? previews : PREVIEWS_MAX;
    if (preview < PREVIEWS_MAX && us > w->worst_us[preview]) w->worst_us[preview] = us < UINT32_MAX ? (uint32_t)us : UINT32_MAX;
    w->end = runner_render_work();
}

void RageRunner_Picture(void)
{
    if (!run.scenario) return;
    /* A turn of the loop for which the window had no free image drew nothing. Its time belongs to the next picture. */
    if (render_hooks.work) {
        const unsigned long long drawn = runner_render_work().pictures;
        if (drawn == run.pictures_drawn) return;
        run.pictures_drawn = drawn;
    }
    const uint64_t now = SDL_GetTicksNS();
    /* The renderer's own diagnostics of the picture, summed over the measured window. The renderer times no GPU
     * pass the runner can read, so the GPU series stays zero. */
    const double cpu_ms = process_cpu_ms(), gpu_ms = run.last_gpu_ms;
    RunnerRenderFrame drawn = {0};
    const int have_render = runner_render_last(&drawn);
    const int window = atomic_load(&run.measuring);
    if (window != run.window) {
        close_window();
        run.window = window;
        if (window > 0 && window <= WINDOWS_MAX) {
            RunnerWindow *w = &run.windows[window - 1];
            w->first = run.frames.count;
            w->begin = runner_render_work();
        }
    }
    if (window && run.last_picture_ns) {
        if (window > 0 && window <= WINDOWS_MAX) window_picture(&run.windows[window - 1], now - run.last_picture_ns);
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
    if (!SDL_PushEvent(&quit)) say("runner: cannot queue the quit: %s\n", SDL_GetError());
}

void RageRunner_LiveClose(void)
{
    if (run.scenario && !atomic_load(&run.reported)) {
        /* The game ended before the script did. */
        if (run.script.status == RUNNER_RUNNING) {
            run.script.status = RUNNER_FAILED;
            Com_Text(run.script.failure, sizeof run.script.failure, "the game ended at step %zu",
                           run.script.step + 1);
        }
        atomic_store(&run.reported, 1);
        write_report();
    }
}

void RageRunner_UnlockCheck(int live)
{
    if (live) atomic_fetch_add_explicit(&run.game_frames, 1ULL, memory_order_relaxed);
}

bool RageRunner_Drives(void)
{
    return run.scenario != NULL;
}

int RageRunner_Exit(int status)
{
    if (!run.scenario) return status;
    free((void *)run.argv);
    run.argv = NULL;
    return atomic_load(&run.status);
}
