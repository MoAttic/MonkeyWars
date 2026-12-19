/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The memory bound of the pipeline prewarm (sys/sys_prewarm_budget.h), each branch. */
#include "sys/sys_prewarm_budget.h"
#include <stdio.h>
#include <stdlib.h>

static int failures;
static void check(int ok, const char *what) {
    if (!ok) {
        fprintf(stderr, "FAIL: %s\n", what);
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

    if (failures)
        return EXIT_FAILURE;
    puts("sys_prewarm_budget: ok");
    return EXIT_SUCCESS;
}
