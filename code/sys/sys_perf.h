/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The performance log: one line a second on stderr while com_perfLog is 1. Each line
 * carries the pictures shown, their frame times, what the renderer was asked to draw per picture
 * and the memory the process holds, so a run on any host can be compared with another without a
 * profiler.
 */
#ifndef SYS_PERF_H
#define SYS_PERF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** What the renderer was asked to draw for one picture. */
typedef struct SysPerfPicture {
    size_t passes;   /* passes in the command list */
    size_t batches;  /* draw calls the passes hold */
    size_t vertices; /* vertices the passes point at */
    size_t indices;  /* indices the passes point at */
} SysPerfPicture;

/**
 * Starts or stops the log. Starting resets every counter.
 * @param enabled True to log, false to stop and drop what was counted.
 */
void Sys_PerfSet(bool enabled);

/**
 * Tells whether the log is on.
 * @return True after Sys_PerfSet(true).
 */
bool Sys_PerfEnabled(void);

/**
 * Counts what one picture asked of the renderer. Safe from the frame thread only.
 * @param picture The picture's passes and sizes.
 */
void Sys_PerfNotePicture(const SysPerfPicture *picture);

/**
 * Closes one iteration of the frame loop and prints the line of the second when one has passed.
 * @param now_ns The time on the Sys_Nanoseconds clock at the end of the iteration.
 */
void Sys_PerfFrame(uint64_t now_ns);

/**
 * Reads the memory lines of a /proc/self/status text.
 * @param status Text of the status file.
 * @param rss_kib Receives VmRSS in KiB.
 * @param peak_kib Receives VmHWM in KiB.
 * @return True when both lines were there.
 */
bool Sys_PerfParseStatus(const char *status, unsigned long long *rss_kib,
                         unsigned long long *peak_kib);

#ifdef __cplusplus
}
#endif

#endif
