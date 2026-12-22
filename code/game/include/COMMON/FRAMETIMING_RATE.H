/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COMMON_FRAMETIMING_RATE_H
#define COMMON_FRAMETIMING_RATE_H
#include <stdint.h>

/**
 * Game time units that pass in one second of play: one retrace tick lasts 15 units divided by the display rate, so a
 * steady display rate yields this many units every second whatever the tick frequency.
 */
#define GAME_TIME_UNITS_PER_SECOND 15u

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
 * Gives the retrace ticks one frame advances. A frame lasts at least one retrace, so one is the floor: a 60 Hz tick
 * advances one retrace and a 30 Hz tick two, and both pass the same game time each second.
 *
 * @param last Retraces of the latest frame.
 * @param previous Retraces of the frame before.
 * @param second Retraces of the frame before that.
 * @param third Retraces of the oldest frame.
 * @return The ticks, at least 1.
 */
static inline uint32_t Game_FrameTimingTicks(uint32_t last, uint32_t previous, uint32_t second, uint32_t third)
{
    const uint32_t averaged = Game_AverageRetraces(last, previous, second, third);
    return averaged > 0u ? averaged : 1u;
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
