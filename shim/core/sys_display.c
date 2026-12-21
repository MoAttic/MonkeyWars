/* SPDX-License-Identifier: GPL-3.0-or-later */
/* sys_display: what the game sees of the video interface. Retraces are events on the virtual clock at 60 Hz of guest time,
 * retrace 1 at time 0. A buffer the game hands over takes effect at the next retrace, as the hardware latches the origin
 * register. The retrace event goes to the one queue the scheduler named, on every Nth retrace. */
#include "n64c_internal.h"

static struct {
    OSMesgQueue *mq;
    OSMesg msg;
    u32 every;        /* deliver on every Nth retrace */
    u32 remaining;    /* retraces until the next delivery: the countdown, first at retrace 1 */
    u32 retraces;
    int notify_pending;
    void *current, *next;
    int swap_pending;
    int black;
} display;

static void display_due(void);
void Boot_DisplayReset(void)
{
    display.mq = NULL;
    display.every = 1;
    display.remaining = 1;
    display.retraces = 0;
    display.notify_pending = 0;
    display.current = display.next = NULL;
    display.swap_pending = 0;
    display.black = 0;
    n64c_clock_arm_vi(0, display_due);
}
void Boot_DisplaySetEvent(OSMesgQueue *mq, OSMesg msg, u32 retraceCount)
{
    display.mq = mq;
    display.msg = msg;
    display.every = retraceCount ? retraceCount : 1;
}
void Boot_DisplaySwap(void *fb)
{
    display.next = fb;
    display.swap_pending = 1;
}
void Boot_DisplayBlack(u8 active) { display.black = active; }
void *Boot_DisplayCurrent(void) { return display.current; }
void *Boot_DisplayNext(void) { return display.swap_pending ? display.next : display.current; }
u32 Boot_DisplayRetraces(void) { return display.retraces; }
void *Boot_DisplayShown(void) { return display.black ? NULL : display.current; }
/* Absolute time of retrace number n (1-based): (n - 1) / OS_VI_GUEST_HZ s, exact in Count ticks. */
static OSTime retrace_time(u32 n) { return (OSTime)(n - 1) * (OS_CPU_COUNTER / OS_VI_GUEST_HZ); }
OSTime Boot_DisplayNextRetrace(void) { return retrace_time(display.retraces + 1); }
/* The next retrace is armed before this one runs: the message it sends can start a long step. */
static void display_due(void)
{
    n64c_clock_arm_vi(retrace_time(display.retraces + 2), display_due);
    Boot_DisplayRetrace();
}
void Boot_DisplayRetrace(void)
{
    display.retraces++;
    if (display.swap_pending) {
        display.current = display.next;
        display.swap_pending = 0;
    }
    /* Boot_DisplaySetEvent changes the period from the next delivery on, not the phase: count down, then reload. */
    if (--display.remaining == 0) {
        display.notify_pending = 1;
        display.remaining = display.every;
    }
    n64c_event_post(OS_EVENT_VI);
}
void Boot_DisplayNotify(void)
{
    int notify = display.notify_pending;
    display.notify_pending = 0;
    if (notify && display.mq) osSendMesg(display.mq, display.msg, OS_MESG_NOBLOCK);
}
