/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_FIXED_STEP_H
#define COMMON_FIXED_STEP_H
/**
 * @module The fixed step of the simulation. One engine tick is one simulation step, and a game frame is built every
 * second step. Nothing here reads a clock or a display rate, so the same ticks give the same simulation on any host.
 */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

/** Simulation steps in one second. The engine must tick at exactly this rate. */
#define GAME_TICK_HZ 60u

/** Steps one game frame stays up, the original cartridge's cadence of thirty frames a second. */
#define GAME_TICKS_PER_FRAME 2u

/** Game time units that pass in one second of play. */
#define GAME_TIME_UNITS_PER_SECOND 15u

/** Game time units one game frame passes. */
#define GAME_FRAME_TIME_UNITS ((float)(GAME_TICKS_PER_FRAME * GAME_TIME_UNITS_PER_SECOND) / (float)GAME_TICK_HZ)

/**
 * Tells whether an engine tick length is the simulation step.
 *
 * @param fixed_dt Length of the engine tick in seconds.
 * @return True only for one GAME_TICK_HZ th of a second.
 */
static inline bool Game_IsFixedStep(double fixed_dt)
{
    return fabs(fixed_dt * (double)GAME_TICK_HZ - 1.0) < 1e-9;
}

/**
 * Counts one simulation step toward the next game frame.
 *
 * @param ticks_since_frame Steps since the frame up now was built, read and written.
 * @return True when this step builds the next frame.
 */
static inline bool Game_StepFrame(uint32_t *ticks_since_frame)
{
    if (++*ticks_since_frame < GAME_TICKS_PER_FRAME)
        return false;
    *ticks_since_frame = 0u;
    return true;
}

/**
 * Gives how far through the game frame up now a render stands, the fraction the menus and the prompt interpolate their
 * last step by. It runs from 0 on the build to 1 when the next frame is due.
 *
 * @param ticks_since_frame Steps since the frame up now was built.
 * @param alpha Interpolation fraction of the render between two ticks, 0 to 1.
 * @return The fraction, 0 to 1.
 */
static inline double Game_FramePhase(uint32_t ticks_since_frame, double alpha)
{
    if (!(alpha > 0.0))
        alpha = 0.0;
    else if (alpha > 1.0)
        alpha = 1.0;
    const double phase = ((double)ticks_since_frame + alpha) / (double)GAME_TICKS_PER_FRAME;
    return phase > 1.0 ? 1.0 : phase;
}

#endif
