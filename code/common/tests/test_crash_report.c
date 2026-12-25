/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The port's crash adapter on Shimmy's shared crash reporter (code/sys/sys_crash.h): the session context lines, the
 * settings formatter, real crashes captured in a child (headless, under a filter that kills any new process, the hang
 * watchdog, and the desktop helper copy), and the source invariants that keep one crash handler. */
#include "motech/cvar.h"
#include "shimmy/crash.h"
#include "sys/sys_crash.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__linux__)
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/seccomp.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <time.h>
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
                (void)fclose(f);
                return NULL;
            }
            buf = grown;
        }
        buf[len++] = (char)c;
    }
    (void)fclose(f);
    if (!buf)
        buf = calloc(1, 1);
    else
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
    (void)snprintf(out, cap, "%s/mw-crash-%s-XXXXXX", base && base[0] ? base : "/tmp", tag);
    CHECK(mkdtemp(out) != NULL);
}

/* ---- 3. The session context goes to stderr (the session log) once per change ---- */
static void test_context_lines(void) {
    char dir[512], log[640];
    make_temp_dir(dir, sizeof dir, "context");
    (void)snprintf(log, sizeof log, "%s/context.log", dir);
    CHECK(fflush(stderr) == 0);
    const int saved = dup(STDERR_FILENO);
    const int fd = open(log, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    CHECK(saved >= 0 && fd >= 0 && dup2(fd, STDERR_FILENO) >= 0);
    close(fd);
    Sys_CrashSetActivity("in Pause > Video options");
    Sys_CrashSetActivity("in Pause > Video options");
    Sys_CrashRecordStep("Opened Video options (from Pause)");
    Sys_CrashSetGraphics("dummy", "TestGPU");
    Sys_CrashSetPeripherals("Input:\n  Gamepad 1: DualSense\nAudio:\n  Device: Dummy Audio\n");
    CHECK(fflush(stderr) == 0);
    CHECK(dup2(saved, STDERR_FILENO) >= 0);
    close(saved);
    char *text = read_whole_file(log);
    CHECK(text != NULL);
    const char *first = strstr(text, "crash: activity: in Pause > Video options\n");
    CHECK(first != NULL && strstr(first + 1, "crash: activity:") == NULL);
    CHECK(strstr(text, "crash: step: Opened Video options (from Pause)\n") != NULL);
    CHECK(strstr(text, "crash: graphics: SDL=dummy GPU=TestGPU\n") != NULL);
    CHECK(strstr(text, "crash: peripherals:\n  Input:\n    Gamepad 1: DualSense\n  Audio:\n") != NULL);
    free(text);
    (void)remove(log);
    (void)rmdir(dir);
}

/* ---- 4. Real crashes in a child process ---- */
#if defined(__x86_64__)
#define TEST_AUDIT_ARCH AUDIT_ARCH_X86_64
#elif defined(__i386__)
#define TEST_AUDIT_ARCH AUDIT_ARCH_I386
#elif defined(__aarch64__)
#define TEST_AUDIT_ARCH AUDIT_ARCH_AARCH64
#endif
#ifndef __NR_clone3
#define __NR_clone3 435
#endif
#define DENY_SYSCALL(nr)                                                                                               \
    BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, (nr), 0, 1), BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_KILL)

/* From here on this process may not start a process or a thread: fork, vfork, clone, clone3, execve and execveat kill
 * it with SIGSYS. A capture that forks or execs then dies by SIGSYS, not by its own signal. */
static bool forbid_process_start(void) {
#if defined(TEST_AUDIT_ARCH)
    struct sock_filter filter[] = {
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, (uint32_t)offsetof(struct seccomp_data, arch)),
        BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, TEST_AUDIT_ARCH, 1, 0),
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_KILL),
        BPF_STMT(BPF_LD | BPF_W | BPF_ABS, (uint32_t)offsetof(struct seccomp_data, nr)),
#ifdef __NR_fork
        DENY_SYSCALL(__NR_fork),
#endif
#ifdef __NR_vfork
        DENY_SYSCALL(__NR_vfork),
#endif
        DENY_SYSCALL(__NR_clone),
        DENY_SYSCALL(__NR_clone3),
        DENY_SYSCALL(__NR_execve),
#ifdef __NR_execveat
        DENY_SYSCALL(__NR_execveat),
#endif
        BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW),
    };
    struct sock_fprog prog = {.len = (unsigned short)(sizeof filter / sizeof filter[0]), .filter = filter};
    return prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) == 0 && prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &prog, 0, 0) == 0;
#else
    return false;
#endif
}

static void sleep_ms(long ms) {
    struct timespec ts = {.tv_sec = ms / 1000, .tv_nsec = (ms % 1000) * 1000000L};
    while (nanosleep(&ts, &ts) != 0 && errno == EINTR) {
    }
}

static const char k_build_commit[] = "monkeywars 1.0.3 deadbee";
/* Beats of 100 ms a quiet watchdog child lives, twice its one second deadline. */
enum { QUIET_BEATS = 20 };

static Sys_CrashConfig child_config(const char *dir, char *crash_dir, size_t crash_cap, char *log, size_t log_cap,
                                    bool headless) {
    (void)snprintf(crash_dir, crash_cap, "%s/crashes", dir);
    (void)snprintf(log, log_cap, "%s/monkeywars.log", dir);
    const Sys_CrashConfig cfg = {.game = &k_game,
                                 .build_commit = k_build_commit,
                                 .crash_dir = crash_dir,
                                 .log_path = log,
                                 .headless = headless,
                                 .show_pending = true,
                                 .helper = true};
    return cfg;
}

/* segv and abort: headless. segv-nofork: headless under the process filter. hang and beat: the watchdog at one
 * second. helper: not headless, so Shimmy's helper copy of this binary bundles the record once this child ends. */
static int run_crash_child(const char *kind) {
    char dir[512], crash_dir[700], log[700];
    if (!getcwd(dir, sizeof dir))
        return 96;
    const bool helper = strcmp(kind, "helper") == 0;
    const Sys_CrashConfig cfg = child_config(dir, crash_dir, sizeof crash_dir, log, sizeof log, !helper);
    if (!freopen(log, "a", stderr))
        return 90;
    if (setvbuf(stderr, NULL, _IONBF, 0) != 0 || fprintf(stderr, "final session marker line\n") < 0)
        return 97;
    if (!Sys_CrashInstall(&cfg))
        return 91;
    Sys_CrashSetActivity("in Pause > Video options");
    Sys_CrashRecordStep("Opened Video options (from Pause)");

    const bool watchdog = strcmp(kind, "hang") == 0 || strcmp(kind, "beat") == 0 || strcmp(kind, "progress") == 0 ||
                          strcmp(kind, "early-progress") == 0;
    if (watchdog)
        Sys_CrashWatchHangs(1, NULL);
    if (strcmp(kind, "segv-nofork") == 0 && !forbid_process_start())
        return 95;
    if (strcmp(kind, "segv") == 0 || strcmp(kind, "segv-nofork") == 0 || helper) {
        /* Aligned non-null unmapped address avoids UBSan null check while raising real SIGSEGV. */
        volatile int *volatile bad = (volatile int *)(uintptr_t)0x100;
        *bad = 42;
        return 92;
    }
    if (strcmp(kind, "abort") == 0) {
        abort();
        return 93;
    }
    if (strcmp(kind, "hang") == 0) {
        /* Two frames start the deadline, then the frame loop stops: the watchdog aborts this thread. */
        Sys_CrashFrame();
        Sys_CrashFrame();
        for (;;)
            pause();
    }
    if (strcmp(kind, "progress") == 0) {
        /* One slow frame: two frames start the deadline, then only work inside the frame reports, every 100 ms for 2 s,
         * past the one second deadline. Progress counts as life, so the watchdog stays quiet. */
        Sys_CrashFrame();
        Sys_CrashFrame();
        for (int i = 0; i < QUIET_BEATS; ++i) {
            Sys_CrashProgress();
            sleep_ms(100);
        }
        Sys_CrashUninstall();
        return 0;
    }
    if (strcmp(kind, "early-progress") == 0) {
        /* Progress before the first frame starts no deadline: a slow start is the watchdog's wait with no limit. */
        for (int i = 0; i < QUIET_BEATS; ++i) {
            Sys_CrashProgress();
            sleep_ms(100);
        }
        Sys_CrashUninstall();
        return 0;
    }
    if (strcmp(kind, "beat") == 0) {
        /* Frames every 100 ms for 2 s, past the one second deadline: the heartbeat keeps the watchdog quiet. */
        for (int i = 0; i < QUIET_BEATS; ++i) {
            Sys_CrashFrame();
            sleep_ms(100);
        }
        Sys_CrashUninstall();
        return 0;
    }
    return 94;
}

static int count_entries(const char *dir, const char *prefix, char *last, size_t last_cap) {
    DIR *d = opendir(dir);
    if (!d)
        return 0;
    int n = 0;
    for (struct dirent *e = readdir(d); e; e = readdir(d)) {
        if (e->d_name[0] == '.' || strncmp(e->d_name, prefix, strlen(prefix)) != 0)
            continue;
        ++n;
        if (last)
            (void)snprintf(last, last_cap, "%s/%s", dir, e->d_name);
    }
    closedir(d);
    return n;
}

static void remove_tree(const char *path) {
    DIR *d = opendir(path);
    if (d) {
        for (struct dirent *e = readdir(d); e; e = readdir(d)) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
                continue;
            char child[1024];
            (void)snprintf(child, sizeof child, "%s/%s", path, e->d_name);
            remove_tree(child);
        }
        closedir(d);
        (void)rmdir(path);
        return;
    }
    (void)remove(path);
}

/* A started child: its kind, the signal it must die by (0: exit 0 and leave no record), its folder and its process. */
typedef struct Child {
    const char *kind;
    int expect_sig;
    char dir[512];
    pid_t pid;
} Child;

/* Starts one child in a folder of its own. */
static void start_child(Child *child) {
    make_temp_dir(child->dir, sizeof child->dir, child->kind);
    if (strcmp(child->kind, "helper") == 0)
        CHECK(prctl(PR_SET_CHILD_SUBREAPER, 1, 0, 0, 0) == 0); /* the orphaned helper comes back to this process */
    child->pid = fork();
    CHECK(child->pid >= 0);
    if (child->pid == 0) {
        (void)setenv("ASAN_OPTIONS", "handle_segv=0:handle_abort=0:allow_user_segv_handler=1:detect_leaks=0", 1);
        /* No display reaches the helper's dialog: it reports on stderr and still bundles the record. */
        (void)unsetenv("WAYLAND_DISPLAY");
        (void)unsetenv("DISPLAY");
        (void)unsetenv("XDG_RUNTIME_DIR");
        if (chdir(child->dir) != 0)
            _exit(98);
        execl("/proc/self/exe", "com_test_crash_report", "--crash-child", child->kind, (char *)NULL);
        _exit(99);
    }
}

/* Waits for a started child and checks what it left behind. */
static void verify_child(const Child *child) {
    const char *kind = child->kind;
    const char *dir = child->dir;
    const int expect_sig = child->expect_sig;
    const pid_t pid = child->pid;
    const bool helper = strcmp(kind, "helper") == 0;
    int status = 0;
    CHECK(waitpid(pid, &status, 0) == pid);
    if (expect_sig)
        CHECK(WIFSIGNALED(status) && WTERMSIG(status) == expect_sig);
    else
        CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);

    char crash_dir[700], log[700], pending[1024] = "";
    const Sys_CrashConfig cfg = child_config(dir, crash_dir, sizeof crash_dir, log, sizeof log, true);
    if (helper) {
        /* The helper saw the game's pipe close, bundled the record and ended: wait for its exit. */
        int helper_status = 0;
        const pid_t reaped = waitpid(-1, &helper_status, 0);
        CHECK(reaped > 0 && WIFEXITED(helper_status) && WEXITSTATUS(helper_status) == 0);
        CHECK(prctl(PR_SET_CHILD_SUBREAPER, 0, 0, 0, 0) == 0);
        CHECK(count_entries(crash_dir, SHIMMY_CRASH_PENDING_PREFIX, NULL, 0) == 0);
        char bundle[1024] = "";
        CHECK(count_entries(crash_dir, "2", bundle, sizeof bundle) == 1);
        char report[1100];
        (void)snprintf(report, sizeof report, "%s/" SHIMMY_CRASH_REPORT_FILE, bundle);
        char *text = read_whole_file(report);
        CHECK(text != NULL && strstr(text, "SIGSEGV") != NULL && strstr(text, "MonkeyWars") != NULL);
        CHECK(strstr(text, "Build commit: monkeywars 1.0.3 deadbee\n") != NULL);
        CHECK(strstr(text, "\nRegisters:\n") != NULL);
        CHECK(strstr(text, "\nStack words (from SP):\n") != NULL);
        CHECK(strstr(text, "\nBacktrace:\n") != NULL);
        CHECK(strstr(text, "\nLoaded modules:\n") != NULL);
        free(text);
        remove_tree(dir);
        return;
    }
    if (!expect_sig) {
        CHECK(count_entries(crash_dir, SHIMMY_CRASH_PENDING_PREFIX, NULL, 0) == 0);
        remove_tree(dir);
        return;
    }
    /* The dying process wrote one pending record and nothing else: the next start bundles it. */
    CHECK(count_entries(crash_dir, SHIMMY_CRASH_PENDING_PREFIX, pending, sizeof pending) == 1);
    char *raw = read_whole_file(pending);
    CHECK(raw != NULL);
    ShimmyCrashRecord rec;
    CHECK(shimmy_crash_parse_record(raw, &rec));
    free(raw);
    CHECK(rec.signal == expect_sig && rec.pid == (uint64_t)pid && !strcmp(rec.game_id, "monkeywars"));
    CHECK(!strcmp(rec.title, "MonkeyWars") && !strcmp(rec.version, "1.0.3"));
    CHECK(!strcmp(rec.build_commit, k_build_commit));
    CHECK(rec.register_count > 0);
    CHECK(rec.stack_word_count > 0);
    CHECK(rec.backtrace_count > 0);
    CHECK(rec.module_count > 0);
    if (expect_sig == SIGSEGV)
        CHECK(rec.fault_address == 0x100);
    if (!strcmp(kind, "hang"))
        CHECK(rec.thread_id == (uint64_t)pid); /* the frame thread, here the child's main thread */

    const ShimmyCrashConfig next = {
        .desc = cfg.game, .crash_dir = cfg.crash_dir, .log_path = cfg.log_path, .headless = true};
    ShimmyCrashBundle bundle;
    char err[512] = "";
    CHECK(shimmy_crash_collect_pending(&next, &bundle, err, sizeof err) == 1);
    CHECK(count_entries(crash_dir, SHIMMY_CRASH_PENDING_PREFIX, NULL, 0) == 0);
    char path[1200];
    (void)snprintf(path, sizeof path, "%s/" SHIMMY_CRASH_LOG_FILE, bundle.dir);
    char *tail = read_whole_file(path);
    CHECK(tail != NULL);
    CHECK(strstr(tail, "final session marker line\n") != NULL);
    CHECK(strstr(tail, "crash: activity: in Pause > Video options\n") != NULL);
    CHECK(strstr(tail, "crash: step: Opened Video options (from Pause)\n") != NULL);
    if (!strcmp(kind, "hang"))
        CHECK(strstr(tail, "crash: hang: no frame completed for 1 seconds\n") != NULL);
    free(tail);
    char *report = read_whole_file(bundle.report_path);
    CHECK(report != NULL && strstr(report, expect_sig == SIGSEGV ? "SIGSEGV" : "SIGABRT") != NULL);
    CHECK(strstr(report, "Build commit: monkeywars 1.0.3 deadbee\n") != NULL);
    CHECK(strstr(report, "\nRegisters:\n") != NULL);
    CHECK(strstr(report, "\nStack words (from SP):\n") != NULL);
    CHECK(strstr(report, "\nBacktrace:\n") != NULL);
    CHECK(strstr(report, "\nLoaded modules:\n") != NULL);
    free(report);
    remove_tree(dir);
}

static void test_child_crashes(void) {
    /* These run side by side: the watchdog ones wait out real seconds, so the wait is paid once.
     * The capture starts nothing: under a filter that kills any new process with SIGSYS, segv-nofork still dies by its own
     * SIGSEGV and leaves the record for the next start.
     * The hang watchdog: no frame for one second aborts the frame thread, and Shimmy captures the SIGABRT. Frames every
     * 100 ms keep it quiet, as does work inside one long frame, and before the first frame it starts nothing. */
    Child together[] = {
        {.kind = "segv", .expect_sig = SIGSEGV},
        {.kind = "abort", .expect_sig = SIGABRT},
#if defined(TEST_AUDIT_ARCH)
        {.kind = "segv-nofork", .expect_sig = SIGSEGV},
#endif
        {.kind = "hang", .expect_sig = SIGABRT},
        {.kind = "beat"},
        {.kind = "progress"},
        {.kind = "early-progress"},
    };
    const size_t count = sizeof together / sizeof together[0];
    for (size_t i = 0; i < count; ++i)
        start_child(&together[i]);
    for (size_t i = 0; i < count; ++i)
        verify_child(&together[i]);
    /* The desktop helper copy bundles the record the moment the game ends. It runs alone: its check reaps any child. */
    Child helper = {.kind = "helper", .expect_sig = SIGSEGV};
    start_child(&helper);
    verify_child(&helper);
}
#endif

/* ---- 5. One crash handler: Shimmy's. The port's adapter shows nothing and starts nothing itself. ---- */
static void check_absent(const char *text, const char *token, const char *where) {
    if (strstr(text, token) != NULL)
        (void)fprintf(stderr, "forbidden token in %s: %s\n", where, token);
    CHECK(strstr(text, token) == NULL);
}

static char *read_repo_file(const char *repo_root, const char *relative) {
    char path[1024];
    (void)snprintf(path, sizeof path, "%s/%s", repo_root, relative);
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
        (void)snprintf(path, sizeof path, "%s/%s", repo_root, retired[i]);
        FILE *f = fopen(path, "rb");
        if (f) {
            (void)fprintf(stderr, "retired crash or uninstall unit present: %s\n", retired[i]);
            (void)fclose(f);
        }
        CHECK(f == NULL);
    }
}

int main(int argc, char **argv) {
#if defined(__linux__)
    if (argc >= 3 && strcmp(argv[1], "--crash-child") == 0)
        return run_crash_child(argv[2]);
    if (argc >= 2 && strcmp(argv[1], SHIMMY_CRASH_HELPER_FLAG) == 0) {
        /* Shimmy's helper copy of this binary runs in the crashing child's folder (verify_child), whose crashes/ it
         * bundles once the child ends. */
        char dir[512], crash_dir[700], log[700];
        if (!getcwd(dir, sizeof dir))
            return 2;
        const Sys_CrashConfig cfg = child_config(dir, crash_dir, sizeof crash_dir, log, sizeof log, false);
        return Sys_CrashHelperMain(argc, argv, &cfg);
    }
#endif
    const char *repo_root = (argc >= 2) ? argv[1] : ".";
    test_headless();
    test_cvars();
    test_source_invariants(repo_root);
#if defined(__linux__)
    test_context_lines();
    test_child_crashes();
#endif
    printf("test_crash_report: %d checks passed\n", g_checks);
    return 0;
}
