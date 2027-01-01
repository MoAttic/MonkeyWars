/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef SYS_PREWARM_PACE_H
#define SYS_PREWARM_PACE_H
#include <stdbool.h>
#include <stdint.h>

/* The pace of the pipeline prewarm's draw loop. Each frame of the loop shows the loading bar, and a software GPU takes
 * seconds to build the first draw of a state, so a frame for every state costs more than the states do. The loop makes
 * each frame carry as many states as take about one progress step of wall time (from how long the last frame took per
 * state), so a fast machine finishes in a few frames and a slow one still moves the bar. The time budget binds only the
 * states past the first ones (SYS_PIPELINE_STATES_FIRST): a match draws with the first ones, and a small board that builds one
 * of them during play has no memory left for the compiler and stands still for longer than the hang limit. A loop past its
 * budget stops there, and the states it did not draw are built when first used. */

/* Plain 64 bit constants: an enumerator is an int in C and four seconds of nanoseconds is more than an int holds. */
#define SYS_PREWARM_STEP_NS 40000000ull    /* the wall time one frame of progress should take */
#define SYS_PREWARM_BUDGET_NS 4000000000ull /* the wall time after which the draw loop starts no more states of the rest */
#define SYS_PREWARM_WINDOW_NS 2000000000ull /* the wall time a frame may wait for the window to give an image */

/* How many states the next frame carries: as many as fit in `step_ns` at the pace of the last frame, which drew `count`
 * states in `took_ns`. At least 1 and at most `remaining`. A last frame that took no time at all, or a first frame with
 * no count, carries one state or everything left. 0 when nothing remains. */
static inline uint32_t sys_prewarm_batch(uint64_t step_ns, uint64_t took_ns, uint32_t count, uint32_t remaining) {
    if (remaining == 0)
        return 0;
    if (count == 0)
        return 1;
    if (took_ns == 0)
        return remaining;
    const uint64_t fit = step_ns * count / took_ns;
    if (fit < 1)
        return 1;
    return fit > remaining ? remaining : (uint32_t)fit;
}

/* Whether the loop has run out of its time: `now_ns` is at least `budget_ns` past `start_ns`. A clock that went back is
 * not out of time. */
static inline bool sys_prewarm_out_of_time(uint64_t now_ns, uint64_t start_ns, uint64_t budget_ns) {
    return now_ns >= start_ns && now_ns - start_ns >= budget_ns;
}

#endif
