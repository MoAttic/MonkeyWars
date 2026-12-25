/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The offscreen frames in flight ring (sys/sys_frame_ring.h): at most two frames queued, each frame waits for the oldest
 * fence before it starts, every fence is freed once, and a clear frees what is held. */
#include "sys/sys_frame_ring.h"
#include <stdio.h>
#include <stdlib.h>

static int failures;
static int waits, releases, live;
static int fail_wait;
static void *waited[16];

static void check(int ok, const char *what) {
    if (!ok) {
        (void)fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}
static bool wait_fence(void *context, void *fence) {
    (void)context;
    waited[waits++] = fence;
    return !fail_wait;
}
static int done;
static bool fence_done(void *context, void *fence) {
    (void)context;
    (void)fence;
    return done != 0;
}
static void release_fence(void *context, void *fence) {
    (void)context;
    (void)fence;
    ++releases;
    --live;
}

int main(void) {
    const SysFrameRingOps ops = {wait_fence, release_fence, NULL, NULL};
    SysFrameRing ring = {{NULL}, 0};
    int fences[8];
    for (int frame = 0; frame < 6; ++frame) {
        const int waited_before = waits;
        check(sys_frame_ring_begin(&ring, &ops), "a frame begins");
        /* The first two frames find an empty slot, every later one waits for the fence two frames back. */
        check(waits - waited_before == (frame >= SYS_FRAME_RING_SLOTS ? 1 : 0), "only a full ring waits");
        if (frame >= SYS_FRAME_RING_SLOTS)
            check(waited[waits - 1] == &fences[frame - SYS_FRAME_RING_SLOTS], "the wait is for the oldest fence");
        ++live;
        sys_frame_ring_end(&ring, &fences[frame]);
        check(live <= SYS_FRAME_RING_SLOTS, "no more than two frames are in flight");
    }
    check(waits == 4 && releases == 4, "every wait frees its fence");

    /* A frame whose fence belongs to a capture leaves its slot empty and the next lap does not wait. */
    check(sys_frame_ring_begin(&ring, &ops), "the capture frame begins");
    sys_frame_ring_end(&ring, NULL);
    const int before = waits;
    check(sys_frame_ring_begin(&ring, &ops), "the frame after begins");
    check(waits == before + 1, "the other slot still waits");
    ++live;
    sys_frame_ring_end(&ring, &fences[6]);
    check(sys_frame_ring_begin(&ring, &ops), "the lap over the empty slot begins");
    check(waits == before + 1, "an empty slot is not waited on");
    sys_frame_ring_end(&ring, &fences[7]);
    ++live;

    /* A failed wait still frees the fence and reports it. */
    fail_wait = 1;
    const int released_before = releases;
    check(!sys_frame_ring_begin(&ring, &ops) && releases == released_before + 1, "a failed wait is reported and freed");
    fail_wait = 0;

    /* readiness: an empty slot, a ring that cannot ask, an unfinished fence and a finished one */
    SysFrameRing probe = {{NULL}, 0};
    const SysFrameRingOps asking = {wait_fence, release_fence, NULL, fence_done};
    check(sys_frame_ring_ready(&probe, &asking), "an empty slot is ready");
    probe.slot[0] = &fences[0];
    check(sys_frame_ring_ready(&probe, &ops), "a ring that cannot ask is always ready");
    done = 0;
    check(!sys_frame_ring_ready(&probe, &asking), "an unfinished fence is not ready");
    done = 1;
    check(sys_frame_ring_ready(&probe, &asking), "a finished fence is ready");
    probe.slot[0] = NULL;

    sys_frame_ring_clear(&ring, &ops);
    check(live == 0, "a clear frees every fence still held");
    check(ring.slot[0] == NULL && ring.slot[1] == NULL && ring.next == 0, "a clear empties the ring");
    sys_frame_ring_clear(&ring, &ops);
    check(live == 0, "a second clear frees nothing twice");
    if (failures)
        return EXIT_FAILURE;
    puts("sys_frame_ring: ok");
    return EXIT_SUCCESS;
}
