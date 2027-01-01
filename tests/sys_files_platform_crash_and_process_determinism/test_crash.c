/* SPDX-License-Identifier: GPL-3.0-or-later */
/* sys_crash.c with no crash raised: the settings dump at every capacity, the session context lines,
 * refused installs, the helper entry and a watchdog that never fires. */
#include "../test_text.h"
#include "qcommon/com_note.h"
#include "sys/sys_crash.h"
#include "test_check.h"
#include "test_harness.h"

#include <SDL3/SDL.h>

#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { TEXT_MAX = 8192, DUMP_MAX = 512, CAPTURE_MAX = 65536 };

static void add(MoTechCvarRegistry *vars, const char *name, const char *value, unsigned flags) {
    Test_Check(motech_cvar_register(vars, name, value, flags) != NULL, name);
}

static MoTechCvarRegistry *settings(void) {
    MoTechCvarRegistry *vars = motech_cvar_registry_create();
    Test_Check(vars != NULL, "a registry");
    static const char *const secrets[] = {"net_Token", "my_secret",  "rcon_PASS",
                                          "apikey",    "sv_key",     "auth_user",
                                          "cookie",    "Credential", "session_id"};
    for (size_t i = 0; i < sizeof secrets / sizeof *secrets; ++i)
        add(vars, secrets[i], "leak", MOTECH_CVAR_ARCHIVE);
    add(vars, "r_windowWidth", "1337", MOTECH_CVAR_ARCHIVE);
    add(vars, "g_blank", "", MOTECH_CVAR_ARCHIVE);
    add(vars, "in_numberKeys", "1", MOTECH_CVAR_ARCHIVE);
    add(vars, "r_runOnly", "leak", 0);
    return vars;
}

static void settings_dump(Run *run, const MoTechCvarRegistry *vars) {
    char whole[DUMP_MAX];
    memset(whole, run->poison, sizeof whole);
    const size_t length = Sys_CrashFormatCvars(vars, whole, sizeof whole);
    Test_Check(length == strlen(whole) && length > 0 && !strstr(whole, "leak"),
               "no secret is written");
    Digest_Text(run, whole);
    for (size_t capacity = 1; capacity <= length + 1; ++capacity) {
        char cut[DUMP_MAX];
        memset(cut, run->poison, sizeof cut);
        const size_t used = Sys_CrashFormatCvars(vars, cut, capacity);
        Test_Check(used < capacity && used == strlen(cut) && (!used || cut[used - 1] == '\n'),
                   "whole lines only");
        Test_Check(!memcmp(cut, whole, used) && (unsigned char)cut[capacity] == run->poison,
                   "within the capacity");
        Digest_Number(run, used);
    }
    char guard = (char)run->poison;
    Test_Check(!Sys_CrashFormatCvars(vars, NULL, 10) && !Sys_CrashFormatCvars(vars, &guard, 0) &&
                   (unsigned char)guard == run->poison,
               "no buffer, no write");
    Test_Check(!Sys_CrashFormatCvars(NULL, whole, sizeof whole) && !whole[0],
               "no registry, an empty text");
}

static const char *stage_name(void) {
    return "present";
}

/* The context lines of a pass. Each field keeps its last value, so the second pass writes new
 * values. */
static void context_lines(const Run *run, const MoTechCvarRegistry *vars) {
    static char long_value[TEXT_MAX + 1337];
    memset(long_value, run->first ? 'x' : 'y', sizeof long_value - 1);
    Sys_CrashSetActivity(long_value);
    long_value[sizeof long_value - 2] =
        'z'; /* Past the kept size: the same value to the adapter. */
    Sys_CrashSetActivity(long_value);
    Sys_CrashSetPeripherals(run->first ? "first\n\nsecond\n" : "third\nfourth");
    Sys_CrashRecordStep(NULL);
    Sys_CrashRecordStep("");
    const char *step = run->first ? "boot" : "results";
    Sys_CrashRecordStep(step);
    Sys_CrashRecordStep(step);
    Sys_CrashSetConfigExtra(run->first ? "pad=1" : "pad=2");
    Sys_CrashSetGraphics(NULL, "");
    Sys_CrashSetGraphics(run->first ? "wayland" : "x11", "llvmpipe");
    Sys_CrashRecordCvars(vars);
    Sys_CrashRecordCvars(NULL);
    Test_Check(!Sys_CrashInstall(NULL), "no config installs nothing");
    const Sys_CrashConfig no_folder = {.crash_dir = ""};
    Test_Check(!Sys_CrashInstall(&no_folder) && !Sys_CrashIsInstalled(),
               "no folder installs nothing");
}

/* The session context comes as notes. They go where the test captures stderr. */
static void show_note(const char *line) {
    (void)fprintf(stderr, "%s\n", line);
}

static void captured_context(Run *run, const MoTechCvarRegistry *vars) {
    static char captured[CAPTURE_MAX];
    FILE *file = tmpfile();
    Test_Check(file != NULL, "a capture file");
    Test_Flush(stderr);
    const int saved = dup(STDERR_FILENO);
    Test_Check(saved >= 0 && dup2(fileno(file), STDERR_FILENO) >= 0, "stderr is captured");
    Com_NoteTo(show_note);
    context_lines(run, vars);
    Test_Flush(stderr);
    Test_Check(dup2(saved, STDERR_FILENO) >= 0 && close(saved) == 0, "stderr is back");
    Test_Check(fseek(file, 0, SEEK_SET) == 0, "the capture rewinds");
    memset(captured, run->poison, sizeof captured);
    const size_t got = fread(captured, 1, sizeof captured - 1, file);
    captured[got] = '\0';
    Test_Check(fclose(file) == 0, "the capture closes");

    const char *activity = strstr(captured, "session: activity: ");
    Test_Check(activity && !strstr(activity + 1, "session: activity: "),
               "a long value is written once");
    Test_Check(!strstr(captured, "leak") && !strstr(captured, "session: step: \n"),
               "no secret and no empty field");
    if (run->first)
        Test_Check(strstr(captured, "session: peripherals:\n  first\n  second\n") != NULL,
                   "lines are a block");
    Digest_Number(run, got);
    Digest_Text(run, captured);
}

static void helper_and_watchdog(Run *run) {
    static const ShimmyGameDescriptor game = {0};
    const Sys_CrashConfig config = {.game = &game, .crash_dir = "crashes", .headless = true};
    char *argv[] = {"mw", "--portable", NULL};
    Digest_Number(run, (uint64_t)Sys_CrashHelperMain(2, argv, &config));
    Digest_Number(run, (uint64_t)Sys_CrashHelperMain(0, NULL, NULL));

    Sys_CrashProgress();
    Sys_CrashFrame();
    Sys_CrashSetStage(stage_name);
    for (size_t i = 0; i < RATE_COUNT; ++i) {
        Sys_CrashWatchHangs(test_rates[i], NULL);
        Sys_CrashProgress();
        Sys_CrashFrame();
        Sys_CrashFrame();
        Sys_CrashProgress();
    }
    Sys_CrashWatchHangs(0, NULL);
    Sys_CrashSetStage(NULL);
    Sys_CrashUninstall();
    Sys_CrashUninstall();
    Test_Check(!Sys_CrashIsInstalled(), "nothing is installed");
    Test_Check(access("crashes", F_OK) != 0, "a refused or unused capture makes no folder");

    Sys_CrashArmThread();
    Sys_CrashArmThread();
    stack_t stack;
    Test_Check(sigaltstack(NULL, &stack) == 0 &&
                   ((unsigned)stack.ss_flags & (unsigned)SS_DISABLE) == 0u && stack.ss_size > 0,
               "the thread has a signal stack");
}

void Scenario_Crash(Run *run) {
    MoTechCvarRegistry *vars = settings();
    settings_dump(run, vars);
    captured_context(run, vars);
    helper_and_watchdog(run);
    motech_cvar_registry_destroy(vars);
    SDL_Quit();
}
