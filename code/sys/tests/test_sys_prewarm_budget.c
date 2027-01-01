/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The memory bound of the pipeline prewarm (sys/sys_prewarm_budget.h), each branch. */
#include "sys/sys_pipeline_states.h"
#include "sys/sys_prewarm_budget.h"
#include <stdio.h>
#include <stdlib.h>

static int failures;
static void check(int ok, const char *what) {
    if (!ok) {
        (void)fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

int main(void) {
    const uint64_t mib = 1048576u;
    check(sys_prewarm_may_continue(0, 80 * mib, 900 * mib), "no known limit bounds nothing");
    check(sys_prewarm_may_continue(256 * mib, 80 * mib, 80 * mib), "no growth yet may continue");
    check(sys_prewarm_may_continue(256 * mib, 80 * mib, 70 * mib), "a process that shrank may continue");
    check(sys_prewarm_may_continue(256 * mib, 80 * mib, 100 * mib), "a small growth may continue");
    /* half of the 176 MiB of room is 88 MiB of growth */
    check(sys_prewarm_may_continue(256 * mib, 80 * mib, 80 * mib + 88 * mib - 1), "just under half the room may continue");
    check(!sys_prewarm_may_continue(256 * mib, 80 * mib, 80 * mib + 88 * mib), "half the room stops");
    check(!sys_prewarm_may_continue(256 * mib, 80 * mib, 400 * mib), "past the limit stops");
    check(!sys_prewarm_may_continue(64 * mib, 80 * mib, 90 * mib), "a start already past the limit stops at the first growth");
    check(sys_prewarm_may_continue(64 * mib, 80 * mib, 80 * mib), "a start past the limit with no growth is not stopped yet");

    /* 3.8 MiB for each state of 84 over a 256 MiB limit: the prewarm makes about 23 of them, and over 8 GiB all of them */
    unsigned made_small = 0, made_large = 0;
    uint64_t rss = 80 * mib;
    while (made_small < 84 && sys_prewarm_may_continue(256 * mib, 80 * mib, rss)) {
        rss += 3984588u;
        ++made_small;
    }
    rss = 80 * mib;
    while (made_large < 84 && sys_prewarm_may_continue(8192 * mib, 80 * mib, rss)) {
        rss += 3984588u;
        ++made_large;
    }
    check(made_small >= 20 && made_small <= 26, "a 256 MiB limit makes about 23 states");
    check(made_large == 84, "a large limit makes every state");

    check(sys_prewarm_tighter(0, 0) == 0, "no limit and no limit is no limit");
    check(sys_prewarm_tighter(0, 5) == 5 && sys_prewarm_tighter(5, 0) == 5, "a limit beats no limit");
    check(sys_prewarm_tighter(3, 5) == 3 && sys_prewarm_tighter(5, 3) == 3, "the smaller limit wins");

    /* the limit is the process's memory plus what the system can still give, or the cgroup's if that is smaller */
    check(sys_prewarm_limit(0, 100 * mib, 0) == 0, "nothing known is no limit");
    check(sys_prewarm_limit(155 * mib, 100 * mib, 0) == 255 * mib, "the room is MemAvailable past what is used");
    check(sys_prewarm_limit(155 * mib, 100 * mib, UINT64_MAX / 2) == 255 * mib, "a cgroup above that is not the limit");
    check(sys_prewarm_limit(155 * mib, 100 * mib, 200 * mib) == 200 * mib, "a smaller cgroup limit is the limit");
    check(sys_prewarm_limit(0, 100 * mib, 200 * mib) == 200 * mib, "a cgroup limit alone is the limit");
    /* a container with a cgroup of max and 155 MiB available: states are made until 77 MiB are taken, about 20 */
    unsigned made_lxc = 0;
    rss = 100 * mib;
    const uint64_t lxc_limit = sys_prewarm_limit(155 * mib, 100 * mib, 0);
    while (made_lxc < 84 && sys_prewarm_may_continue(lxc_limit, 100 * mib, rss)) {
        rss += 3984588u;
        ++made_lxc;
    }
    check(made_lxc >= 18 && made_lxc <= 22 && rss - 100 * mib < 90 * mib, "a container with 155 MiB free stops near 20 states");

    /* on a 256 MiB board that holds 100 MiB when the prewarm begins, every prewarm state fits the bound, with the
     * colour and depth targets of any of these sizes already taken */
    const uint64_t targets[] = {1337ull * 777u * 8u, 419ull * 1999u * 8u};
    for (size_t t = 0; t < sizeof targets / sizeof *targets; ++t) {
        uint32_t made = 0;
        const uint64_t start = 100 * mib + targets[t];
        rss = start;
        while (made < SYS_PIPELINE_STATES && sys_prewarm_may_continue(256 * mib, start, rss)) {
            rss += 4 * mib;
            ++made;
        }
        check(made == SYS_PIPELINE_STATES, "a 256 MiB board holds every prewarm state");
    }
    /* The states of the previews: a hardware driver that keeps 200 KiB for each state builds them on that board, a software
     * one that keeps 4 MiB does not, and a desktop machine builds them with either. */
    const uint64_t first = SYS_PIPELINE_STATES_FIRST;
    check(sys_prewarm_may_extend(256 * mib, 100 * mib, 100 * mib + first * 200u * 1024u), "a small board with cheap states");
    check(!sys_prewarm_may_extend(256 * mib, 100 * mib, 100 * mib + first * 4 * mib), "a small board with large ones");
    check(sys_prewarm_may_extend(16384 * mib, 300 * mib, 300 * mib + first * 4 * mib), "a desktop machine");
    check(sys_prewarm_may_extend(0, 5, 500) && sys_prewarm_may_extend(100, 50, 40), "nothing known or nothing taken");
    check(!sys_prewarm_may_extend(100, 150, 160), "a limit below what the process held");
    /* The common part of the match textures (Sys_MemoryHolds), 64 MiB. */
    check(!sys_prewarm_may_extend(290 * mib, 140 * mib, 204 * mib), "a 256 MiB board leaves the common part to the draws");
    check(sys_prewarm_may_extend(8192 * mib, 300 * mib, 364 * mib), "a phone registers it at the boot");

    const uint64_t huge = 20000ull * 10984ull * 8u;
    check(!sys_prewarm_may_continue(256 * mib, huge, huge + 4 * mib), "a target larger than the board stops at once");

    if (failures)
        return EXIT_FAILURE;
    puts("sys_prewarm_budget: ok");
    return EXIT_SUCCESS;
}
