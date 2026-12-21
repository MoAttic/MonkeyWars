/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_threads.h"
#include "sys/sys_thread.h"
#include <stdio.h>

static struct {
    bool started;
    Com_ThreadingSettings settings;
    Sys_Jobs *jobs;
} threads;

/**
 * Applies the threading settings and starts the shared worker pool.
 *
 * @param settings The settings the cvars hold.
 * @return False when already started, when settings is NULL, or when the OS gave no thread for the pool.
 */
bool Com_ThreadsStart(const Com_ThreadingSettings *settings) {
    if (threads.started || !settings)
        return false;
    threads.started = true;
    threads.settings = *settings;
    const unsigned cpus = Sys_CpuCount();
    const unsigned workers = Sys_JobsResolveWorkers(settings->worker_threads, cpus);
    threads.jobs = Sys_JobsCreate(workers, SYS_JOBS_DEFAULT_CAPACITY);
    fprintf(stderr, "threads: %u workers on %u processors, r_smp %d, s_threaded %d%s\n", workers, cpus,
            settings->smp ? 1 : 0, settings->audio_threaded ? 1 : 0, threads.jobs ? "" : ", pool refused");
    return threads.jobs != NULL;
}

/**
 * Stops the shared worker pool and forgets the settings.
 */
void Com_ThreadsShutdown(void) {
    Sys_JobsDestroy(threads.jobs);
    threads.jobs = NULL;
    threads.started = false;
}

/**
 * Reads the applied threading settings.
 *
 * @return What Com_ThreadsStart applied, or the one thread layout before it.
 */
Com_ThreadingSettings Com_ThreadsSettings(void) {
    return threads.started ? threads.settings : (Com_ThreadingSettings){0, false, false};
}

/**
 * Gives the shared worker pool.
 *
 * @return The pool, NULL before the start or when it could not start.
 */
Sys_Jobs *Com_ThreadsJobs(void) {
    return threads.jobs;
}
