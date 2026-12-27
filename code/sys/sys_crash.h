/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_CRASH_H
#define SYS_CRASH_H
/* The port's adapter onto Shimmy's shared crash reporter (shimmy/crash.h). Shimmy captures a crash with
 * async-signal-safe calls only, keeps the record pending, bundles it with the session log's tail and shows the one
 * report dialog every Shimmy game shares. The port adds what Shimmy does not own: the session context written to the
 * session log, which each bundle carries as log-tail.txt, and the hang watchdog, which ends a stalled frame loop with
 * SIGABRT so Shimmy captures it like any crash. */

#include "motech/cvar.h"
#include "shimmy/crash.h"
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    const ShimmyGameDescriptor *game; /* title, version, accent and issue page brand the report */
    const char *build_commit;         /* optional build commit or version string recorded in crash reports */
    const char *crash_dir;            /* ShimmyPaths.crash_dir, or the Android app's ShimmyCrash.crashDir */
    const char *log_path;             /* the session log: its tail goes into each bundle */
    bool headless;                    /* the caller's explicit flags only: no dialog, the folder on stderr */
    /* The desktop shows the last run's report at install. Android shows it in ShimmyCrashReportActivity instead. */
    bool show_pending;
    /* Shimmy's helper copy of the binary shows this run's report the moment the game ends. The helper finds the crash
     * folder from the install mode alone, so a run with --user-dir takes none. A headless run never starts one. */
    bool helper;
} Sys_CrashConfig;

/* Shows the last run's report (desktop), then captures this run. False with the cause on stderr when the capture could
 * not be installed. */
bool Sys_CrashInstall(const Sys_CrashConfig *config);
/* Restores the previous handlers and stops the hang watchdog. Safe when nothing is installed. */
void Sys_CrashUninstall(void);
bool Sys_CrashIsInstalled(void);
/* Runs Shimmy's helper when argv names it and answers its exit code, else -1 at once. Call first in main. */
int Sys_CrashHelperMain(int argc, char **argv, const Sys_CrashConfig *config);
/* True when SDL_VIDEODRIVER is offscreen. */
bool Sys_VideoDriverOffscreen(void);
/* Headless is SDL_VIDEODRIVER=offscreen, or on Unix no DISPLAY and no WAYLAND_DISPLAY. No dialog opens then. */
bool Sys_CrashDetectHeadless(void);

/* Ends a start that cannot go on: writes the error state, the full file path and the error text to the session log, then
 * aborts, which Shimmy's capture turns into its crash report with that log's tail. */
[[noreturn]] void Sys_CrashFatal(const char *state, const char *path, const char *error);

/* Gives the calling thread an alternate signal stack, so a stack overflow on it still reaches the capture. */
void Sys_CrashArmThread(void);
/* The hang watchdog: a hang is no Sys_CrashFrame for `seconds` after the last one. The deadline starts at the first
 * frame. 0 stops it. `traced` answers nonzero while a debugger holds the process, which is then no hang. */
void Sys_CrashWatchHangs(unsigned seconds, bool (*traced)(void));
/* Names what the frame loop was inside when a hang aborts it: `stage` answers a short text, or NULL for none. */
void Sys_CrashSetStage(const char *(*stage)(void));
/* One frame of the frame loop completed, held or played. The calling thread is the one a hang aborts. */
void Sys_CrashFrame(void);
/* Work inside a frame finished (a draw call returned), so a frame that takes long is slow, not hung: the deadline moves
 * as a frame does. It starts nothing: before the first frame it does nothing. Cheap enough for every draw. */
void Sys_CrashProgress(void);

/* The session context, written to stderr (the session log) as "crash: <field>: <value>" lines. A repeat of the last
 * value writes nothing. */
void Sys_CrashSetGraphics(const char *sdl_driver, const char *gpu_renderer);
void Sys_CrashSetActivity(const char *activity);
void Sys_CrashRecordStep(const char *step);
void Sys_CrashSetPeripherals(const char *peripherals);
void Sys_CrashSetConfigExtra(const char *extra);
/* The archived settings, secrets redacted (Sys_CrashFormatCvars). */
void Sys_CrashRecordCvars(const MoTechCvarRegistry *vars);
/* Writes "name = value" lines of the archived cvars; a name holding a secret word (pass, token, secret, apikey, _key,
 * auth, cookie, credential, session) reads <REDACTED>. Answers the length written. */
size_t Sys_CrashFormatCvars(const MoTechCvarRegistry *vars, char *output, size_t capacity);

#endif /* SYS_CRASH_H */
