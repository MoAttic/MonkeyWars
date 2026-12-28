/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_FIXED_STEP_H
#define COMMON_FIXED_STEP_H
/**
 * @module The fixed step of the simulation. One engine tick is one simulation step, and a game frame is built every
 * GAME_TICKS_PER_FRAME steps. The cartridge clock runs on authored frames, thirty a second of tick time whatever the
 * tick and build rates. Nothing here reads a clock or a display rate, so the same ticks give the same simulation on
 * any host.
 */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

/** Simulation steps in one second. The engine must tick at exactly this rate. */
#define GAME_TICK_HZ 60u

/** Steps one game frame stays up, the original cartridge's cadence of thirty frames a second. */
#define GAME_TICKS_PER_FRAME 2u

/** Simulation steps in one authored frame, one frame of the cartridge, at GAME_TICK_HZ. */
#define GAME_TICKS_PER_AUTHORED_FRAME 2u

/** Seconds of one authored frame. */
#define GAME_AUTHORED_SECONDS (1.0 / 30.0)

/** Game time of one authored frame, in the units of the frame step. */
#define GAME_AUTHORED_STEP 0.5f

/** Game time units that pass in one second of play. */
#define GAME_TIME_UNITS_PER_SECOND 15u

/** Game time units one game frame passes. */
#define GAME_FRAME_TIME_UNITS ((float)(GAME_TICKS_PER_FRAME * GAME_TIME_UNITS_PER_SECOND) / (float)GAME_TICK_HZ)

/**
 * Tells whether the frame being built is also an authored frame.
 *
 * @return The value noted last, true before the first tick.
 */
bool Game_AuthoredFrameDue(void);

/**
 * Notes whether the frame about to be built is also an authored frame. Game_Tick notes it, and tests.
 *
 * @param due True for an authored frame.
 */
void Game_AuthoredFrameNote(bool due);

/**
 * Empties the authored time and notes due, as before the first tick.
 */
void Game_AuthoredClockReset(void);

/**
 * Adds one tick to the authored time.
 *
 * @param dt Length of the tick in seconds.
 */
void Game_AuthoredClockAdvance(double dt);

/**
 * Takes the authored frame that came due since the last take.
 *
 * @return True when an authored period ended, once for each frame built.
 */
bool Game_AuthoredClockTake(void);

/**
 * Gives how far through the authored frame up now a render stands.
 *
 * @param alpha Interpolation fraction of the render between two ticks, 0 to 1.
 * @return The fraction, 0 to 1.
 */
double Game_AuthoredPhase(double alpha);

/**
 * Scales an amount that is added on each call from one authored frame to the frame step.
 *
 * @param step Frame step in game time units.
 * @return The step divided by GAME_AUTHORED_STEP.
 */
static inline float Game_StepScale(float step)
{
    return step / GAME_AUTHORED_STEP;
}

/**
 * Turns the share of a blend toward a target, authored per authored frame, into the share for the frame step.
 *
 * @param share Share of the remaining way covered in one authored frame, 0 to 1.
 * @param step Frame step in game time units.
 * @return The share covered in one step, the share itself at GAME_AUTHORED_STEP.
 */
static inline float Game_StepBlend(float share, float step)
{
    if (step == GAME_AUTHORED_STEP)
        return share;
    return 1.0f - powf(1.0f - share, Game_StepScale(step));
}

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
