/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The crash adapter's own parts (sys_crash.c): redaction and capacity of the cvar dump, the once per change session
 * context lines, refused installs and the watchdog with a limit past what one wait can hold. */
#include "qcommon/com_note.h"
#include "sys/sys_crash.h"
#include "test_check.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <SDL3/SDL_atomic.h>
#include <SDL3/SDL_timer.h>

enum { CAPTURE_MAX = 65536, LONG_VALUE = 10000 };

/* The watchdog's clock, stepped by the test. Linked with --wrap=SDL_GetTicks. */
static SDL_AtomicInt fake_ticks = {1000};

Uint64 fake_ticks_ms(void) __asm__("__wrap_SDL_GetTicks");
Uint64 fake_ticks_ms(void) {
    return (Uint64)SDL_GetAtomicInt(&fake_ticks);
}

static void add(MoTechCvarRegistry *vars, const char *name, const char *value) {
    Test_Check(motech_cvar_register(vars, name, value, MOTECH_CVAR_ARCHIVE) != NULL, name);
}

static void secrets_are_redacted(void) {
    MoTechCvarRegistry *vars = motech_cvar_registry_create();
    Test_Check(vars != NULL, "a registry");
    add(vars, "r_windowWidth", "1337");
    add(vars, "rcon_pass", "leak_one");
    add(vars, "sv_key", "leak_two");
    add(vars, "API_KEY", "leak_three");
    add(vars, "in_numberKeys", "1");
    char out[512];
    const size_t length = Sys_CrashFormatCvars(vars, out, sizeof out);
    Test_Check(length == strlen(out) && length > 0, "the length is what was written");
    Test_Check(strstr(out, "leak_") == NULL, "no secret is written");
    Test_Check(strstr(out, "rcon_pass = <REDACTED>\n") != NULL, "a pass is redacted");
    Test_Check(strstr(out, "sv_key = <REDACTED>\n") != NULL, "a key is redacted");
    Test_Check(strstr(out, "in_numberKeys = 1\n") != NULL, "a keyboard setting is not a secret");

    char exact[512];
    Test_Check(Sys_CrashFormatCvars(vars, exact, length + 1) == length, "an exact capacity holds every line");
    const size_t cut = Sys_CrashFormatCvars(vars, exact, length);
    Test_Check(cut < length && cut == strlen(exact) && (cut == 0 || exact[cut - 1] == '\n'),
               "a short buffer ends on a whole line");
    Test_Check(Sys_CrashFormatCvars(vars, NULL, 10) == 0 && Sys_CrashFormatCvars(vars, out, 0) == 0, "no buffer");
    Test_Check(Sys_CrashFormatCvars(NULL, out, sizeof out) == 0 && out[0] == '\0', "no registry");
    motech_cvar_registry_destroy(vars);
}

static size_t count_of(const char *text, const char *needle) {
    size_t count = 0;
    for (const char *at = strstr(text, needle); at; at = strstr(at + 1, needle))
        ++count;
    return count;
}

/* The session context comes as notes. They go where the test captures stderr. */
static void show_note(const char *line) {
    (void)fprintf(stderr, "%s\n", line);
}

static void context_is_written_once_per_change(void) {
    static char long_value[LONG_VALUE + 1], captured[CAPTURE_MAX];
    memset(long_value, 'x', LONG_VALUE);
    FILE *file = tmpfile();
    Test_Check(file != NULL, "a capture file");
    const int saved = dup(STDERR_FILENO);
    Test_Check(saved >= 0 && dup2(fileno(file), STDERR_FILENO) >= 0, "stderr is captured");
    Com_NoteTo(show_note);
    Sys_CrashSetActivity(long_value);
    Sys_CrashSetActivity(long_value);
    Sys_CrashSetPeripherals("first\n\nsecond\n");
    Sys_CrashRecordStep(NULL);
    Sys_CrashRecordStep("");
    Sys_CrashSetGraphics(NULL, "");
    Test_Check(dup2(saved, STDERR_FILENO) >= 0, "stderr is back");
    (void)close(saved);
    Test_Check(fseek(file, 0, SEEK_SET) == 0, "the capture rewinds");
    captured[fread(captured, 1, sizeof captured - 1, file)] = '\0';
    Test_Check(fclose(file) == 0, "the capture closes");
    Test_Check(count_of(captured, "session: activity: ") == 1, "a long value is written once");
    Test_Check(strstr(captured, "session: peripherals:\n  first\n  second\n") != NULL, "lines are an indented block");
    Test_Check(strstr(captured, "session: step:") == NULL, "no value writes nothing");
    Test_Check(strstr(captured, "session: graphics: SDL=(none) GPU=(unknown)\n") != NULL, "no names are named");
}

static void refusals_and_watchdog(void) {
    Test_Check(Sys_CrashHelperMain(0, NULL, NULL) == -1, "no config is no helper run");
    Test_Check(!Sys_CrashInstall(NULL), "no config installs nothing");
    const Sys_CrashConfig empty = {.crash_dir = ""};
    Test_Check(!Sys_CrashInstall(&empty), "no game installs nothing");
    Test_Check(!Sys_CrashIsInstalled(), "nothing is installed");
    Sys_CrashUninstall();

    Sys_CrashProgress();
    Sys_CrashFrame();
    Sys_CrashWatchHangs(UINT_MAX, NULL);
    Sys_CrashProgress();
    Sys_CrashFrame();
    (void)SDL_AddAtomicInt(&fake_ticks, 2);
    Sys_CrashProgress();
    Sys_CrashFrame();
    Sys_CrashWatchHangs(0, NULL);
    Sys_CrashArmThread();
    Sys_CrashArmThread();
}

int main(void) {
    secrets_are_redacted();
    context_is_written_once_per_change();
    refusals_and_watchdog();
    return 0;
}
