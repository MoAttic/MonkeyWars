/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A guest thread blocked on the retrace message (the game thread in SETN64.c does this on its scheduler queue) waits on
 * virtual time only. Nothing is received until the host advances the guest clock, and ten guest seconds of waits cost
 * the host a small fraction of ten wall seconds. So removing the wait would save no wall time. */
#include "../n64c_os.h"
#include "../core/n64c_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL:%d:%s\n", __LINE__, #x); exit(1); } } while (0)
enum { RETRACES = 10 * OS_VI_GUEST_HZ };
static OSThread game;
static OSMesgQueue queue;
static OSMesg slots[8];
static unsigned received;

static void game_thread(void *p)
{
    OSMesg m;
    (void)p;
    for (;;) {
        osRecvMesg(&queue, &m, OS_MESG_BLOCK);
        received++;
    }
}
static long long wall_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long)t.tv_sec * 1000000000ll + t.tv_nsec;
}
int main(void)
{
    N64cConfig cfg = {0};
    OSMesg tag;
    n64c_init(&cfg);
    osCreateMesgQueue(&queue, slots, 8);
    osCreateThread(&game, 1, game_thread, 0, 0, 10);
    osStartThread(&game);
    n64c_run_idle();
    tag.data32 = 0;
    n64c_vi_set_event(&queue, tag, 1);
    /* blocked and idle: running the host scheduler any number of times moves neither the clock nor the thread */
    const OSTime before = n64c_clock_now();
    for (int i = 0; i < 1000; i++) n64c_run_idle();
    CHECK(received == 0 && n64c_clock_now() == before);
    /* every retrace the host advances wakes the thread exactly once, and the clock holds the exact retrace spacing */
    const long long wall_start = wall_ns();
    for (int i = 0; i < RETRACES; i++) n64c_frame();
    const long long wall_used = wall_ns() - wall_start;
    CHECK(received == RETRACES && n64c_vi_retrace_count() == RETRACES);
    CHECK(n64c_clock_now() == (OSTime)(RETRACES - 1) * OS_CPU_COUNTER / OS_VI_GUEST_HZ);
    /* ten guest seconds of blocked waits took far under one wall second */
    CHECK(wall_used < 1000000000ll);
    n64c_shutdown();
    printf("guest_wait: ok\n");
    return 0;
}
