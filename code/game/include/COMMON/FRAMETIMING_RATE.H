/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_FRAMETIMING_RATE_H
#define COMMON_FRAMETIMING_RATE_H
#include <stdbool.h>
#include <stdint.h>

/**
 * Game time units that pass in one second of play: one retrace tick lasts 15 units divided by the display rate, so a
 * steady display rate yields this many units every second whatever the tick frequency.
 */
#define GAME_TIME_UNITS_PER_SECOND 15u

/**
 * Fewest retraces one cartridge frame stays up. The cartridge's frame ticks are never under two, and its scheduler shows
 * a frame only once the frame before has been up for its ticks of retraces, so on the 60 Hz video clock the cartridge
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
