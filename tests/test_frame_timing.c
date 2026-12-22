/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The frame timing rate: a tick at 60 Hz and a tick at 30 Hz both pass game time at 15 units each second. */
#include "game/include/COMMON/FRAMETIMING_RATE.H"
#include "test_check.h"

#include <math.h>
#include <stdio.h>

/**
 * Runs a steady tick rate for one second of play and sums the game time.
 *
 * @param retraces Retraces each tick lasts.
 * @param ticks_per_second How many ticks run in one second.
 * @return The game time units that passed.
 */
static float one_second(uint32_t retraces, unsigned ticks_per_second)
{
    uint32_t h[4] = {retraces, retraces, retraces, retraces}; /* a steady rate already ran */
    float total = 0.0f;
    for (unsigned i = 0; i < ticks_per_second; i++) {
        h[3] = h[2];
        h[2] = h[1];
        h[1] = h[0];
        h[0] = retraces;
        total += Game_FrameElapsedUnits(Game_FrameTimingTicks(h[0], h[1], h[2], h[3]), 60.0f);
    }
    return total;
}

/**
 * Runs the frame timing checks.
 *
 * @return 0 when every check holds.
 */
int main(void)
{
    /* the minimum is one retrace, never two */
    Test_Check(Game_FrameTimingTicks(1, 1, 1, 1) == 1, "a steady 60 Hz tick is one retrace");
    Test_Check(Game_FrameTimingTicks(2, 2, 2, 2) == 2, "a steady 30 Hz tick is two retraces");
    Test_Check(Game_FrameTimingTicks(0, 0, 0, 0) == 1, "a tick before any history still advances one retrace");
    Test_Check(fabsf(Game_FrameElapsedUnits(1, 60.0f) - 0.25f) < 1e-6f, "one retrace is a quarter unit");
    Test_Check(fabsf(Game_FrameElapsedUnits(2, 60.0f) - 0.5f) < 1e-6f, "two retraces are half a unit");
    /* one second of play is 15 units whichever rate drives the ticks */
    Test_Check(fabsf(one_second(1, 60) - 15.0f) < 0.01f, "sixty 60 Hz ticks pass 15 units");
    Test_Check(fabsf(one_second(2, 30) - 15.0f) < 0.01f, "thirty 30 Hz ticks pass 15 units");
    Test_Check(fabsf(one_second(3, 20) - 15.0f) < 0.01f, "twenty 20 Hz ticks pass 15 units");
    puts("frame_timing: ok");
    return 0;
}
