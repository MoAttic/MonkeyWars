/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef COM_SIM_H
#define COM_SIM_H
#include "com_public.h"

/* The native simulation tick: a fixed step with variable presentation (Quake 3 style).
 *
 * The simulation advances only in whole ticks. A tick is a pure function of the state before it, its number and the
 * command of that tick: the step never sees wall time, a render rate or an interpolation fraction, so one command trace
 * gives one state per tick however often, evenly or late the host presents. Wall time enters only through
 * Com_SimAdvance, which turns it into a count of whole ticks and a fraction for the presentation to interpolate the
 * previous and the current state by. A stall drops wall time (the simulation falls behind the wall clock), never a
 * tick. The tick rate is a ratio, so 60000/1001 Hz is exact and never drifts. */

/* Fills the command of one tick. The source is keyed by the tick number (a recorded trace, the network, or live input
 * latched for that tick), never by when it is called. */
typedef void (*Com_SimCommandFn)(void *context, uint64_t tick, void *command);
/* Runs tick number `tick`: state before it in, state after it out, in place. */
typedef void (*Com_SimStepFn)(void *context, uint64_t tick, const void *command, void *state);

typedef struct {
    uint32_t rate_num, rate_den; /* ticks a second as a ratio (60/1, 60000/1001) */
    uint32_t budget;             /* the most ticks one Com_SimAdvance runs */
    size_t state_size, command_size;
    Com_SimCommandFn command;
    Com_SimStepFn step;
    void *context;
} Com_SimConfig;

typedef struct {
    Com_SimConfig config;
    Com_TickClock clock;
    void *current, *previous, *command; /* owned: the state after the last tick, the one before it, command scratch */
    uint64_t tick;                      /* ticks run: the number of the next tick */
    uint64_t dropped_ns;                /* wall time given up to stalls since the start */
} Com_Sim;

typedef struct {
    uint32_t steps;      /* ticks this advance ran */
    double alpha;        /* [0, 1): how far the presentation is from the previous state to the current one */
    uint64_t dropped_ns; /* wall time this advance gave up */
} Com_SimFrame;

/* False (nothing held) for a rate Com_TickInitRational refuses, a zero size or budget, a missing callback or no memory.
 * The previous state starts as a copy of the initial one. */
bool Com_SimInit(Com_Sim *sim, const Com_SimConfig *config, const void *initial_state);
void Com_SimClose(Com_Sim *sim);
/* Feed wall time: runs the ticks that came due, at most the budget, and reports the presentation fraction. */
Com_SimFrame Com_SimAdvance(Com_Sim *sim, uint64_t elapsed_ns);
/* Run exactly one tick with no wall time: an unpaced replay, a server, a client replaying predicted commands. */
void Com_SimStep(Com_Sim *sim);

/* The state hash two runs are compared by: FNV-1a 64. The word forms feed the value's bytes low byte first, so a state
 * hashed field by field gives the same hash on every byte order and pointer width. */
#define COM_HASH_START UINT64_C(14695981039346656037)
uint64_t Com_HashBytes(uint64_t hash, const void *bytes, size_t size);
uint64_t Com_HashU32(uint64_t hash, uint32_t value);
uint64_t Com_HashU64(uint64_t hash, uint64_t value);
#endif
