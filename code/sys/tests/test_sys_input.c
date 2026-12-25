/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The headless input pump of sys_input.c and its console line reader over a pipe on standard input. */
#include "sys/sys_local.h"
#include "test_check.h"

#include <string.h>
#include <unistd.h>

static int hook_calls;
static int console_in;

static void count_event(void *context, const SDL_Event *event) {
    (void)context;
    (void)event;
    ++hook_calls;
}

static void send_bytes(const char *text) {
    const size_t length = strlen(text);
    Test_Check(write(console_in, text, length) == (ssize_t)length, "the console bytes are sent");
}

/* One poll takes a bounded number of bytes, so a long input needs more than one. */
static bool next_line(char *line, size_t capacity) {
    for (int i = 0; i < 8; ++i)
        if (Sys_ConsolePoll(line, capacity))
            return true;
    return false;
}

static void headless_pump(void) {
    Sys_Input input;
    memset(&input, 0x5a, sizeof input);
    Sys_SetEventHook(count_event, NULL);
    Test_Check(!Sys_PollInput(NULL), "no output is refused");
    Test_Check(Sys_PollInput(&input) && !input.quit && input.mouse_x == 0.0f && !input.keys[0] && hook_calls == 0,
               "a headless poll answers an empty frame");
    Sys_SetEventHook(NULL, NULL);
    Sys_ControllerDevices devices;
    Test_Check(!Sys_DiscoverControllers(NULL), "no device output is refused");
    Test_Check(Sys_DiscoverControllers(&devices) && !devices.connected[0], "a headless run has no controller");
    Test_Check(Sys_SetMouseCapture(true) && Sys_SetMouseCapture(false), "a headless capture is taken");
}

static void console_lines(void) {
    int fds[2];
    Test_Check(pipe(fds) == 0 && dup2(fds[0], STDIN_FILENO) >= 0, "standard input is a pipe");
    console_in = fds[1];
    char line[512] = "stale";
    Test_Check(!Sys_ConsolePoll(line, sizeof line), "an empty pipe has no line");

    send_bytes("hello\r\n");
    Test_Check(!Sys_ConsolePoll(NULL, sizeof line) && !Sys_ConsolePoll(line, 0), "no buffer reads nothing");
    Test_Check(next_line(line, sizeof line) && !strcmp(line, "hello"), "a line without its ending");

    send_bytes("ab");
    Test_Check(!Sys_ConsolePoll(line, sizeof line), "half a line waits");
    send_bytes("cd\n\n");
    Test_Check(next_line(line, sizeof line) && !strcmp(line, "abcd"), "the halves join");
    Test_Check(next_line(line, sizeof line) && !line[0], "an empty line");

    char flood[301];
    memset(flood, 'z', sizeof flood - 1);
    flood[sizeof flood - 1] = '\0';
    send_bytes(flood);
    send_bytes("\nafter\n");
    Test_Check(next_line(line, sizeof line) && !strcmp(line, "after"), "a line past the buffer is dropped whole");

    char four[4];
    send_bytes("abcd\nxyz\n");
    Test_Check(next_line(four, sizeof four) && !strcmp(four, "xyz"), "a line past the caller's buffer is dropped");

    Test_Check(close(console_in) == 0, "the console closes");
    Test_Check(!Sys_ConsolePoll(line, sizeof line), "a closed console has no line");
}

int main(void) {
    sys_headless = true;
    headless_pump();
    console_lines();
    return 0;
}
