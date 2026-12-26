/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_threads.h"

#include <stdio.h>

#include "sys/sys_cvars.h"
#include "sys/sys_thread.h"

static struct {
    bool started;
    Com_ThreadingSettings settings;
    Sys_Jobs *jobs;
} threads;

/**
 * Reads the threading cvars.
 *
 * @param cvars Registry that holds the cvars.
 * @param settings Receives the settings.
 * @return True when both cvars are registered.
 */
bool Com_ThreadingSettingsRead(const MoTechCvarRegistry *cvars, Com_ThreadingSettings *settings) {
    int workers, smp;
    if (Sys_CvarInt(cvars, SYS_CVAR_WORKER_THREADS, &workers) || Sys_CvarInt(cvars, SYS_CVAR_SMP, &smp))
        return false;
    *settings = (Com_ThreadingSettings){.worker_threads = workers, .smp = smp != 0};
    return true;
}

/**
 * Applies the threading settings and starts the shared worker pool.
 *
 * @param settings The settings the cvars hold.
 * @return False when already started, when settings is nullptr, or when the OS gave no thread for the pool.
 */
bool Com_ThreadsStart(const Com_ThreadingSettings *settings) {
    if (threads.started || !settings)
        return false;
    threads.started = true;
    threads.settings = *settings;
    const unsigned cpus = Sys_CpuCount();
    const unsigned workers = Sys_JobsResolveWorkers(settings->worker_threads, cpus);
    threads.jobs = Sys_JobsCreate(workers, SYS_JOBS_DEFAULT_CAPACITY);
    const int enabled = settings->smp ? 1 : 0;
    (void)fprintf(stderr, "threads: %u workers on %u processors, r_smp %d%s\n", workers, cpus, enabled,
                  threads.jobs ? "" : ", pool refused");
    return threads.jobs != nullptr;
}

/**
 * Switches the shared worker pool to new settings. The new pool starts first, so a refused start leaves the old pool and
 * its settings in force. The old pool then finishes every job it holds and joins its workers. The caller drains its own
 * in flight work first and takes the new pool from Com_ThreadsJobs afterwards.
 *
 * @param settings The settings to apply.
 * @return False when the pool was never started, when settings is nullptr, or when the OS gave no thread.
 */
bool Com_ThreadsReconfigure(const Com_ThreadingSettings *settings) {
    if (!threads.started || !settings)
        return false;
    if (settings->worker_threads == threads.settings.worker_threads && threads.jobs) {
        threads.settings = *settings; /* the same pool size: only the render thread setting moved */
        return true;
    }
    const unsigned cpus = Sys_CpuCount();
    const unsigned workers = Sys_JobsResolveWorkers(settings->worker_threads, cpus);
    Sys_Jobs *next = Sys_JobsCreate(workers, SYS_JOBS_DEFAULT_CAPACITY);
    if (!next) {
        (void)fprintf(stderr, "threads: the %u worker pool was refused, the old pool stays\n", workers);
        return false;
    }
    Sys_Jobs *old = threads.jobs;
    threads.jobs = next;
    threads.settings = *settings;
    Sys_JobsDestroy(old);
    (void)fprintf(stderr, "threads: %u workers on %u processors, r_smp %d, switched live\n", workers, cpus,
                  settings->smp ? 1 : 0);
    return true;
}

/**
 * Stops the shared worker pool and forgets the settings.
 */
void Com_ThreadsShutdown(void) {
    Sys_JobsDestroy(threads.jobs);
    threads.jobs = nullptr;
    threads.started = false;
}

/**
 * Reads the applied threading settings.
 *
 * @return What Com_ThreadsStart applied, or one thread with no present thread before it.
 */
Com_ThreadingSettings Com_ThreadsSettings(void) {
    return threads.started ? threads.settings : (Com_ThreadingSettings){0, false};
}

/**
 * Gives the shared worker pool.
 *
 * @return The pool, nullptr before the start or when it could not start.
 */
Sys_Jobs *Com_ThreadsJobs(void) {
    return threads.jobs;
}
