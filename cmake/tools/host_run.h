/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The one way a host tool runs another program, so a unit test links its own in its place. */
#ifndef HOST_RUN_H
#define HOST_RUN_H
#include <stdbool.h>
#include <stdio.h>

/**
 * Runs a program found on the path and waits for it.
 *
 * @param arguments The program and its arguments, ended by NULL.
 * @param out Receives what it prints.
 * @param errors Receives its error output, or NULL to leave that where it is.
 * @return True when it ran and exited with 0.
 */
bool Host_Run(char *const arguments[], FILE *out, FILE *errors);

/**
 * Starts a program found on the path without waiting for it.
 *
 * @param arguments The program and its arguments, ended by NULL.
 * @param out Receives what it prints and its error output.
 * @return True when it started.
 */
bool Host_Start(char *const arguments[], FILE *out);

/**
 * Waits for one program that Host_Start started, whatever its exit status.
 *
 * @return True when one ended.
 */
bool Host_Wait(void);

/**
 * Starts a program that the caller waits for with Host_Reap or Host_ReapAny.
 *
 * @param arguments The program and its arguments, ended by NULL.
 * @param out Receives what it prints.
 * @param errors Receives its error output, or NULL to leave that where it is.
 * @return The process, or a negative number when it did not start.
 */
long Host_Spawn(char *const arguments[], FILE *out, FILE *errors);

/**
 * Waits for a program that Host_Spawn started.
 *
 * @return Its exit status, 128 and the signal that ended it, or a negative number when a signal
 * interrupted the wait.
 */
int Host_Reap(long process);

/**
 * Waits for whichever program that Host_Spawn started ends first.
 *
 * @param status Receives its exit status, or 128 and the signal that ended it.
 * @return The process, or a negative number when none ended.
 */
long Host_ReapAny(int *status);

/**
 * The processor time, user and system, of every program waited for so far, and of every child that
 * each of them waited for.
 *
 * @return The time in milliseconds, or a negative number when it cannot be read.
 */
long Host_ChildrenMs(void);

/** Asks a program that Host_Spawn started to end. */
void Host_Stop(long process);

/** Becomes the program named by the first argument, a path or a name on the path. Returns only when
 * that fails. */
void Host_Replace(char *const arguments[]);
#endif
