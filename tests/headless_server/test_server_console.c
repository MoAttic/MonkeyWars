/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The command input of the dedicated server over a pipe: a line may arrive in pieces,
 * several may arrive at once, an overlong one is refused whole, the end of the input runs the last
 * line and a silent input never blocks.
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "server/sv_console.h"
#include "test_check.h"

/** The lines that ran, each ended by a bar. */
static char ran[2048];

/**
 * Records a line.
 * @param user Unused.
 * @param line The line.
 */
static void record(void *user, const char *line) {
    (void)user;
    const size_t used = strlen(ran), room = sizeof ran - used;
    const int length = snprintf(ran + used, room, "%s|", line);
    Test_Check(length > 0 && (size_t)length < room, "the record has room");
}

/**
 * Writes text into the pipe.
 * @param fd The write end.
 * @param text The text.
 */
static void type(int fd, const char *text) {
    const size_t size = strlen(text);
    Test_Check(write(fd, text, size) == (ssize_t)size, "the pipe takes the text");
}

/**
 * Checks the lines that ran since the last look.
 * @param expected The lines, each ended by a bar.
 * @param what What the check proves.
 */
static void expect(const char *expected, const char *what) {
    Test_Check(strcmp(ran, expected) == 0, what);
    ran[0] = '\0';
}

/**
 * Runs the checks.
 * @return 0 when all pass.
 */
int main(void) {
    int ends[2];
    Test_Check(pipe(ends) == 0, "a pipe opens");
    Sv_Console console;
    Sv_ConsoleOpen(&console, ends[0]);

    Sv_ConsolePump(&console, record, nullptr);
    expect("", "a silent input runs nothing and does not block");

    type(ends[1], "sta");
    Sv_ConsolePump(&console, record, nullptr);
    expect("", "half a line does not run");
    type(ends[1], "tus\nmap 3\r\n\n\nqu");
    Sv_ConsolePump(&console, record, nullptr);
    expect("status|map 3|", "the pieces join, a carriage return goes and an empty line is skipped");

    type(ends[1], "it\n");
    char flood[MOTECH_CONSOLE_LINE_MAX + 8];
    memset(flood, 'x', sizeof flood - 1);
    flood[sizeof flood - 1] = '\0';
    type(ends[1], flood);
    type(ends[1], "\nhelp\n");
    Sv_ConsolePump(&console, record, nullptr);
    expect("quit|help|", "an overlong line is dropped whole and the next one runs");

    char longest[MOTECH_CONSOLE_LINE_MAX];
    memset(longest, 'y', sizeof longest - 1);
    longest[sizeof longest - 1] = '\0';
    type(ends[1], longest);
    type(ends[1], "\n");
    Sv_ConsolePump(&console, record, nullptr);
    Test_Check(strlen(ran) == sizeof longest && strncmp(ran, longest, sizeof longest - 1) == 0,
               "the longest line the console takes runs");
    ran[0] = '\0';

    type(ends[1], "last");
    Test_Check(close(ends[1]) == 0, "the input ends");
    Sv_ConsolePump(&console, record, nullptr);
    Sv_ConsolePump(&console, record, nullptr);
    expect("last|", "the end of the input runs the line it cut");
    Test_Check(console.fd == -1, "an ended input is not polled again");
    Sv_ConsolePump(&console, record, nullptr);
    expect("", "an ended input runs nothing");
    Test_Check(close(ends[0]) == 0, "the descriptor stays the caller's");
    return 0;
}
