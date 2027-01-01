/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The engine profiler of Debug and RelWithDebInfo builds. It times every function of the game and the engine as a
 * nested call, so no code adds a log to find where the time goes. A run writes calls.txt, its spans and its metrics into a new
 * folder under <user dir>/profile, and on Android under profile in the app's folder of the shared storage, which adb reads. Without MOTECH_PROFILE both calls are empty, so a release holds none of the profiler.
 */
#ifndef SYS_PROFILER_H
#define SYS_PROFILER_H

#include "motech/profiler.h"
#include "motech/status.h"

#if MOTECH_PROFILE

/**
 * Starts the profiler and binds it to every profiler mark of the process.
 *
 * @param user_dir The user folder.
 * @param version The version of the build.
 * @return MOTECH_OK, or the status of the refused step with its name on stderr.
 */
[[nodiscard]] int Sys_ProfilerStart(const char *user_dir, const char *version);

/** Ends the run of Sys_ProfilerStart and writes its totals. A failure of the run is named on stderr. */
void Sys_ProfilerStop(void);

#else

[[nodiscard]] static inline int Sys_ProfilerStart(const char *user_dir, const char *version) {
    (void)user_dir;
    (void)version;
    return MOTECH_OK;
}

static inline void Sys_ProfilerStop(void) {}

#endif

#endif
