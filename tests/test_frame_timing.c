/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cartridge frame cadence: a frame stays up for at least two retraces, so on a 60 Hz tick the game builds thirty
 * frames a second, each passing half a game time unit, 15 units a second, as the cartridge did. */
#include "game/include/COMMON/FRAMETIMING_RATE.H"
#include "test_check.h"

#include <math.h>
#include <stdio.h>

/** What one second of ticks did. */
typedef struct {
    unsigned frames;  /**< cartridge frames built, the steps of everything that moves once a frame */
    unsigned retraces; /**< retraces run, the steps of everything that moves once a retrace */
    float units;      /**< game time units that passed */
} Second;

/**
 * Runs one second of engine ticks the way Game_Tick does: every tick adds its retraces, and a frame is built when the
 * frame up now has stayed for its ticks.
 *
 * @param retraces_per_tick Retraces each engine tick lasts.
 * @param ticks_per_second Engine ticks in one second.
 * @return The frames, retraces and game time of the second.
 */
static Second one_second(uint32_t retraces_per_tick, unsigned ticks_per_second)
{
    uint32_t h[4] = {0, 0, 0, 0};
    uint32_t frame_ticks = 0;
    uint32_t since = 0;
    Second s = {0, 0, 0.0f};
    for (unsigned i = 0; i < ticks_per_second; i++) {
        s.retraces += retraces_per_tick;
        since += retraces_per_tick;
        if (!Game_FrameDue(since, frame_ticks))
            continue;
        h[3] = h[2];
        h[2] = h[1];
        h[1] = h[0];
        h[0] = since;
        since = 0;
        frame_ticks = Game_FrameTimingTicks(h[0], h[1], h[2], h[3]);
        s.units += Game_FrameElapsedUnits(frame_ticks, 60.0f);
        s.frames++;
    }
    return s;
}

/**
 * Runs the frame timing checks.
 *
 * @return 0 when every check holds.
 */
int main(void)
{
    /* the cartridge's rule: the average when it is over one, else two */
    Test_Check(Game_FrameTimingTicks(1, 1, 1, 1) == 2, "a frame never advances fewer than two retraces");
    Test_Check(Game_FrameTimingTicks(2, 2, 2, 2) == 2, "a steady 30 Hz frame is two retraces");
    Test_Check(Game_FrameTimingTicks(3, 3, 3, 3) == 3, "a steady 20 Hz frame is three retraces");
    Test_Check(Game_FrameTimingTicks(0, 0, 0, 0) == 2, "a frame before any history advances two retraces");
    Test_Check(fabsf(Game_FrameElapsedUnits(2, 60.0f) - 0.5f) < 1e-6f, "two retraces are half a unit");

    /* a frame stays up for its ticks, never under two retraces */
    Test_Check(!Game_FrameDue(1, 0) && Game_FrameDue(2, 0), "the first frame is built on the second retrace");
    Test_Check(!Game_FrameDue(1, 2) && Game_FrameDue(2, 2), "a two retrace frame holds one retrace more");
    Test_Check(!Game_FrameDue(2, 3) && Game_FrameDue(3, 3), "a three retrace frame holds two retraces more");

    /* the 60 Hz engine tick: sixty retraces, thirty frames and 15 units a second */
    const Second at60 = one_second(1, 60);
    Test_Check(at60.retraces == 60 && at60.frames == 30, "a 60 Hz tick builds thirty frames a second");
    Test_Check(fabsf(at60.units - 15.0f) < 0.01f, "thirty frames pass 15 units");
    /* the defect this rule removes: a frame each 60 Hz tick stepped every per frame animation twice as fast */
    Test_Check(at60.retraces / at60.frames == 2, "a per frame step runs at half the retrace rate, exactly");

    /* a 30 Hz tick of two retraces builds the same thirty frames */
    const Second at30 = one_second(2, 30);
    Test_Check(at30.frames == 30 && fabsf(at30.units - 15.0f) < 0.01f, "a 30 Hz tick builds thirty frames, 15 units");
    puts("frame_timing: ok");
    return 0;
}
