/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The quit wake (docs/Quit.md). SIGTERM and SIGINT end the game the way closing its window does: the run unwinds and the
 * archived settings are saved. The signal handler sets a flag and writes one byte to a self pipe. Every wait the game
 * can sit in (the poll gate, a take's hold, pacing sleeps, and guest scheduler dispatch/clock reads) checks the pipe or
 * flag, so a signal wakes it at once with no timer or alarm backstop. The byte is never read back: the pipe stays
 * readable, so every later wait returns at once too. A second signal takes the default action and kills the process. */
#ifndef N64C_WAKE_H
#define N64C_WAKE_H
#ifdef __cplusplus
extern "C" {
#endif

/* Creates the pipe and takes SIGTERM and SIGINT. Returns 0, or -1 (no signals on this platform, or no pipe). */
int n64c_wake_install(void);
/* The pipe's read end for a wait to poll for POLLIN, or -1 when not installed (poll ignores a negative descriptor). */
int n64c_wake_fd(void);
/* 1 once a quit was asked, by a signal or by n64c_wake_request. */
int n64c_wake_requested(void);
/* The same as the signal, callable from a signal handler or from any thread. */
void n64c_wake_request(void);
/* Gives the signals back and closes the pipe and clears the request. For tests. */
void n64c_wake_reset(void);

#ifdef __cplusplus
}
#endif
#endif
