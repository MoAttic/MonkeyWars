/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The port's crash adapter on Shimmy's shared crash reporter (code/sys/sys_crash.h): the session context lines, the
 * settings formatter, the config the adapter hands Shimmy, the hang watchdog on a fake thread and clock, and the source
 * invariants that keep one crash handler. Shimmy's own tests crash real processes. */
#include "motech/cvar.h"
#include "shimmy/crash.h"
#include "qcommon/com_note.h"
#include "sys/sys_crash.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__linux__)
#include <SDL3/SDL.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

static int g_checks = 0;

static void check_impl(bool cond, const char *expr, int line) {
    ++g_checks;
    if (!cond) {
        (void)fprintf(stderr, "FAIL line %d: %s\n", line, expr);
        exit(1);
    }
}

#define CHECK(cond) check_impl((cond), #cond, __LINE__)

static char *read_whole_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f)
        return NULL;
    char *buf = NULL;
    size_t len = 0, cap = 0;
    for (int c; (c = fgetc(f)) != EOF;) {
        if (len + 2 > cap) {
            cap = cap ? cap * 2 : 4096;
            char *grown = realloc(buf, cap);
            if (!grown) {
                free(buf);
                CHECK(fclose(f) == 0);
                return NULL;
            }
            buf = grown;
        }
        buf[len++] = (char)c;
    }
    CHECK(fclose(f) == 0);
    if (!buf) {
        return calloc(1, 1);
    }
    buf[len] = '\0';
    return buf;
}

static const ShimmyGameDescriptor k_game = {
    .id = "monkeywars",
    .title = "MonkeyWars",
    .version = "1.0.3",
    .executable_name = "monkeywars",
    .accent_rgb = 0x0067C0u,
    .issue_url = "https://github.com/MoAttic/MonkeyWars/issues/new",
};

/* ---- 1. Headless comes from the SDL video driver or a missing display ---- */
static void test_headless(void) {
    setenv("SDL_VIDEODRIVER", "offscreen", 1);
    CHECK(Sys_VideoDriverOffscreen());
    CHECK(Sys_CrashDetectHeadless());
    setenv("SDL_VIDEODRIVER", "x11", 1);
    setenv("DISPLAY", ":0", 1);
    CHECK(!Sys_VideoDriverOffscreen());
    CHECK(!Sys_CrashDetectHeadless());
    unsetenv("DISPLAY");
    unsetenv("WAYLAND_DISPLAY");
    CHECK(Sys_CrashDetectHeadless());
    setenv("WAYLAND_DISPLAY", "wayland-0", 1);
    CHECK(!Sys_CrashDetectHeadless());
    unsetenv("SDL_VIDEODRIVER");
}

/* ---- 2. The archived settings, secrets redacted ---- */
static void test_cvars(void) {
    MoTechCvarRegistry *vars = motech_cvar_registry_create();
    CHECK(vars != NULL);
    CHECK(motech_cvar_register(vars, "r_windowWidth", "1280", MOTECH_CVAR_ARCHIVE) != NULL);
    CHECK(motech_cvar_register(vars, "auth_token", "do_not_leak", MOTECH_CVAR_ARCHIVE) != NULL);
    CHECK(motech_cvar_register(vars, "cl_runOnly", "1", 0) != NULL);
    /* A game setting the player never chose is empty: it reads as the game default, never as nothing. */
    CHECK(motech_cvar_register(vars, "g_bloodColor", "", MOTECH_CVAR_ARCHIVE) != NULL);
    CHECK(motech_cvar_register(vars, "g_twoPlayerLayout", "", MOTECH_CVAR_ARCHIVE) != NULL);
    char out[1024];
    CHECK(Sys_CrashFormatCvars(vars, out, sizeof out) > 0);
    CHECK(strstr(out, "g_bloodColor = <default>\n") != NULL);
    CHECK(strstr(out, "g_twoPlayerLayout = <default>\n") != NULL);
    CHECK(strstr(out, "r_windowWidth = 1280\n") != NULL);
    CHECK(strstr(out, "auth_token = <REDACTED>\n") != NULL);
    CHECK(strstr(out, "do_not_leak") == NULL);
    CHECK(strstr(out, "cl_runOnly") == NULL);
    char tiny[8];
    CHECK(Sys_CrashFormatCvars(vars, tiny, sizeof tiny) == 0 && tiny[0] == '\0');
    motech_cvar_registry_destroy(vars);
}

#if defined(__linux__)
static void make_temp_dir(char *out, size_t cap, const char *tag) {
    const char *base = getenv("TMPDIR");
    CHECK(snprintf(out, cap, "%s/mw-crash-%s-XXXXXX", base && base[0] ? base : "/tmp", tag) >= 0);
    CHECK(mkdtemp(out) != NULL);
}

/* The session context comes as notes. They go where the test captures stderr. */
static void show_note(const char *line) {
    (void)fprintf(stderr, "%s\n", line);
}

/* ---- 3. The session context goes to the notes once per change ---- */
static void test_context_lines(void) {
    char dir[512], log[640];
    make_temp_dir(dir, sizeof dir, "context");
    CHECK(snprintf(log, sizeof log, "%s/context.log", dir) >= 0);
    CHECK(fflush(stderr) == 0);
    const int saved = dup(STDERR_FILENO);
    const int fd = open(log, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    CHECK(saved >= 0 && fd >= 0 && dup2(fd, STDERR_FILENO) >= 0);
    close(fd);
    Com_NoteTo(show_note);
    Sys_CrashSetActivity("in Pause > Video");
    Sys_CrashSetActivity("in Pause > Video");
    Sys_CrashRecordStep("Opened Video (from Pause)");
    Sys_CrashSetGraphics("dummy", "TestGPU");
    Sys_CrashSetPeripherals("Input:\n  Gamepad 1: DualSense\nAudio:\n  Device: Dummy Audio\n");
    CHECK(fflush(stderr) == 0);
    CHECK(dup2(saved, STDERR_FILENO) >= 0);
    close(saved);
    char *text = read_whole_file(log);
    CHECK(text != NULL);
    const char *first = strstr(text, "session: activity: in Pause > Video\n");
    CHECK(first != NULL && strstr(first + 1, "session: activity:") == NULL);
    CHECK(strstr(text, "session: step: Opened Video (from Pause)\n") != NULL);
    CHECK(strstr(text, "session: graphics: SDL=dummy GPU=TestGPU\n") != NULL);
    CHECK(strstr(text, "session: peripherals:\n  Input:\n    Gamepad 1: DualSense\n  Audio:\n") != NULL);
    free(text);
    CHECK(remove(log) == 0);
    (void)rmdir(dir);
}

/* ---- 4. The adapter over a fake Shimmy ---- */
#define STUB(type, symbol, ...)                                                                                        \
    type stub_##symbol(__VA_ARGS__) __asm__("__wrap_" #symbol);                                                        \
    type stub_##symbol(__VA_ARGS__)
#define REAL(type, symbol, ...) type real_##symbol(__VA_ARGS__) __asm__("__real_" #symbol)

static struct {
    int installs, uninstalls, pendings, helpers;
    bool refuse, pending_first;
    ShimmyCrashConfig seen;
} shim;

STUB(bool, shimmy_crash_install, const ShimmyCrashConfig *cfg, char *err, size_t err_cap) {
    ++shim.installs;
    shim.seen = *cfg;
    shim.pending_first = shim.pendings > 0;
    if (shim.refuse)
        CHECK(snprintf(err, err_cap, "no room") >= 0);
    return !shim.refuse;
}

STUB(void, shimmy_crash_uninstall, void) {
    ++shim.uninstalls;
}

STUB(int, shimmy_crash_check_pending, const ShimmyCrashConfig *cfg) {
    CHECK(cfg->crash_dir != NULL);
    ++shim.pendings;
    return 0;
}

STUB(int, shimmy_crash_helper_main, int argc, char **argv, const ShimmyCrashConfig *cfg) {
    CHECK(argc == 1 && argv != NULL);
    ++shim.helpers;
    shim.seen = *cfg;
    return 7;
}

static const Sys_CrashConfig k_config = {.game = &k_game,
                                         .build_commit = "monkeywars 1.0.3 deadbee",
                                         .crash_dir = "crashes",
                                         .log_path = "monkeywars.log",
                                         .show_pending = true,
                                         .helper = true};

static void test_adapter(void) {
    Sys_CrashConfig config = k_config;
    config.crash_dir = "";
    CHECK(!Sys_CrashInstall(NULL) && !Sys_CrashInstall(&config) && shim.installs == 0);
    shim.refuse = true;
    CHECK(!Sys_CrashInstall(&k_config) && !Sys_CrashIsInstalled() && shim.installs == 1);
    shim.refuse = false;
    shim.pendings = 0;
    CHECK(Sys_CrashInstall(&k_config) && Sys_CrashIsInstalled());
    CHECK(shim.pendings == 1 && shim.pending_first);
    CHECK(shim.seen.desc == &k_game && !shim.seen.headless && shim.seen.present == SHIMMY_CRASH_PRESENT_HELPER);
    CHECK(!strcmp(shim.seen.crash_dir, "crashes") && !strcmp(shim.seen.log_path, "monkeywars.log"));
    CHECK(!strcmp(shim.seen.build_commit, k_config.build_commit));
    CHECK(Sys_CrashInstall(&k_config) && shim.installs == 2);
    Sys_CrashUninstall();
    Sys_CrashUninstall();
    CHECK(shim.uninstalls == 1 && !Sys_CrashIsInstalled());

    /* A headless run starts no helper, and a run that shows nothing reads no pending record. */
    config = k_config;
    config.headless = true;
    config.show_pending = false;
    CHECK(Sys_CrashInstall(&config) && shim.pendings == 1);
    CHECK(shim.seen.headless && shim.seen.present == SHIMMY_CRASH_PRESENT_NEXT_START);
    Sys_CrashUninstall();

    char name[] = "monkeywars";
    char *argv[] = {name, NULL};
    CHECK(Sys_CrashHelperMain(1, argv, NULL) == -1 && shim.helpers == 0);
    CHECK(Sys_CrashHelperMain(1, argv, &k_config) == 7 && shim.helpers == 1);
    CHECK(shim.seen.present == SHIMMY_CRASH_PRESENT_HELPER);

    Sys_CrashArmThread();
    stack_t armed;
    CHECK(sigaltstack(NULL, &armed) == 0 && ((unsigned)armed.ss_flags & (unsigned)SS_DISABLE) == 0u);
}

/* ---- 5. The hang watchdog on a fake thread and clock ---- */
typedef enum { HANG, FRAMES, WORK, EARLY_WORK, TRACED } Watch;

/* Beats of 100 ms before the frame loop stops, twice the one second deadline. */
enum { BEATS = 20 };

static struct {
    Watch kind;
    bool refuse;
    int created, joined, waits, idle_waits, beats, kills, signal, traced;
    uint64_t now;
    Sint32 first_wait;
    SDL_ThreadFunction run;
    void *data;
} dog;

static int dog_thread;

STUB(SDL_Thread *, SDL_CreateThreadRuntime, SDL_ThreadFunction run, const char *name, void *data,
     SDL_FunctionPointer begin, SDL_FunctionPointer end) {
    (void)name;
    (void)begin;
    (void)end;
    ++dog.created;
    dog.run = run;
    dog.data = data;
    return dog.refuse ? NULL : (SDL_Thread *)&dog_thread;
}

STUB(void, SDL_WaitThread, SDL_Thread *thread, int *status) {
    CHECK(thread == (SDL_Thread *)&dog_thread && status == NULL);
    ++dog.joined;
}

REAL(Uint64, SDL_GetTicks, void);
STUB(Uint64, SDL_GetTicks, void) {
    return dog.run ? dog.now : real_SDL_GetTicks();
}

STUB(void, SDL_WaitCondition, SDL_Condition *wake, SDL_Mutex *lock) {
    CHECK(wake != NULL && lock != NULL && ++dog.waits < 100);
    if (++dog.idle_waits == 1 && dog.kind == EARLY_WORK) {
        /* Work before the first frame starts no deadline: the next wait has no limit either. */
        Sys_CrashProgress();
        return;
    }
    Sys_CrashFrame();
    Sys_CrashFrame();
}

STUB(bool, SDL_WaitConditionTimeout, SDL_Condition *wake, SDL_Mutex *lock, Sint32 milliseconds) {
    CHECK(wake != NULL && lock != NULL && milliseconds > 0 && ++dog.waits < 100);
    if (!dog.first_wait)
        dog.first_wait = milliseconds;
    if ((dog.kind == FRAMES || dog.kind == WORK) && dog.beats < BEATS) {
        ++dog.beats;
        dog.now += 100;
        if (dog.kind == FRAMES)
            Sys_CrashFrame();
        else
            Sys_CrashProgress();
        return true;
    }
    dog.now += (uint64_t)milliseconds;
    return false;
}

STUB(int, pthread_kill, pthread_t thread, int signal_number) {
    CHECK(pthread_equal(thread, pthread_self()));
    ++dog.kills;
    dog.signal = signal_number;
    return 0;
}

static bool traced(void) {
    return dog.kind == TRACED && dog.traced++ == 0;
}

static const char *stage(void) {
    return "present";
}

/* Runs the watchdog's body until it ends the frame thread, its stderr in output. */
static void watch(Watch kind, char *output, size_t capacity) {
    dog.kind = kind;
    dog.waits = dog.idle_waits = dog.beats = dog.kills = dog.traced = 0;
    dog.first_wait = 0;
    dog.now = 1000;
    Sys_CrashWatchHangs(1, traced);
    FILE *file = tmpfile();
    CHECK(file != NULL && fflush(stderr) == 0);
    const int saved = dup(STDERR_FILENO);
    CHECK(saved >= 0 && dup2(fileno(file), STDERR_FILENO) >= 0);
    const int result = dog.run(dog.data);
    CHECK(fflush(stderr) == 0 && dup2(saved, STDERR_FILENO) >= 0);
    close(saved);
    CHECK(fseek(file, 0, SEEK_SET) == 0);
    const size_t got = fread(output, 1, capacity - 1, file);
    output[got] = '\0';
    CHECK(fclose(file) == 0);
    CHECK(result == 0 && dog.kills == 1 && dog.signal == SIGABRT && dog.first_wait == 1000);
}

static void test_watchdog(void) {
    char output[512];
    Sys_CrashWatchHangs(0, NULL);
    Sys_CrashFrame();
    Sys_CrashProgress();
    CHECK(dog.created == 0);
    dog.refuse = true;
    Sys_CrashWatchHangs(1, NULL);
    Sys_CrashFrame();
    CHECK(dog.created == 1);
    dog.refuse = false;
    Sys_CrashSetStage(stage);

    watch(HANG, output, sizeof output);
    CHECK(dog.now == 2000);
    CHECK(strstr(output, "crash: hang: no frame completed for 1 seconds, the video path is in: present\n") != NULL);
    watch(FRAMES, output, sizeof output);
    CHECK(dog.beats == BEATS && dog.now == 4000); /* one second after the last frame */
    watch(WORK, output, sizeof output);
    CHECK(dog.beats == BEATS && dog.now == 4000);
    watch(EARLY_WORK, output, sizeof output);
    CHECK(dog.idle_waits == 2 && dog.now == 2000);
    watch(TRACED, output, sizeof output);
    CHECK(dog.traced == 2 && dog.now == 3000); /* a held debugger buys one more deadline */
    const int joined = dog.joined;
    Sys_CrashUninstall();
    CHECK(dog.joined == joined + 1);
    dog.run = NULL;
}
#endif

/* ---- 6. One crash handler: Shimmy's. The port's adapter shows nothing and starts nothing itself. ---- */
static void check_absent(const char *text, const char *token, const char *where) {
    if (strstr(text, token) != NULL)
        (void)fprintf(stderr, "forbidden token in %s: %s\n", where, token);
    CHECK(strstr(text, token) == NULL);
}

static char *read_repo_file(const char *repo_root, const char *relative) {
    char path[1024];
    CHECK(snprintf(path, sizeof path, "%s/%s", repo_root, relative) >= 0);
    char *text = read_whole_file(path);
    if (!text)
        (void)fprintf(stderr, "missing %s\n", relative);
    CHECK(text != NULL);
    return text;
}

static void test_source_invariants(const char *repo_root) {
    char *adapter = read_repo_file(repo_root, "code/sys/sys_crash.c");
    static const char *const banned[] = {"fork(", "execv", "system(", "MessageBox", "sigaction(", "SetUnhandledExceptionFilter",
                                         "zenity", "crash-pending"};
    for (size_t i = 0; i < sizeof banned / sizeof banned[0]; ++i)
        check_absent(adapter, banned[i], "code/sys/sys_crash.c");
    CHECK(strstr(adapter, "shimmy_crash_install(") != NULL && strstr(adapter, "shimmy_crash_check_pending(") != NULL &&
          strstr(adapter, "shimmy_crash_helper_main(") != NULL);
    CHECK(strstr(adapter, ".build_commit = config->build_commit") != NULL);
    check_absent(adapter, "dbg_env", "code/sys/sys_crash.c");
    check_absent(adapter, "shimmy_crash_capture_backtrace(", "code/sys/sys_crash.c");
    check_absent(adapter, "shimmy_crash_collect_modules(", "code/sys/sys_crash.c");
    free(adapter);

    char *entry = read_repo_file(repo_root, "code/sys/sys_game_entry.c");
    const char *uninstall = strstr(entry, "= uninstall_main(argc, argv)");
    const char *helper = strstr(entry, "Sys_CrashHelperMain(argc, argv,");
    CHECK(uninstall && helper && uninstall < helper); /* Shimmy's start order: the uninstaller, then the helper */
    CHECK(strstr(entry, ".build_commit = inst_game.version") != NULL);
    check_absent(entry, "--crash-dialog", "code/sys/sys_game_entry.c");
    free(entry);

    char *android_game = read_repo_file(repo_root, "code/sys/android/android_game.c");
    CHECK(strstr(android_game, ".build_commit = inst_game.version") != NULL);
    free(android_game);

    /* The run starts the hang watchdog and arms its thread, and the frame loop beats it once a frame. */
    char *run_entry = read_repo_file(repo_root, "code/sys/sys_game_entry.c");
    CHECK(strstr(run_entry, "Sys_CrashWatchHangs((unsigned)seconds, Sys_Traced)") != NULL);
    CHECK(strstr(run_entry, "Sys_CrashArmThread()") != NULL);
    free(run_entry);
    char *frame_loop = read_repo_file(repo_root, "code/sys/sys_frame.c");
    CHECK(strstr(frame_loop, "Sys_CrashFrame()") != NULL);
    free(frame_loop);

    char *shimmy = read_repo_file(repo_root, "packaging/native/inst_shimmy.c");
    CHECK(strstr(shimmy, "desc->issue_url = INST_SHIMMY_ISSUE_URL;") != NULL);
    free(shimmy);

    /* Android: Shimmy's SDL game Activity installs the crash reporter and shows the pending report. */
    char *apk = read_repo_file(repo_root, "packaging/android/apk.cmake");
    CHECK(strstr(apk, "GAME_ACTIVITY SDL") != NULL);
    free(apk);

    static const char *const retired[] = {
        "code/sys/sys_crash_dialog.c",
        "packaging/android/game-java/org/monkeywars/game/CrashReportActivity.java",
        "packaging/android/game-java/org/monkeywars/game/CrashReportParser.java",
        "packaging/android/game-java/org/monkeywars/game/MonkeyWarsActivity.java",
        "packaging/android/AndroidManifest.xml",
        "packaging/android/InstallerManifest.xml",
        "packaging/linux/monkeywars-uninstall",
        "packaging/native/inst_platform.c",
        "packaging/native/inst_ui.c",
        "packaging/native/inst_uninstall.c",
        "packaging/native/inst_wizard.c",
    };
    for (size_t i = 0; i < sizeof retired / sizeof retired[0]; ++i) {
        char path[1024];
        CHECK(snprintf(path, sizeof path, "%s/%s", repo_root, retired[i]) >= 0);
        FILE *f = fopen(path, "rb");
        if (f) {
            (void)fprintf(stderr, "retired crash or uninstall unit present: %s\n", retired[i]);
            CHECK(fclose(f) == 0);
        }
        CHECK(f == NULL);
    }
}

int main(int argc, char **argv) {
    const char *repo_root = (argc >= 2) ? argv[1] : ".";
    test_headless();
    test_cvars();
    test_source_invariants(repo_root);
#if defined(__linux__)
    test_context_lines();
    test_adapter();
    test_watchdog();
#endif
    printf("test_crash_report: %d checks passed\n", g_checks);
    return 0;
}
