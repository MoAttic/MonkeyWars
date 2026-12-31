/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "server/sv_console.h"

#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/**
 * Starts reading commands from a descriptor, which stays the caller's.
 *
 * @param console Receives the empty input.
 * @param fd The descriptor.
 */
void Sv_ConsoleOpen(Sv_Console *console, int fd) {
    *console = (Sv_Console){.fd = fd};
}

/**
 * Runs the line read so far and starts the next one.
 *
 * @param console The input.
 * @param run Runs a line.
 * @param user Passed to run.
 */
static void finish_line(Sv_Console *console, Sv_ConsoleRunFn run, void *user) {
    if (console->overlong) {
        (void)fprintf(stderr, "console: a command of %zu bytes or more was refused\n",
                      sizeof console->line);
    } else {
        if (console->length > 0 && console->line[console->length - 1] == '\r')
            --console->length;
        console->line[console->length] = '\0';
        if (console->length > 0)
            run(user, console->line);
    }
    console->length = 0;
    console->overlong = false;
}

/**
 * Adds bytes to the line and runs each line they complete.
 *
 * @param console The input.
 * @param bytes The bytes.
 * @param count Their number.
 * @param run Runs a line.
 * @param user Passed to run.
 */
static void take_bytes(Sv_Console *console, const char *bytes, size_t count, Sv_ConsoleRunFn run,
                       void *user) {
    for (size_t i = 0; i < count; ++i) {
        if (bytes[i] == '\n')
            finish_line(console, run, user);
        else if (console->length + 1 < sizeof console->line)
            console->line[console->length++] = bytes[i];
        else
            console->overlong = true;
    }
}

/**
 * Reads the bytes that wait and runs every whole line. The end of the input runs a last line that
 * has no line end. An empty line is skipped and an overlong one is refused on stderr.
 *
 * @param console The input.
 * @param run Runs a line.
 * @param user Passed to run.
 */
void Sv_ConsolePump(Sv_Console *console, Sv_ConsoleRunFn run, void *user) {
    if (console->fd < 0)
        return;
    struct pollfd ready = {.fd = console->fd, .events = POLLIN};
    if (poll(&ready, 1, 0) <= 0)
        return;
    char bytes[SV_CONSOLE_PUMP_BYTES];
    const ssize_t count = read(console->fd, bytes, sizeof bytes);
    if (count > 0) {
        take_bytes(console, bytes, (size_t)count, run, user);
        return;
    }
    const bool again = errno == EINTR || errno == EAGAIN;
    if (count < 0 && again)
        return;
    if (count < 0)
        (void)fprintf(stderr, "console: the command input ended: %s\n", strerror(errno));
    console->fd = -1;
    finish_line(console, run, user);
}
