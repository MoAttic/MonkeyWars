/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The fixed rate loop of the dedicated server. Each tick starts at its own time, which
 * comes from the tick number and the two integers of the rate, so a long run never drifts. The
 * clock, the wait and the work are seams.
 */
#ifndef SV_LOOP_H
#define SV_LOOP_H

#include <stdbool.h>
#include <stdint.h>

#include "motech/plugin.h"

/** Late ticks the loop runs back to back. The ones before them are dropped, so a stall never
 * becomes a spiral. */
enum { SV_LOOP_CATCH_UP = 8 };

/** What the loop asks for. Every member is set. */
typedef struct Sv_LoopSeams {
    uint64_t (*now)(void *user);                    /* monotonic nanoseconds */
    void (*wait)(void *user, uint64_t deadline_ns); /* may return early, for a command or a quit */
    bool (*quit)(void *user);                       /* true ends the loop before the next tick */
    void (*commands)(void *user);                   /* runs the commands that wait, never blocks */
    int (*tick)(void *user); /* one fixed step, a negative status ends the loop */
    void *user;
} Sv_LoopSeams;

/** What the loop did so far. */
typedef struct Sv_LoopReport {
    uint64_t ticks;      /* fixed steps run */
    uint64_t dropped;    /* fixed steps skipped after a stall */
    uint64_t elapsed_ns; /* time since the loop started */
} Sv_LoopReport;

/**
 * Runs ticks at a fixed rate until a quit.
 *
 * @param seams The clock, the wait and the work.
 * @param rate A valid tick rate.
 * @param report Receives the counts, kept up to date while the loop runs.
 * @return MOTECH_OK after a quit, MOTECH_ERR_INVALID for a missing seam or a bad rate, or the
 * status of the failed tick.
 */
[[nodiscard]] int Sv_LoopRun(const Sv_LoopSeams *seams, MoTechTickRate rate, Sv_LoopReport *report);

#endif
