/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "simloop_scene.h"
#include "audio/s_thread.h"
#include "qcommon/com_settings.h"
#include "qcommon/com_threads.h"
#include "sys/sys_jobs.h"
#include "sys/sys_public.h"
#include "../test_check.h"
#include <stdlib.h>
#include <string.h>

/* The settings table prints through Com_Print, so the platform I/O under it is stubbed. */
void Sys_Log(const char *message) { (void)message; }
void Sys_Free(void *memory) { free(memory); }
void *Sys_LoadFile(const char *path, size_t maximum, size_t *size) {
    (void)path;
    (void)maximum;
    *size = 0;
    return NULL;
}
bool Sys_ReadFile(const char *path, void *buffer, size_t capacity, size_t *size) {
    (void)path;
    (void)buffer;
    (void)capacity;
    *size = 0;
    return false;
}
bool Sys_WriteFile(const char *path, const void *buffer, size_t size) {
    (void)path;
    (void)buffer;
    (void)size;
    return false;
}

/* The threading cvars, then the coordinator on a fake clock: inline present sees the frame it just built, whole ticks
 * only, a refused build publishes nothing, a stall drops time and not ticks, and a short smp run hands its frames to
 * the present thread and drains on stop. */

static void check_cvars(void) {
    static Com_Cvars vars;
    memset(&vars, 0, sizeof vars);
    Test_Check(Com_CvarRegister(&vars, R_CVAR_SMP, "banana", COM_CVAR_ARCHIVE) != NULL, "a damaged config value");
    Test_Check(Com_ThreadingRegisterCvars(&vars), "register");
    Test_Check(Com_ThreadingRegisterCvars(&vars), "registering again is harmless");
    /* The settings console lists exactly these three as the system threading settings. */
    const char *const listed[] = {SYS_CVAR_WORKER_THREADS, R_CVAR_SMP, S_CVAR_THREADED};
    for (size_t i = 0; i < sizeof listed / sizeof *listed; ++i)
        Test_Check(Com_SettingFind(listed[i]) && Com_CvarFind(&vars, listed[i]), "the settings table names a registered variable");
    Com_ThreadingSettings settings = Com_ThreadingSettingsRead(&vars);
    Test_Check(settings.worker_threads == SYS_JOBS_AUTO && !settings.smp && settings.audio_threaded,
               "defaults, and the damaged value reset");
    Test_Check(!Com_CvarSet(&vars, R_CVAR_SMP, "2") && !Com_CvarSet(&vars, S_CVAR_THREADED, "yes"),
               "switches take 0 or 1");
    Test_Check(!Com_CvarSet(&vars, SYS_CVAR_WORKER_THREADS, "17") &&
                   !Com_CvarSet(&vars, SYS_CVAR_WORKER_THREADS, "-2") &&
                   !Com_CvarSet(&vars, SYS_CVAR_WORKER_THREADS, "four"),
               "worker counts stay in range");
    Test_Check(Com_CvarSet(&vars, SYS_CVAR_WORKER_THREADS, "4") && Com_CvarSet(&vars, R_CVAR_SMP, "1") &&
                   Com_CvarSet(&vars, S_CVAR_THREADED, "0"),
               "valid values set");
    settings = Com_ThreadingSettingsRead(&vars);
    Test_Check(settings.worker_threads == 4 && settings.smp && !settings.audio_threaded, "values read back");
    Test_Check(Com_CvarSet(&vars, SYS_CVAR_WORKER_THREADS, "0") &&
                   Com_ThreadingSettingsRead(&vars).worker_threads == 0,
               "0 is the inline pool");
    static Com_Cvars empty;
    settings = Com_ThreadingSettingsRead(&empty);
    Test_Check(settings.worker_threads == SYS_JOBS_AUTO && !settings.smp && settings.audio_threaded,
               "missing cvars read as defaults");
}

static void check_inline(void) {
    SceneGame game;
    memset(&game, 0, sizeof game);
    uint64_t now = 1000;
    const SceneState initial = {0, COM_HASH_START};
    Com_SimLoopConfig config = Scene_Config(&game, &now, &initial, false, R_FRAMEQUEUE_MAILBOX);
    Com_SimLoopConfig bad = config;
    bad.build = NULL;
    Test_Check(Com_SimLoopStart(&bad) == NULL, "a builder is needed");
    bad = config;
    bad.queue_depth = 5;
    Test_Check(Com_SimLoopStart(&bad) == NULL, "a bad depth is refused");
    bad = config;
    bad.sim.budget = 0;
    Test_Check(Com_SimLoopStart(&bad) == NULL, "a simulation Com_SimInit refuses is refused");

    Com_SimLoop *loop = Com_SimLoopStart(&config);
    Test_Check(loop && !Com_SimLoopIsSmp(loop), "inline loop");
    Com_SimLoopFrame frame = Com_SimLoopRunFrame(loop);
    Test_Check(frame.steps == 0 && frame.published && game.presented == 1 && game.last_tick == 0,
               "the first frame runs no tick and presents the initial state");
    for (int i = 0; i < 120; ++i) {
        now += 16666667;
        frame = Com_SimLoopRunFrame(loop);
        Test_Check(frame.published && game.last_tick == frame.tick, "inline present sees the frame it built");
        Test_Check(frame.alpha >= 0 && frame.alpha < 1, "alpha is a fraction");
    }
    Test_Check(Com_SimLoopSim(loop)->tick == 120 && game.presented == 121 && game.wrong == 0,
               "two seconds of frames run 120 whole ticks");
    const SceneState *state = Com_SimLoopSim(loop)->current;
    Test_Check(state->counter == Scene_CounterAt(120), "the state follows the closed form");

    game.refuse_build = true;
    now += 16666667;
    frame = Com_SimLoopRunFrame(loop);
    Test_Check(!frame.published && frame.steps == 1 && game.presented == 121, "a refused build publishes nothing");
    game.refuse_build = false;

    now += 1000000000;
    frame = Com_SimLoopRunFrame(loop);
    Test_Check(frame.steps == 8 && frame.dropped_ns > 0, "a stall runs the budget and drops the rest of the time");
    now -= 5;
    frame = Com_SimLoopRunFrame(loop);
    Test_Check(frame.steps == 0, "a clock that goes back runs nothing");
    const Com_SimLoopStats stats = Com_SimLoopGetStats(loop);
    Test_Check(stats.frames == 124 && stats.ticks == 129 && stats.queue.published == 123 &&
                   stats.queue.presented == 123 && stats.queue.dropped == 0,
               "inline counters");
    Test_Check(Com_SimLoopStop(loop).frames == 124, "stop answers the final counters");
    Test_Check(Com_SimLoopStop(NULL).frames == 0, "stopping NULL answers zeroes");
}

static void check_smp(void) {
    SceneGame game;
    memset(&game, 0, sizeof game);
    uint64_t now = 0;
    const SceneState initial = {0, COM_HASH_START};
    const Com_SimLoopConfig config = Scene_Config(&game, &now, &initial, true, R_FRAMEQUEUE_FIFO);
    Com_SimLoop *loop = Com_SimLoopStart(&config);
    Test_Check(loop && Com_SimLoopIsSmp(loop), "smp loop");
    for (int i = 0; i < 30; ++i) {
        now += 16666667;
        (void)Com_SimLoopRunFrame(loop);
    }
    const Com_SimLoopStats stats = Com_SimLoopStop(loop);
    Test_Check(stats.queue.published == 30 && stats.queue.presented == 30, "every frame published and presented");
    Test_Check(game.presented == 30 && game.wrong == 0 && game.backwards == 0,
               "fifo smp presents every frame intact and in order, draining on stop");
}

static void check_threads(void) {
    Com_ThreadingSettings settings = Com_ThreadsSettings();
    Test_Check(Com_ThreadsJobs() == NULL && settings.worker_threads == 0 && !settings.smp && !settings.audio_threaded,
               "before the start: no pool and one thread");
    Test_Check(!Com_ThreadsStart(NULL), "a start needs settings");
    const Com_ThreadingSettings chosen = {2, true, false};
    Test_Check(Com_ThreadsStart(&chosen) && Com_ThreadsJobs() && Sys_JobsWorkers(Com_ThreadsJobs()) == 2,
               "the start sizes the shared pool from com_workerThreads");
    settings = Com_ThreadsSettings();
    Test_Check(settings.worker_threads == 2 && settings.smp && !settings.audio_threaded, "the applied settings read back");
    Test_Check(!Com_ThreadsStart(&chosen), "a second start is refused");
    Com_ThreadsShutdown();
    Test_Check(Com_ThreadsJobs() == NULL && !Com_ThreadsSettings().smp, "shutdown forgets the layout");
    const Com_ThreadingSettings inline_pool = {0, false, true};
    Test_Check(Com_ThreadsStart(&inline_pool) && Sys_JobsWorkers(Com_ThreadsJobs()) == 0,
               "com_workerThreads 0 starts the pool without threads");
    Com_ThreadsShutdown();
    Com_ThreadsShutdown();
}

int main(void) {
    check_threads();
    check_cvars();
    check_inline();
    check_smp();
    return 0;
}
