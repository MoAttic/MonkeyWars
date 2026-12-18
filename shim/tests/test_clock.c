/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The virtual guest clock: it advances only by device events, timers and waits (the oracle charges no work per entry),
 * never by the host or by guest computation; retrace 1 is at time 0 and the rest 60 Hz of guest time. */
#include "../core/n64c_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks;
#define CHECK(x) do { checks++; if (!(x)) { fprintf(stderr, "clock:%d: %s\n", __LINE__, #x); exit(1); } } while (0)

static OSMesgQueue q;
static OSMesg slot[2];
static OSTimer timer;

/* libultra's n64c_cont_init as events on the clock: the 500 ms settle timer (to Count 23437500), then the SI write and
 * read exchanges; once per boot, so a repeat costs nothing. */
enum { SETTLE = 23437500, SI_WRITE = 3000, SI_READ = 12000, SI_PORT = 15000 }; /* 64 us, 256 us, 320 us of Count */
static OSMesgQueue siq;
static OSMesg si_slot[1];
static OSThread cont_thread;
static OSTime cont_done, cont_again;
static int cont_finished;
static void controller(void *arg)
{
    (void)arg;
    u8 bits;
    OSContStatus st[MAXCONTROLLERS];
    n64c_cont_init(&siq, &bits, st);
    cont_done = n64c_clock_now();
    n64c_cont_init(&siq, &bits, st);
    cont_again = n64c_clock_now();
    cont_finished = 1;
}
static void cont_boot(OSTime start)
{
    N64cConfig cfg = {0};
    n64c_init(&cfg);
    if (start) n64c_clock_advance_to(start);
    osCreateMesgQueue(&siq, si_slot, 1);
    osSetEventMesg(OS_EVENT_SI, &siq, (OSMesg){.data32 = 0});
    osCreateThread(&cont_thread, 3, controller, 0, 0, 10);
    osStartThread(&cont_thread);
    cont_finished = 0;
    for (int frame = 0; frame < 60 && !cont_finished; frame++) n64c_frame(); /* idle: the clock jumps to events */
    CHECK(cont_finished);
    n64c_shutdown();
}

/* Events due at the same tick run in the order they were armed, a timer and a device alike (the oracle's vclock_schedule
 * orders by (time, arming order)): at 1.2 s of boot-idle a game timer and the VI fall on one tick, and the poll after
 * it is a retrace earlier on the oracle when the timer armed first runs first. */
static int tie_timer_seen;
static void tie_device(void) { tie_timer_seen = q.validCount; }
static void tie_order(void)
{
    N64cConfig cfg = {0};
    enum { TIE_AT = 100000 };
    n64c_init(&cfg);
    osCreateMesgQueue(&q, slot, 2);
    osSetTimer(&timer, TIE_AT, 0, &q, (OSMesg){.data32 = 1});
    n64c_clock_arm_ai(TIE_AT, tie_device);
    n64c_clock_advance_to(TIE_AT);
    CHECK(tie_timer_seen == 1); /* the timer armed first: its message is queued when the device event runs */
    n64c_shutdown();
    n64c_init(&cfg);
    osCreateMesgQueue(&q, slot, 2);
    n64c_clock_arm_ai(TIE_AT, tie_device);
    osSetTimer(&timer, TIE_AT, 0, &q, (OSMesg){.data32 = 1});
    n64c_clock_advance_to(TIE_AT);
    CHECK(tie_timer_seen == 0); /* the device event armed first runs before the timer */
    CHECK(q.validCount == 1);
    n64c_shutdown();
}

/* Each AI buffer end is its own event, as the oracle's audio_sdl.cpp queue() calls vclock_schedule once per buffer: a
 * second buffer's arming never replaces the first's, so a buffer drained from the FIFO before its event ran still raises
 * its interrupt (the old single slot lost it), and equal ends run in arming order. */
static int ai_runs;
static unsigned ai_log;
static void ai_first(void) { ai_runs++; ai_log = ai_log * 10 + 1; }
static void ai_second(void) { ai_runs++; ai_log = ai_log * 10 + 2; }
static void ai_events(void)
{
    N64cConfig cfg = {0};
    n64c_init(&cfg);
    ai_runs = 0;
    ai_log = 0;
    n64c_clock_arm_ai(1000, ai_first);
    n64c_clock_arm_ai(1000, ai_second);
    n64c_clock_arm_ai(2000, ai_first);
    n64c_clock_advance_to(1000);
    CHECK(ai_runs == 2 && ai_log == 12);
    n64c_clock_advance_to(2000);
    CHECK(ai_runs == 3 && ai_log == 121);
    n64c_shutdown();
}

/* The guest reads Count as the oracle does, floor(ns * 3 / 64) of the nanosecond the instant stands at
 * (ultramodern timer.cpp time_now). Real slice, pp-1p-match poll 12936: g_previousFrameSystemTime (0x80146960) holds
 * 0x289631389 on the oracle and held 0x28963138A on the port, which read the exact tick. */
static int ai_count_ok;
static void ai_at_end(void) { ai_count_ok = osGetTime() == 31; } /* tick 31: ns 662 reads 31 (a timer's ns 661 reads 30) */
static void count_reads(void)
{
    N64cConfig cfg = {0};
    n64c_init(&cfg);
    n64c_clock_advance_to(0x28963138AULL);
    CHECK(n64c_clock_now() == 0x28963138AULL && osGetTime() == 0x289631389ULL);
    n64c_shutdown();
    n64c_init(&cfg);
    n64c_clock_advance_to(781250); /* retrace 2: ns 16666666 (vi_time_ns), Count 781249 */
    CHECK(osGetTime() == 781249 && n64c_clock_now_ns() == 16666666);
    n64c_shutdown();
    n64c_init(&cfg);
    n64c_clock_arm_ai(31, ai_at_end); /* an AI buffer end runs at the first ns whose Count reaches it (tick_ns) */
    n64c_clock_advance_to(31);
    CHECK(ai_count_ok && osGetTime() == 31);
    n64c_shutdown();
    n64c_init(&cfg);
    osCreateMesgQueue(&q, slot, 2);
    osSetTimer(&timer, 10, 10, &q, (OSMesg){.data32 = 1}); /* reloads from the Count read at expiry: 10 -> 19 -> 28 */
    n64c_clock_advance_to(19);
    CHECK(q.validCount == 2 && timer.value == 28);
    n64c_shutdown();
}
int main(void)
{
    N64cConfig cfg = {0};
    n64c_init(&cfg);
    CHECK(n64c_clock_now() == 0 && n64c_clock_now_ns() == 0);
    n64c_shutdown();
    count_reads();
    tie_order();
    ai_events();
    cont_boot(0); /* early: waits out the settle, then both exchanges */
    CHECK(cont_done >= SETTLE + SI_WRITE + SI_READ && (cont_done - SETTLE - SI_WRITE - SI_READ) % SI_PORT == 0);
    CHECK(cont_again == cont_done);
    OSTime early = cont_done - SETTLE;
    cont_boot(30000000); /* late: no settle wait, the same exchanges */
    CHECK(cont_done - 30000000 == early && cont_again == cont_done);
    printf("clock: %u checks passed\n", checks);
    return 0;
}
