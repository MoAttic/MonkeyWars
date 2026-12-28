/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The command lines an operator types or pipes into the dedicated server. A pump reads what
 * waits on a descriptor and never blocks, so a silent or closed input costs no tick.
 */
#ifndef SV_CONSOLE_H
#define SV_CONSOLE_H

#include <stdbool.h>
#include <stddef.h>

#include "motech/console.h"

/** Most bytes one pump reads, so a flood of commands never holds back the ticks. */
enum { SV_CONSOLE_PUMP_BYTES = 4096 };

/** One command input. */
typedef struct Sv_Console {
    int fd;        /* the descriptor, -1 once it ended */
    size_t length; /* bytes of the line so far */
    bool overlong; /* the line is longer than the console takes and is dropped to its end */
    char line[MOTECH_CONSOLE_LINE_MAX];
} Sv_Console;

/** Runs one whole line, without its line end. */
typedef void (*Sv_ConsoleRunFn)(void *user, const char *line);

/**
 * Starts reading commands from a descriptor, which stays the caller's.
 *
 * @param console Receives the empty input.
 * @param fd The descriptor.
 */
void Sv_ConsoleOpen(Sv_Console *console, int fd);

/**
 * Reads the bytes that wait and runs every whole line. The end of the input runs a last line that
 * has no line end. An empty line is skipped and an overlong one is refused on stderr.
 *
 * @param console The input.
 * @param run Runs a line.
 * @param user Passed to run.
 */
void Sv_ConsolePump(Sv_Console *console, Sv_ConsoleRunFn run, void *user);

#endif
