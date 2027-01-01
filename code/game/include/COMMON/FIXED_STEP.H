/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_FIXED_STEP_H
#define COMMON_FIXED_STEP_H
/**
 * @module The step of the simulation. One engine tick is one simulation step and builds one game frame, and the step is
 * as long as the tick, whatever rate the engine ticks at (sim_hz). The cartridge clock runs on authored frames, thirty a
 * second of tick time at any tick rate. Nothing here reads a clock or a display rate, so the same ticks give the same
 * simulation on any host.
 */
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

/** Authored frames in one second: the frames of the cartridge, which its menus and counters step on. */
#define GAME_AUTHORED_HZ 30u

/** Seconds of one authored frame. */
#define GAME_AUTHORED_SECONDS (1.0 / GAME_AUTHORED_HZ)

/** Game time of one authored frame, in the units of the frame step. */
#define GAME_AUTHORED_STEP 0.5f

/** Game time units that pass in one second of play. */
#define GAME_TIME_UNITS_PER_SECOND 15u

/** Seconds of the engine tick that runs. Game_Tick writes it from the engine and nothing else does. */
extern double g_tickSeconds;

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
 * Gives the authored frames from the clock the frame up now was built with (g_gameLoopFrameCount) to a render. A render
 * between two ticks shows the way from the tick before to the newest one, so this runs one tick behind. It never jumps from one
 * built frame to the next, at any tick rate.
 *
 * @param alpha Interpolation fraction of the render between two ticks, 0 to 1.
 * @return Authored frames, 0 to 2.
 */
double Game_AuthoredPassed(double alpha);

/**
 * Gives the game time that passes in a span of seconds.
 *
 * @param seconds Length of the span.
 * @return The span in game time units, 0.5 for one authored frame.
 */
static inline float Game_StepUnits(double seconds)
{
    return (float)(seconds * (double)GAME_TIME_UNITS_PER_SECOND);
}

/**
 * Gives the seconds in a span of game time.
 *
 * @param units The span in game time units, such as the frame step.
 * @return The span in seconds.
 */
static inline float Game_StepSeconds(float units)
{
    return units / (float)GAME_TIME_UNITS_PER_SECOND;
}

/**
 * Adds a step to a timer that holds seconds and tells whether a period ended with it.
 *
 * @param seconds Time into the period. The caller owns it and starts it at zero.
 * @param dt Length of the step in seconds.
 * @param period Length of the period in seconds, above zero.
 * @return True when a period ended. A step longer than a period ends one, not a run of them.
 */
static inline bool Game_TimerStep(float *seconds, float dt, float period)
{
    /* A sum of equal steps can round to just short of a period. */
    const float slack = 1e-4f;
    *seconds += dt;
    if (*seconds < period - slack)
        return false;
    *seconds = fmaxf(0.0f, fmodf(*seconds - period, period));
    return true;
}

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
 * Tells whether an engine tick has a length the simulation can step by.
 *
 * @param seconds Length of the engine tick.
 * @return True for any finite length above zero.
 */
static inline bool Game_IsTickLength(double seconds)
{
    return isfinite(seconds) && seconds > 0.0;
}

#endif
