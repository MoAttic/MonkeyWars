/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cartridge clock at a tick rate, for a test that runs a timer of the game tick by tick. The clock is the real one, and a
 * test steps it as Game_Tick does before it builds a frame. */
#ifndef TICK_CLOCK_H
#define TICK_CLOCK_H
#include "COMMON/FIXED_STEP.H"

/** The tick rates every timer is measured at. */
static const int k_tickRates[] = {30, 60, 120, 144};
enum { TICK_RATES = sizeof k_tickRates / sizeof k_tickRates[0] };

/** Starts the clock over. */
static inline void Tick_Start(void) {
    Game_AuthoredClockReset();
}

/** Passes one tick and notes whether the frame it builds is an authored one. */
static inline void Tick_Next(int hz) {
    Game_AuthoredClockAdvance(1.0 / hz);
    Game_AuthoredFrameNote(Game_AuthoredClockTake());
}

/** Tells whether a number of ticks is as long as a number of authored frames, to the tick that ends the last of them. */
static inline bool Tick_Lasts(int ticks, int hz, int frames) {
    const double late = (double)ticks / hz - frames * GAME_AUTHORED_SECONDS;
    return late > -1e-9 && late < 1.0 / hz + 1e-9;
}
#endif
