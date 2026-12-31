/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sys/sys_crash.h"
#include "qcommon/com_format.h"

#include <SDL3/SDL.h>

#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <pthread.h>
#include <signal.h>
#include <sys/mman.h>
#endif

/* The alternate stack each armed thread gets, so a stack overflow still reaches Shimmy's handler. */
#define CRASH_ALT_STACK_BYTES ((size_t)128 * 1024)
#define CRASH_TEXT_MAX 8192

static ShimmyCrashConfig g_shimmy;
static bool g_installed;

bool Sys_VideoDriverOffscreen(void) {
    const char *driver = getenv("SDL_VIDEODRIVER");
    return driver && !strcmp(driver, "offscreen");
}

bool Sys_CrashDetectHeadless(void) {
    if (Sys_VideoDriverOffscreen())
        return true;
#if defined(__unix__) && !defined(__ANDROID__)
    const char *x11 = getenv("DISPLAY");
    const char *wayland = getenv("WAYLAND_DISPLAY");
    const bool no_x11 = !x11 || !x11[0];
    const bool no_wayland = !wayland || !wayland[0];
    return no_x11 && no_wayland;
#else
    return false;
#endif
}

static ShimmyCrashConfig shimmy_config(const Sys_CrashConfig *config) {
    const ShimmyCrashConfig out = {
        .desc = config->game,
        .crash_dir = config->crash_dir,
        .log_path = config->log_path,
        /* A headless run starts no helper: it never shows a dialog, and the next start collects its record. */
        .present = config->helper && !config->headless ? SHIMMY_CRASH_PRESENT_HELPER : SHIMMY_CRASH_PRESENT_NEXT_START,
        .headless = config->headless,
        .build_commit = config->build_commit,
    };
    return out;
}

int Sys_CrashHelperMain(int argc, char **argv, const Sys_CrashConfig *config) {
    if (!config)
        return -1;
    const ShimmyCrashConfig cfg = shimmy_config(config);
    return shimmy_crash_helper_main(argc, argv, &cfg);
}

bool Sys_CrashInstall(const Sys_CrashConfig *config) {
    if (g_installed)
        return true;
    const bool named = config && config->game;
    if (!named || !config->crash_dir || !config->crash_dir[0]) {
        (void)fprintf(stderr, "crash: no crash folder: the capture is off\n");
        return false;
    }
    g_shimmy = shimmy_config(config);
    /* Before this run writes its log: the last run's bundle takes that run's log tail. */
    if (config->show_pending)
        (void)shimmy_crash_check_pending(&g_shimmy);
    char err[512] = "";
    if (!shimmy_crash_install(&g_shimmy, err, sizeof err)) {
        (void)fprintf(stderr, "crash: capture refused: %s\n", err);
        return false;
    }
    g_installed = true;
    return true;
}

bool Sys_CrashIsInstalled(void) {
    return g_installed;
}

/* ---- The hang watchdog ---- */

static SDL_Mutex *g_watch_lock;
static SDL_Condition *g_watch_wake;
static SDL_Thread *g_watch_thread;
static unsigned g_hang_seconds;
static bool (*g_traced)(void);
static bool g_watch_stop;
static atomic_uint_fast64_t g_last_frame_ms;
#if !defined(_WIN32)
static pthread_t g_frame_thread;
static bool g_frame_thread_known;
#endif

/* The frame loop stalled: Shimmy's SIGABRT capture writes the record. The frame thread takes the signal where one is
 * known, so the record names it. */
static const char *(*g_stage)(void);
void Sys_CrashSetStage(const char *(*stage)(void)) { g_stage = stage; }

static void abort_hang(void) {
    const char *stage = g_stage ? g_stage() : NULL;
    const char *prefix = stage ? ", the video path is in: " : "";
    (void)fprintf(stderr, "crash: hang: no frame completed for %u seconds%s%s\n", g_hang_seconds,
            prefix, stage ? stage : "");
#if !defined(_WIN32)
    if (g_frame_thread_known && pthread_kill(g_frame_thread, SIGABRT) == 0)
        return;
#endif
    abort();
}

/* Before the first frame the watchdog waits with no limit. After it, each wait ends at the last frame plus
 * g_hang_seconds, which the caller configures. A frame in between moves the deadline. */
static int SDLCALL watch_main(void *unused) {
    (void)unused;
    const uint64_t limit_ms = (uint64_t)g_hang_seconds * 1000u;
    SDL_LockMutex(g_watch_lock);
    while (!g_watch_stop) {
        const uint64_t last = atomic_load(&g_last_frame_ms);
        if (!last) {
            SDL_WaitCondition(g_watch_wake, g_watch_lock);
            continue;
        }
        const uint64_t now = SDL_GetTicks();
        if (now < last + limit_ms) {
            const uint64_t left = last + limit_ms - now;
            (void)SDL_WaitConditionTimeout(g_watch_wake, g_watch_lock,
                                           left > SDL_MAX_SINT32 ? SDL_MAX_SINT32 : (Sint32)left);
            continue;
        }
        if (g_traced && g_traced()) {
            atomic_store(&g_last_frame_ms, now ? now : 1);
            continue;
        }
        SDL_UnlockMutex(g_watch_lock);
        abort_hang();
        return 0;
    }
    SDL_UnlockMutex(g_watch_lock);
    return 0;
}

static void watch_stop(void) {
    if (!g_watch_thread)
        return;
    SDL_LockMutex(g_watch_lock);
    g_watch_stop = true;
    SDL_SignalCondition(g_watch_wake);
    SDL_UnlockMutex(g_watch_lock);
    SDL_WaitThread(g_watch_thread, NULL);
    g_watch_thread = NULL;
    SDL_DestroyCondition(g_watch_wake);
    SDL_DestroyMutex(g_watch_lock);
    g_watch_wake = NULL;
    g_watch_lock = NULL;
}

void Sys_CrashWatchHangs(unsigned seconds, bool (*traced)(void)) {
    watch_stop();
    atomic_store(&g_last_frame_ms, 0);
    g_hang_seconds = seconds;
    g_traced = traced;
    g_watch_stop = false;
    if (!seconds)
        return;
    g_watch_lock = SDL_CreateMutex();
    g_watch_wake = SDL_CreateCondition();
    if (g_watch_lock && g_watch_wake)
        g_watch_thread = SDL_CreateThread(watch_main, "crash-watchdog", NULL);
    if (!g_watch_thread) {
        (void)fprintf(stderr, "crash: hang watchdog refused: %s\n", SDL_GetError());
        SDL_DestroyCondition(g_watch_wake);
        SDL_DestroyMutex(g_watch_lock);
        g_watch_wake = NULL;
        g_watch_lock = NULL;
    }
}

void Sys_CrashProgress(void) {
    if (!g_watch_thread || !atomic_load(&g_last_frame_ms))
        return;
    const uint64_t now = SDL_GetTicks();
    atomic_store(&g_last_frame_ms, now ? now : 1);
}

void Sys_CrashFrame(void) {
    if (!g_watch_thread)
        return;
    const uint64_t now = SDL_GetTicks();
    if (atomic_exchange(&g_last_frame_ms, now ? now : 1) != 0)
        return;
    /* The first frame names the frame thread and starts the deadline. */
    SDL_LockMutex(g_watch_lock);
#if !defined(_WIN32)
    g_frame_thread = pthread_self();
    g_frame_thread_known = true;
#endif
    SDL_SignalCondition(g_watch_wake);
    SDL_UnlockMutex(g_watch_lock);
}

void Sys_CrashUninstall(void) {
    watch_stop();
    if (g_installed)
        shimmy_crash_uninstall();
    g_installed = false;
}

void Sys_CrashFatal(const char *state, const char *path, const char *error) {
    (void)fprintf(stderr, "crash: startup error: %s\ncrash: file: %s\ncrash: error: %s\n", state, path, error);
    abort(); /* stderr is unbuffered: the lines are out */
}

void Sys_CrashArmThread(void) {
#if defined(_WIN32)
    ULONG bytes = (ULONG)CRASH_ALT_STACK_BYTES;
    (void)SetThreadStackGuarantee(&bytes);
#else
    stack_t current;
    if (sigaltstack(NULL, &current) == 0 && ((unsigned)current.ss_flags & (unsigned)SS_DISABLE) == 0u)
        return;
    void *alt = mmap(NULL, CRASH_ALT_STACK_BYTES, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (alt == MAP_FAILED)
        return;
    stack_t next = {.ss_sp = alt, .ss_flags = 0, .ss_size = CRASH_ALT_STACK_BYTES};
    if (sigaltstack(&next, NULL) != 0)
        (void)munmap(alt, CRASH_ALT_STACK_BYTES);
#endif
}

/* ---- The session context in the session log ---- */

typedef struct {
    atomic_flag busy;
    char last[CRASH_TEXT_MAX];
} CrashField;

static CrashField g_graphics = {ATOMIC_FLAG_INIT, ""}, g_activity = {ATOMIC_FLAG_INIT, ""},
                  g_step = {ATOMIC_FLAG_INIT, ""}, g_peripherals = {ATOMIC_FLAG_INIT, ""},
                  g_config = {ATOMIC_FLAG_INIT, ""}, g_cvars = {ATOMIC_FLAG_INIT, ""};

/* One "crash: <label>: <value>" line, or a "crash: <label>:" heading over an indented block for a value with lines.
 * Producer threads (input, audio) and the window thread call it, so each field takes its own flag. */
static void put_field(CrashField *field, const char *label, const char *value) {
    if (!value || !value[0])
        return;
    while (atomic_flag_test_and_set_explicit(&field->busy, memory_order_acquire)) {
    }
    /* The kept copy is cut at its size, so only that much is compared: a long value is written once, not every call. */
    if (strncmp(field->last, value, sizeof field->last - 1) != 0) {
        if (snprintf(field->last, sizeof field->last, "%s", value) < 0)
            field->last[0] = '\0';
        if (!strchr(value, '\n')) {
            (void)fprintf(stderr, "crash: %s: %s\n", label, value);
        } else {
            (void)fprintf(stderr, "crash: %s:\n", label);
            for (const char *line = value; *line;) {
                const char *end = strchr(line, '\n');
                const int len = end ? (int)(end - line) : (int)strlen(line);
                if (len)
                    (void)fprintf(stderr, "  %.*s\n", len, line);
                line += len + (end ? 1 : 0);
            }
        }
    }
    atomic_flag_clear_explicit(&field->busy, memory_order_release);
}

void Sys_CrashSetGraphics(const char *sdl_driver, const char *gpu_renderer) {
    char text[512];
    const char *driver = sdl_driver && sdl_driver[0] ? sdl_driver : "(none)";
    Com_Text(text, sizeof text, "SDL=%s GPU=%s", driver,
             gpu_renderer && gpu_renderer[0] ? gpu_renderer : "(unknown)");
    put_field(&g_graphics, "graphics", text);
}

void Sys_CrashSetActivity(const char *activity) {
    put_field(&g_activity, "activity", activity);
}

void Sys_CrashRecordStep(const char *step) {
    put_field(&g_step, "step", step);
}

void Sys_CrashSetPeripherals(const char *peripherals) {
    put_field(&g_peripherals, "peripherals", peripherals);
}

void Sys_CrashSetConfigExtra(const char *extra) {
    put_field(&g_config, "controls", extra);
}

static bool secret_name(const char *name) {
    static const char *const patterns[] = {"token", "secret", "pass",       "apikey",  "_key",
                                           "auth",  "cookie", "credential", "session"};
    for (size_t p = 0; p < sizeof patterns / sizeof patterns[0]; ++p) {
        const size_t plen = strlen(patterns[p]);
        for (const char *at = name; *at && strlen(at) >= plen; ++at) {
            if (SDL_strncasecmp(at, patterns[p], plen) == 0)
                return true;
        }
    }
    return false;
}

/** The state of one formatting walk over the cvars. */
typedef struct CvarDump {
    char *output;
    size_t capacity;
    size_t used;
    bool full;
} CvarDump;

/**
 * Appends one archived cvar to the dump, secrets redacted. Stops quietly when the buffer is full.
 *
 * @param user The CvarDump.
 * @param cvar One cvar of the registry.
 */
static void dump_cvar(void *user, const MoTechCvar *cvar) {
    CvarDump *dump = user;
    if (dump->full || !cvar->name[0] || !(cvar->flags & MOTECH_CVAR_ARCHIVE))
        return;
    /* An empty archived value is a setting the player never chose (the game settings): the game's own value plays, so
     * say that rather than print nothing. */
    const char *shown;
    if (secret_name(cvar->name))
        shown = "<REDACTED>";
    else
        shown = cvar->string[0] ? cvar->string : "<default>";
    const int n = snprintf(dump->output + dump->used, dump->capacity - dump->used, "%s = %s\n", cvar->name, shown);
    if (n < 0 || (size_t)n >= dump->capacity - dump->used) {
        dump->output[dump->used] = '\0';
        dump->full = true;
        return;
    }
    dump->used += (size_t)n;
}

size_t Sys_CrashFormatCvars(const MoTechCvarRegistry *vars, char *output, size_t capacity) {
    if (!output || !capacity)
        return 0;
    output[0] = '\0';
    CvarDump dump = {.output = output, .capacity = capacity};
    if (vars)
        motech_cvar_each(vars, dump_cvar, &dump);
    return dump.used;
}

void Sys_CrashRecordCvars(const MoTechCvarRegistry *vars) {
    static char text[CRASH_TEXT_MAX];
    if (Sys_CrashFormatCvars(vars, text, sizeof text))
        put_field(&g_cvars, "settings", text);
}
