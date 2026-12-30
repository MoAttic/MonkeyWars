/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "server/sv_quit.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdatomic.h>
#include <unistd.h>

#include "sys/sys_frame.h"

static atomic_bool asked;
static atomic_int wake_end = -1;
static int wait_end = -1;

/**
 * Asks the loop to end before its next tick. Safe in a signal handler and on any thread. The pipe
 * never blocks: when it is full, a byte that wakes the wait is in it already.
 */
void Sys_FrameRequestQuit(void) {
    const int saved = errno;
    atomic_store(&asked, true);
    const int fd = atomic_load(&wake_end);
    if (fd >= 0)
        while (write(fd, "q", 1) < 0 && errno == EINTR) {
        }
    errno = saved;
}

/**
 * Tests whether the quit command or a signal asked for the end.
 *
 * @return True once one did.
 */
bool Sys_FrameQuitRequested(void) {
    return atomic_load(&asked);
}

/**
 * Handles a quit signal.
 *
 * @param number Not read.
 */
static void on_signal(int number) {
    (void)number;
    Sys_FrameRequestQuit();
}

/**
 * Takes SIGTERM and SIGINT. The second signal has its default action again, so it ends a server
 * that hangs.
 *
 * @return False when the pipe or a handler could not be made.
 */
bool Sv_QuitOpen(void) {
    int ends[2];
    if (pipe(ends) != 0)
        return false;
    wait_end = ends[0];
    atomic_store(&wake_end, ends[1]);
    struct sigaction action = {.sa_handler = on_signal, .sa_flags = (int)SA_RESETHAND};
    (void)sigemptyset(&action.sa_mask);
    if (fcntl(ends[1], F_SETFL, O_NONBLOCK) == 0 && sigaction(SIGTERM, &action, nullptr) == 0 &&
        sigaction(SIGINT, &action, nullptr) == 0)
        return true;
    Sv_QuitClose();
    return false;
}

/**
 * Gives the descriptor that a wait polls. It is readable from the first request on.
 *
 * @return The descriptor, or -1 while closed.
 */
int Sv_QuitFd(void) {
    return wait_end;
}

/**
 * Gives the signals back and closes the pipe.
 */
void Sv_QuitClose(void) {
    (void)signal(SIGTERM, SIG_DFL);
    (void)signal(SIGINT, SIG_DFL);
    const int fd = atomic_exchange(&wake_end, -1);
    if (fd >= 0)
        (void)close(fd);
    if (wait_end >= 0)
        (void)close(wait_end);
    wait_end = -1;
}
