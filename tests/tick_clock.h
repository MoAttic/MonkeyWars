/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Tick time for a test that runs a timer of the game tick by tick, with a model of the loop count (g_gameLoopFrameCount) for
 * a test that does not link the game loop. Game_Tick itself is measured in tests/loop_count. */
#ifndef TICK_CLOCK_H
#define TICK_CLOCK_H
#include <math.h>

#include "COMMON/FIXED_STEP.H"

/** The tick rates every timer is measured at. */
static const int k_tickRates[] = {30, 60, 120, 144};
enum { TICK_RATES = sizeof k_tickRates / sizeof k_tickRates[0] };

/** The time into a thirtieth of a second, the length of the last tick and whether that tick ended one. */
typedef struct TickModel {
    double into, length;
    bool counts;
} TickModel;
static TickModel s_tickModel = {.counts = true};

/** Starts the count over. */
static inline void Tick_Start(void) {
    s_tickModel = (TickModel){.counts = true};
}

/** Passes one tick of some seconds. */
static inline void Tick_Pass(double seconds) {
    g_tickSeconds = seconds;
    s_tickModel.length = seconds;
    s_tickModel.into += seconds;
    s_tickModel.counts = s_tickModel.into >= GAME_AUTHORED_SECONDS - 1e-9;
    if (s_tickModel.counts) {
        s_tickModel.into = fmod(s_tickModel.into - GAME_AUTHORED_SECONDS, GAME_AUTHORED_SECONDS);
    }
}

/** Passes one tick of a tick rate. */
static inline void Tick_Next(int hz) {
    Tick_Pass(1.0 / hz);
}

/** Tells whether the last tick ended a thirtieth of a second. */
static inline bool Tick_Counts(void) {
    return s_tickModel.counts;
}

/** Gives what Game_LoopPassed gives a render that stands at a fraction of the last tick. */
static inline double Tick_Passed(double alpha) {
    const double now = s_tickModel.into / GAME_AUTHORED_SECONDS + (s_tickModel.counts ? 1.0 : 0.0);
    return fmin(fmax(now - (1.0 - alpha) * (s_tickModel.length / GAME_AUTHORED_SECONDS), 0.0), 2.0);
}

/** Tells whether a number of ticks is as long as a number of thirtieths, to the tick that ends the last of them. */
static inline bool Tick_Lasts(int ticks, int hz, int frames) {
    const double late = (double)ticks / hz - frames * GAME_AUTHORED_SECONDS;
    return late > -1e-9 && late < 1.0 / hz + 1e-9;
}
#endif
