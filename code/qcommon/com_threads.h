/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The process thread layout: the shared worker pool and the present thread setting, read once from the cvars.
 */
#ifndef COM_THREADS_H
#define COM_THREADS_H

#include <stdbool.h>

#include "motech/cvar.h"
#include "sys/sys_jobs.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The threading cvars as one start reads them. */
typedef struct Com_ThreadingSettings {
    int worker_threads; /* com_workerThreads: SYS_JOBS_AUTO, 0 or a count */
    bool smp;           /* r_smp: present on its own thread */
} Com_ThreadingSettings;

/**
 * Reads com_workerThreads and r_smp from the registry. Both are registered by Sys_CvarsRegister, so a missing one is a
 * startup defect and is refused.
 * @param cvars Registry that holds the cvars.
 * @param settings Receives the settings.
 * @return True when both cvars are registered.
 */
[[nodiscard]] bool Com_ThreadingSettingsRead(const MoTechCvarRegistry *cvars, Com_ThreadingSettings *settings);

/**
 * Applies the settings and starts the shared worker pool. The entry starts it before the game boots and shuts it down
 * after the game ends, on the main thread while no subsystem runs, so readers need no lock.
 * @param settings The settings the cvars hold.
 * @return False when already started, when settings is nullptr, or when the OS gave no thread for the pool.
 */
[[nodiscard]] bool Com_ThreadsStart(const Com_ThreadingSettings *settings);

/**
 * Switches the running worker pool to new settings live. The new pool starts first, so a refusal leaves the old pool and
 * its settings in force. The old pool finishes every job it holds before it joins. A holder of Com_ThreadsJobs takes the
 * pool again after the switch.
 * @param settings The settings to apply.
 * @return False when the pool was never started, when settings is nullptr, or when the OS gave no thread.
 */
[[nodiscard]] bool Com_ThreadsReconfigure(const Com_ThreadingSettings *settings);

/**
 * Finishes every queued job, joins the workers and forgets the settings. Safe without a start.
 */
void Com_ThreadsShutdown(void);

/**
 * Reads the applied threading settings.
 * @return What Com_ThreadsStart applied, or one thread with no present thread before it.
 */
Com_ThreadingSettings Com_ThreadsSettings(void);

/**
 * Gives the shared worker pool.
 * @return The pool, or nullptr before the start or when it could not start.
 */
Sys_Jobs *Com_ThreadsJobs(void);

#ifdef __cplusplus
}
#endif

#endif
