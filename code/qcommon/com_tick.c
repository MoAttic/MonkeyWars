/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "com_public.h"

enum {
    COM_TICK_RATE_MAX = 1000,
    COM_TICK_DEN_MAX = 1000000,
    COM_TICK_NUM_MAX = 60000000,
    COM_TICK_SECOND_NS = 1000000000,
    COM_TICK_MAX_ELAPSED_NS = 250000000
};

bool Com_TickInit(Com_TickClock *clock, uint32_t rate) {
    *clock = (Com_TickClock){.rate = rate, .rate_num = rate, .rate_den = 1};
    return rate > 0 && rate <= COM_TICK_RATE_MAX;
}

bool Com_TickInitRational(Com_TickClock *clock, uint32_t num, uint32_t den) {
    if (!num || !den || den > COM_TICK_DEN_MAX || num > COM_TICK_NUM_MAX) {
        *clock = (Com_TickClock){0};
        return false;
    }
    const uint64_t rounded = ((uint64_t)num + den / 2) / den;
    *clock = (Com_TickClock){
        .rate = rounded ? (uint32_t)rounded : 1,
        .rate_num = num,
        .rate_den = den,
    };
    return true;
}

void Com_TickReset(Com_TickClock *clock) {
    clock->accumulator = 0;
}

Com_TickResult Com_TickAdvance(Com_TickClock *clock, uint64_t elapsed_ns, uint32_t budget) {
    Com_TickResult result = {0};
    const uint32_t num = clock->rate_num ? clock->rate_num : clock->rate;
    const uint32_t den = clock->rate_den ? clock->rate_den : 1;
    if (!num || !den || den > COM_TICK_DEN_MAX || num > COM_TICK_NUM_MAX)
        return result;
    if (!clock->rate_num && num > COM_TICK_RATE_MAX)
        return result;
    const uint64_t unit = (uint64_t)COM_TICK_SECOND_NS * (uint64_t)den;
    if (elapsed_ns > COM_TICK_MAX_ELAPSED_NS) {
        result.dropped_ns = elapsed_ns - COM_TICK_MAX_ELAPSED_NS;
        elapsed_ns = COM_TICK_MAX_ELAPSED_NS;
    }
    clock->accumulator += elapsed_ns * (uint64_t)num;
    uint64_t available = clock->accumulator / unit;
    result.steps = available > budget ? budget : (uint32_t)available;
    result.dropped_ns += (available - result.steps) * unit / (uint64_t)num;
    clock->accumulator %= unit;
    clock->ticks += result.steps;
    result.alpha = (double)clock->accumulator / (double)unit;
    return result;
}
