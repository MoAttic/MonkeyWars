/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The engine profiler of Debug and RelWithDebInfo builds. It times every function of the game and the engine as a
 * nested call, so no code adds a log to find where the time goes. A run writes calls.txt, its spans and its metrics into a new
 * folder under <user dir>/profile. Android gives a closing app too little time to write one, so there adb turns a run on and off
 * with the switch of the plugin while the game plays (tools/android/phone.sh), and both calls are empty. They are empty without
 * MOTECH_PROFILE too, and a release then holds none of the profiler.
 */
#ifndef SYS_PROFILER_H
#define SYS_PROFILER_H

#include "motech/profiler.h"
#include "motech/status.h"

#if MOTECH_PROFILE && !defined(__ANDROID__)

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
