/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_tick_core.h"

bool Com_TickInit(Com_TickClock *clock, uint32_t rate) {
    *clock = (Com_TickClock){.rate = rate, .rate_num = rate, .rate_den = 1};
    return rate > 0 && rate <= COM_TICK_RATE_MAX;
}

bool Com_TickInitRational(Com_TickClock *clock, uint32_t num, uint32_t den) {
    return Com_TickInitRationalCore(clock, num, den);
}

void Com_TickReset(Com_TickClock *clock) {
    clock->accumulator = 0;
}

Com_TickResult Com_TickAdvance(Com_TickClock *clock, uint64_t elapsed_ns, uint32_t budget) {
    return Com_TickAdvanceCore(clock, elapsed_ns, budget);
}
