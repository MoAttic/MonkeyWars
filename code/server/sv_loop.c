/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "server/sv_loop.h"

#include "motech/status.h"

/**
 * Runs ticks at a fixed rate until a quit.
 *
 * @param seams The clock, the wait and the work.
 * @param rate A valid tick rate.
 * @param report Receives the counts, kept up to date while the loop runs.
 * @return MOTECH_OK after a quit, MOTECH_ERR_INVALID for a missing seam or a bad rate, or the
 * status of the failed tick.
 */
int Sv_LoopRun(const Sv_LoopSeams *seams, MoTechTickRate rate, Sv_LoopReport *report) {
    if (!seams || !report || !seams->now || !seams->wait || !seams->quit || !seams->commands ||
        !seams->tick || !motech_tick_rate_valid(rate))
        return MOTECH_ERR_INVALID;
    *report = (Sv_LoopReport){0};
    const uint64_t start = seams->now(seams->user);
    uint64_t next = 0; /* the number of the next tick on the schedule, the dropped ones included */
    for (;;) {
        seams->commands(seams->user);
        if (seams->quit(seams->user))
            return MOTECH_OK;
        report->elapsed_ns = seams->now(seams->user) - start;
        const uint64_t due = motech_tick_rate_tick_at(rate, report->elapsed_ns) + 1;
        if (next >= due) {
            seams->wait(seams->user, start + motech_tick_rate_time_ns(rate, next));
            continue;
        }
        if (due - next > SV_LOOP_CATCH_UP) {
            const uint64_t late = due - next - SV_LOOP_CATCH_UP;
            report->dropped += late;
            next += late;
        }
        const int status = seams->tick(seams->user);
        if (status < 0)
            return status;
        ++next;
        ++report->ticks;
    }
}
