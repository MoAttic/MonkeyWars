/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_FRAMETIMING_RATE_H
#define COMMON_FRAMETIMING_RATE_H
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

/**
 * Game time units that pass in one second of play: one retrace tick lasts 15 units divided by the display rate, so a
 * steady display rate yields this many units every second whatever the tick frequency.
 */
#define GAME_TIME_UNITS_PER_SECOND 15u

/**
 * Fewest retraces one cartridge frame stays up. The cartridge's frame ticks are never under two, and its scheduler shows
 * a frame only once the frame before has been up for its ticks of retraces, so on the authored retrace clock the cartridge
 * builds at most thirty frames a second. Everything it steps once a frame (fades, the frontend, panel curves, boot screen
 * spins) is authored for that cadence.
 */
#define GAME_FRAME_MIN_RETRACES 2u

/**
 * Averages the retrace counts of the last four frames the way the cartridge does: the sum less the excess of the largest
 * over two, over three.
 *
 * @param last Retraces of the latest frame.
 * @param previous Retraces of the frame before.
 * @param second Retraces of the frame before that.
 * @param third Retraces of the oldest frame.
 * @return The average retrace count, 0 before any frame ran.
 */
static inline uint32_t Game_AverageRetraces(uint32_t last, uint32_t previous, uint32_t second, uint32_t third)
{
    const uint32_t sum = last + previous + second + third;
    uint32_t maximum = third;
    if (maximum < second)
        maximum = second;
    if (maximum < previous)
        maximum = previous;
    if (maximum < last)
        maximum = last;
    return (sum - (maximum - 2u)) / 3u;
}

/**
 * Gives the retrace ticks one frame advances, the cartridge's rule: the average when it is over one, else two.
 *
 * @param last Retraces of the latest frame.
 * @param previous Retraces of the frame before.
 * @param second Retraces of the frame before that.
 * @param third Retraces of the oldest frame.
 * @return The ticks, at least GAME_FRAME_MIN_RETRACES.
 */
static inline uint32_t Game_FrameTimingTicks(uint32_t last, uint32_t previous, uint32_t second, uint32_t third)
{
    const uint32_t averaged = Game_AverageRetraces(last, previous, second, third);
    return averaged > 1u ? averaged : GAME_FRAME_MIN_RETRACES;
}

/**
 * Tells whether the next cartridge frame is due: the frame up now has stayed for its ticks of retraces, and never for
 * fewer than GAME_FRAME_MIN_RETRACES.
 *
 * @param retraces Retraces since the frame up now was built.
 * @param frame_ticks The ticks of the frame up now, 0 before the first frame.
 * @return True when the next frame is built on this retrace.
 */
static inline bool Game_FrameDue(uint32_t retraces, uint32_t frame_ticks)
{
    const uint32_t hold = frame_ticks > GAME_FRAME_MIN_RETRACES ? frame_ticks : GAME_FRAME_MIN_RETRACES;
    return retraces >= hold;
}

/**
 * Rate of the cartridge's authored retrace clock in hertz. Every authored step count is a count of these retraces, so
 * the game's time is the real seconds times this rate whatever rate the engine ticks at.
 */
#define GAME_RETRACE_HZ 60.0

/**
 * Gives the retraces one engine tick lasts as a real number, from its length in seconds. A tick faster than the retrace
 * clock lasts a fraction of a retrace and a slower one lasts several. A tick of no length, a negative one or one that is
 * not a number lasts none.
 *
 * @param fixed_dt Length of the tick in seconds.
 * @return The retraces the tick lasts, 0 for a length that is not a positive number.
 */
static inline double Game_TickRetraceSpan(double fixed_dt)
{
    return (fixed_dt > 0.0 && isfinite(fixed_dt)) ? fixed_dt * GAME_RETRACE_HZ : 0.0;
}

/**
 * Gives the whole retraces one tick runs and keeps the rest for the next tick, so a tick at any rate passes exactly the
 * retraces of its seconds: sixty ticks of a 60 Hz engine run sixty retraces and 984 ticks of a 984 Hz engine run sixty
 * too, none rounded up to a whole retrace. Pure arithmetic with no table.
 *
 * @param fixed_dt Length of the tick in seconds.
 * @param carry The part of a retrace the earlier ticks left, read and written.
 * @return The whole retraces to run now, 0 on a tick that does not reach the next whole retrace.
 */
static inline uint32_t Game_TickRetraces(double fixed_dt, double *carry)
{
    const double owed = *carry + Game_TickRetraceSpan(fixed_dt);
    const double whole = floor(owed + 1e-9);
    *carry = owed - whole;
    return whole < 1.0 ? 0u : (uint32_t)whole;
}

/**
 * Gives how far through the cartridge frame up now a render stands, the fraction the menus and the prompt interpolate
 * their last step by. The render draws the frame at the retraces since it was built plus its alpha of the tick. It runs
 * from 0 on the build to 1 when the next frame is due, so a render at any rate sees a continuous value and the value
 * never moves faster than the cartridge steps.
 *
 * @param retraces_since_frame Retraces since the frame up now was built, with the part of a retrace the ticks carry.
 * @param retraces_per_tick Retraces one engine tick lasts, from Game_TickRetraceSpan.
 * @param frame_ticks The ticks of the frame up now, 0 before the first frame.
 * @param alpha Interpolation fraction of the render between two ticks, 0 to 1.
 * @return The fraction, 0 to 1.
 */
static inline double Game_FramePhase(double retraces_since_frame, double retraces_per_tick, uint32_t frame_ticks,
                                     double alpha)
{
    const uint32_t hold = frame_ticks > GAME_FRAME_MIN_RETRACES ? frame_ticks : GAME_FRAME_MIN_RETRACES;
    if (!(alpha > 0.0))
        alpha = 0.0;
    else if (alpha > 1.0)
        alpha = 1.0;
    const double phase = (retraces_since_frame + alpha * retraces_per_tick) / (double)hold;
    return phase > 1.0 ? 1.0 : phase;
}

/**
 * Converts retrace ticks to game time units.
 *
 * @param ticks The retrace ticks of the frame.
 * @param refresh_hz The display refresh rate.
 * @return The elapsed game time units.
 */
static inline float Game_FrameElapsedUnits(uint32_t ticks, float refresh_hz)
{
    return (float)(ticks * GAME_TIME_UNITS_PER_SECOND) / refresh_hz;
}

#endif
