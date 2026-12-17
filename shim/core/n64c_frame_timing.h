/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef N64C_FRAME_TIMING_H
#define N64C_FRAME_TIMING_H

/* Gameplay frame tick floor in VI retraces (60 Hz VI / 30 Hz max game tick = 2 retraces), matching the cartridge's own
 * gameplay floor in SETN64_UPDATEFRAMETIMING.c. The cartridge held a cinematic picture for at least four retraces
 * (15 a second) to spare its own CPU. The port renders far faster than the cartridge, so Enhanced keeps the gameplay
 * floor for cinematics, and the cinematic's own clock is wall time so its speed does not change. average is the game's
 * four frame mean. */
enum { N64C_GAMEPLAY_MIN_FRAME_TICKS = 2 };

static inline unsigned n64c_cinema_frame_ticks(unsigned average)
{
    return average >= N64C_GAMEPLAY_MIN_FRAME_TICKS ? average : N64C_GAMEPLAY_MIN_FRAME_TICKS;
}

#endif
