/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COM_THREADS_H
#define COM_THREADS_H
#include "qcommon/com_simloop.h"
#include "sys/sys_jobs.h"

/* The process's thread layout, chosen once from the threading cvars after the config loads. The entry starts it before
 * the game boots and shuts it down after the game ends. The subsystems read it as they start: the asset loaders take
 * the shared worker pool, the audio output asks whether to run its own OS thread, and the frame loop asks whether
 * present runs on its own thread. Start and shutdown run on the main thread while no subsystem runs, so the readers
 * need no lock. */

/* Applies the settings and starts the shared worker pool. False, with the pool absent and the settings kept, when the
 * OS gives no thread: the loaders then decode on the thread that asks. A second start is refused. */
bool Com_ThreadsStart(const Com_ThreadingSettings *settings);
/* Finishes every queued job, joins the workers and forgets the settings. Safe without a start. */
void Com_ThreadsShutdown(void);
/* The settings Com_ThreadsStart applied. Before it (a tool, a unit test, a run that never loaded the config) the
 * process runs on one thread: no workers, no render thread, no audio thread. */
Com_ThreadingSettings Com_ThreadsSettings(void);
/* The shared worker pool, NULL before the start or when it could not start. */
Sys_Jobs *Com_ThreadsJobs(void);
#endif
