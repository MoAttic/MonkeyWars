/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The end of a dedicated server: the quit command, SIGTERM and SIGINT set one flag, and a
 * pipe wakes the wait between two ticks. Sys_FrameRequestQuit and Sys_FrameQuitRequested of
 * sys_frame.h ask for the end and read the flag.
 */
#ifndef SV_QUIT_H
#define SV_QUIT_H

#include <stdbool.h>

/**
 * Takes SIGTERM and SIGINT. The second signal has its default action again, so it ends a server
 * that hangs.
 *
 * @return False when the pipe or a handler could not be made.
 */
[[nodiscard]] bool Sv_QuitOpen(void);

/**
 * Gives the descriptor that a wait polls. It is readable from the first request on.
 *
 * @return The descriptor, or -1 while closed.
 */
int Sv_QuitFd(void);

/**
 * Gives the signals back and closes the pipe.
 */
void Sv_QuitClose(void);

#endif
