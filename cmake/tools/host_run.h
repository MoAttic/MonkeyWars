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
#endif
