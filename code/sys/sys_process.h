/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Process level host services: the quit wake, interruptible sleeps, the stderr session log and debugger detection.
 */
#ifndef SYS_PROCESS_H
#define SYS_PROCESS_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Takes SIGTERM and SIGINT so they end the game the way closing its window does. A second signal kills the process.
 * @return 0 on success, or -1 when the platform has no signals or no pipe could be made.
 */
int Sys_WakeInstall(void);

/**
 * Gives the read end of the wake pipe for a wait to poll.
 * @return The descriptor, or -1 when no wake is installed.
 */
int Sys_WakeFd(void);

/**
 * Tests whether a quit was asked by a signal or by Sys_WakeRequest.
 * @return True once a quit was asked.
 */
bool Sys_WakeRequested(void);

/**
 * Asks for a quit. Safe from a signal handler and from any thread.
 */
void Sys_WakeRequest(void);

/**
 * Gives the signals back, closes the pipe and clears the request.
 */
void Sys_WakeReset(void);

/**
 * Gives the next slice of a wait that must stay able to end early.
 * @param now_ns The time now on the Sys_Nanoseconds clock.
 * @param deadline_ns The deadline on the same clock.
 * @return The nanoseconds left, at most 1 ms, or 0 once the deadline is reached.
 */
uint64_t Sys_SleepSlice(uint64_t now_ns, uint64_t deadline_ns);

/**
 * Sleeps until a monotonic deadline or until a quit is asked.
 * @param deadline_ns Deadline in nanoseconds on the Sys_Nanoseconds clock.
 */
void Sys_SleepUntil(uint64_t deadline_ns);

/**
 * Tees stderr into a session log file while it still reaches the original stderr.
 * At exit the log holds every line written so far, and no helper that still holds stderr delays the exit.
 * @param path Log file path. The parent folder must exist.
 */
void Sys_TeeStderr(const char *path);

/**
 * Writes one note (qcommon/com_note.h) into the session log of Sys_TeeStderr, and not to the original stderr. With no
 * log it does nothing.
 * @param line The note with no line end.
 */
void Sys_LogNote(const char *line);

/**
 * Tests whether a debugger holds the process.
 * @return True when a tracer is attached.
 */
bool Sys_Traced(void);

#ifdef __cplusplus
}
#endif

#endif
