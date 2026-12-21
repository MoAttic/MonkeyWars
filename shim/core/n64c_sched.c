/* SPDX-License-Identifier: GPL-3.0-or-later */
/* n64c_sched: message queues, guest threads and the virtual clock.
 * Adapter for the sm64-port "produce_one_frame" pattern: every guest thread is a host thread, but exactly one
 * runs at a time. The baton goes to the highest-priority runnable thread (FIFO within a priority) whenever the
 * running one blocks, yields, or wakes a higher-priority thread. The host driver owns the baton when no guest
 * thread is runnable, which is how a frame ends. All state is behind one mutex; there is no timeslicing. */
#include "n64c_internal.h"
#include "n64c_memory.h"
#include "n64c_guestq.h"
#include "n64c_system.h"
#include "n64c_wake.h"
#include "../os/n64c_host.h"
#include "../../code/debug/native_hook.h"
#include "../../code/input/native_si.h"
#include <pthread.h>
#include <errno.h>
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef struct HostThread {
    OSThread *os;
    pthread_t th;
    pthread_cond_t cv;
    jmp_buf exit;              /* return to the host entry without unwinding guest frames */
    void (*entry)(void *);
    void *arg;
    int created, finished;
    int faulted;                /* stopped by a CPU fault until osStartThread resumes it */
    int idle;                   /* the running thread set its own priority to 0: parked off the run queue */
    int slot;                   /* index in all_threads and of its fixed stack */
    struct HostThread *runnext; /* run queue link */
    OSThread *qnext;            /* wait-queue link (avoids pointer-width dependence in OSThread) */
    OSThread **wqueue;          /* wait-queue head this thread is blocked on */
    int native;                 /* a native task: no host thread and no stack. Its steps run on the dispatching thread */
    OSMesgQueue *nqueue;        /* the queue a native task takes its messages from */
    void (*nstep)(void *, unsigned, void *); /* what a native task does with one message: the message, its guest word, the argument */
    void *narg;
#if __SIZEOF_POINTER__ > 4
    u32 pin_token;              /* guest-domain pin when OSThread lives outside RDRAM */
#endif
} HostThread;

static pthread_mutex_t big = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t host_cv = PTHREAD_COND_INITIALIZER;
static HostThread *runq;           /* sorted: priority descending, FIFO within */
static HostThread *baton;          /* NULL: host owns it */
static HostThread *all_threads[64];
static int n_threads;
static int quitting;
static int preempting;             /* the baton moves because a thread outranks the runner: that is not the host's turn */
static int frame_due;              /* a retrace fired inside guest time: the host owes the window a present before the guest runs on */
static int halted;                 /* a guest thread stopped the run: nothing is dispatched any more */
static HostThread *native_active;  /* the native task whose step is running: nothing it calls may block */
static int native_async;           /* the running step opted in to requests that do not wait */
static unsigned native_misses;     /* the requests it issued without waiting */
static int native_restart;         /* the step asked its task to park the message and run it again */
static unsigned native_skips;      /* host dispatches that left a runnable native task for a guest thread to run */
static unsigned native_steps;      /* messages native tasks have handled */
static struct {
    void (*fn)(void *);
    void *arg;
    HostThread *waiter;
} host_call;                       /* synchronous host-thread trampoline requested by the running guest thread */
static pthread_key_t self_key;
static pthread_once_t key_once = PTHREAD_ONCE_INIT;
static struct { OSMesgQueue *mq; OSMesg msg; } events[OS_NUM_EVENTS];
/* One active CPU/RCP mask for the cooperative native machine. Masked hardware
 * events latch once; they are not a backlog of host messages. */
static OSIntMask interrupt_mask = OS_IM_ALL;
static u32 pending_events;
static const OSIntMask event_masks[OS_NUM_EVENTS] = {
    [OS_EVENT_SW1] = 0x101u, [OS_EVENT_SW2] = 0x201u,
    [OS_EVENT_CART] = 0x801u, [OS_EVENT_COUNTER] = 0x8001u,
    [OS_EVENT_SP] = OS_IM_SP, [OS_EVENT_SI] = OS_IM_SI,
    [OS_EVENT_AI] = OS_IM_AI, [OS_EVENT_VI] = OS_IM_VI,
    [OS_EVENT_PI] = OS_IM_PI, [OS_EVENT_DP] = OS_IM_DP,
    [OS_EVENT_SP_BREAK] = OS_IM_SP, [OS_EVENT_PRENMI] = 0x1001u
};
static int interrupt_enabled(u32 event)
{
    return (interrupt_mask & event_masks[event]) == event_masks[event];
}
enum { MAX_TIMERS = 64 };
typedef struct HostTimer {
    int active;
    OSTimer *handle;
    struct HostTimer *next;
    unsigned long seq;
    OSTime interval, value;
    OSMesgQueue *mq;
    OSMesg msg;
} HostTimer;
static HostTimer timer_pool[MAX_TIMERS];
static HostTimer *timers;          /* sorted by value (absolute due time) */
static OSTime clock_now;           /* the virtual clock in Count ticks (46.875 MHz) */
/* The oracle keeps guest time in nanoseconds and the guest reads Count as floor(ns * 3 / 64) (ultramodern timer.cpp
 * time_now, CT64 audio_sdl.cpp ticks_now). clock_ns is the nanosecond the oracle stands at for the instant clock_now
 * names: a retrace, a timer or Compare at the floor of its tick (vi_time_ns, ticks_to_ns), an AI buffer end at the
 * first nanosecond whose Count reaches it (audio_sdl.cpp tick_ns), an RSP or SI completion its exact offset from the
 * nanosecond it was started at. So a retrace at 781250 ticks reads 781249, as on the oracle. */
static OSTime clock_ns;
static OSTime ns_floor(OSTime t) { return t * 64 / 3; }
static OSTime ns_ceil(OSTime t) { return (t * 64 + 2) / 3; }
static OSTime count_of(OSTime ns) { return ns * 3 / 64; }
/* Device events on the one clock, each fired once the clock reaches its time, earliest first (arming order breaks a
 * tie): each audio buffer finishing, the serial interface's DMA, the next VI retrace and the RSP tasks in flight.
 * The SI and the VI have a fixed slot (re-arming replaces); an AI buffer end and an RSP completion each take a free
 * slot, as the oracle's vclock_schedule queues one event per call and never replaces one. */
enum { DEV_SI, DEV_VI, DEV_FIXED, DEV_SLOTS = 16, DEV_AI = -1 };
typedef struct {
    int armed;
    OSTime at;
    OSTime at_ns; /* the oracle's nanosecond for this event (clock_ns) */
    unsigned long seq;
    void (*due)(void);
    void (*due_arg)(void *);
    void *arg;
} DevEvent;
static DevEvent devs[DEV_SLOTS];
static unsigned long dev_seq;
/* A guest thread that keeps reading the clock without giving up the CPU is waiting on it (a delay or a fault
 * handler's watchdog loop). On the console Count runs on regardless; here it moves only when the host advances
 * it, and the spinning thread keeps the host from running by holding the baton, so the loop would never end.
 *
 * Each loop pass of a guest clock wait costs N64C_SPIN_STEP_TICKS Count ticks (48 ticks = 96 R4300i CPU cycles =
 * 1024 ns exact in ns_floor/count_of arithmetic). Once a baton holder performs a full VI retrace worth of
 * uninterrupted clock reads at a frozen clock (N64C_SPIN_POLL_BUDGET = (OS_CPU_COUNTER / OS_VI_GUEST_HZ) / N64C_SPIN_STEP_TICKS),
 * it is spinning on the clock and each further read advances Count by N64C_SPIN_STEP_TICKS so due timers fire. */
enum {
    N64C_SPIN_STEP_TICKS = 48,
    N64C_SPIN_POLL_BUDGET = (OS_CPU_COUNTER / OS_VI_GUEST_HZ) / N64C_SPIN_STEP_TICKS
};
static unsigned clock_polls;       /* uninterrupted clock reads by the baton holder at a frozen clock */
static int clock_spinning;         /* 1 once the baton holder reached N64C_SPIN_POLL_BUDGET without progress */
static void (*trace_sink)(const char *, void *);
static void *trace_user;

static void key_init(void) { pthread_key_create(&self_key, NULL); }
static HostThread *self(void) { pthread_once(&key_once, key_init); return pthread_getspecific(self_key); }
/* The guest-visible context holds slot + 1 (0: never created), never a host pointer, so guest RAM is the same
 * every run. */
static HostThread *hostof(OSThread *t) { u32 slot; memcpy(&slot, t->context, sizeof slot); return slot ? all_threads[slot - 1] : NULL; }
/* Each slot runs on its own stack in one range below the guest windows where the OS allows (os/n64c_host.h), so host
 * addresses the game stores in guest RAM (pointers to its locals) are guest words and do not depend on host allocation
 * order or ASLR. main reserves the range before any driver loads (n64c_host_guest_stack_reserve). */
#define STACK_BYTES N64C_GUEST_STACK_BYTES
#define STACK_SLOT N64C_GUEST_STACK_SLOT

static void *slot_stack(int slot) { return n64c_host_guest_stack(slot, STACK_BYTES, STACK_SLOT, N64C_GUEST_STACK_GUARD); }
static void trace(const char *what, OSThread *t)
{
    if (!trace_sink)
        return;
    char line[96];
    snprintf(line, sizeof line, "%s %d", what, t ? (int)t->id : -1);
    trace_sink(line, trace_user);
}

static void runq_insert(HostThread *h)
{
    HostThread **p = &runq;
    while (*p && (*p)->os->priority >= h->os->priority)
        p = &(*p)->runnext;
    h->runnext = *p;
    *p = h;
    h->os->state = OS_STATE_RUNNABLE;
}
static void runq_remove(HostThread *h)
{
    for (HostThread **p = &runq; *p; p = &(*p)->runnext)
        if (*p == h) {
            *p = h->runnext;
            return;
        }
}
static s32 recv_mesg_for(HostThread *waiter, OSMesgQueue *mq, OSMesg *host_msg, u32 *guest_msg, s32 flag);
#if __SIZEOF_POINTER__ > 4
static int is_guest_mq(const void *mq);
#endif
/* Run a native task: every message in its queue, one step each, on the thread that is dispatching. Lock held on entry and on
 * return. A step never blocks (a blocking call inside one is a named stop), so the task needs no stack of its own. After
 * each step a runnable thread of higher priority takes over, as it would have taken over a thread of the same priority
 * woken by the step's last send. */
static void run_native_task(HostThread *n)
{
    n->os->state = OS_STATE_RUNNING;
    baton = NULL; /* nobody holds the baton while a step runs, so nothing a step wakes preempts it */
    native_active = n;
    /* A guest word is asked for only on a guest queue. A host queue holds host pointers that no word names. */
#if __SIZEOF_POINTER__ > 4
    const int guest_queue = is_guest_mq(n->nqueue);
#else
    const int guest_queue = 1;
#endif
    for (;;) {
        OSMesg msg;
        u32 word = 0;
        pthread_mutex_unlock(&big);
        const s32 got = recv_mesg_for(n, n->nqueue, &msg, guest_queue ? &word : NULL, OS_MESG_BLOCK);
        if (got == 0 && !guest_queue) {
            word = n64c_guest_word(msg.ptr);
            if (!word && (uintptr_t)msg.ptr <= UINT32_MAX) word = (u32)(uintptr_t)msg.ptr;
        }
        if (got == 0) {
            n->nstep(msg.ptr, word, n->narg);
            native_async = 0; /* the opt in lasts one step */
            native_misses = 0;
            native_steps++;
        }
        pthread_mutex_lock(&big);
        /* A step that ran a call on the host driver was handed the baton back when the call ended. The
         * dispatching thread is not running its own code, so the baton is nobody's again, as it is while a step runs. */
        if (baton != NULL && baton == self()) baton = NULL;
        if (got != 0) break; /* its queue is empty: it waits on it now */
        if (n64c_wake_requested() || quitting) {
            runq_insert(n);
            break;
        }
        if (runq && runq->os->priority > n->os->priority) {
            runq_insert(n);
            break;
        }
    }
    native_active = NULL;
}
/* Is a thread with a stack of its own runnable? A native task runs on the dispatching thread's stack, which must be a guest
 * thread's: the host driver's stack lies outside the guest address range. Lock held. */
static int runq_has_guest_thread(void)
{
    for (HostThread *t = runq; t; t = t->runnext)
        if (!t->native) return 1;
    return 0;
}
/* Give the baton to the best runnable thread (or the host). Lock held. */
static void dispatch(void)
{
    HostThread *n = NULL;
    for (;;) {
        /* A retrace or quit wake returns the baton to the host cleanly between guest steps. */
        n = NULL;
        if (!n64c_wake_requested() && !(frame_due && !preempting)) {
            HostThread **p = &runq;
            /* The host driver cannot run a native task: it passes over one and leaves it runnable. */
            while (*p && (*p)->native && !self()) {
                native_skips++;
                p = &(*p)->runnext;
            }
            n = *p;
            if (n) *p = n->runnext;
        }
        if (!n || !n->native) break;
        run_native_task(n);
    }
    preempting = 0;
    clock_polls = 0;
    clock_spinning = 0;
    if (n) {
        n->os->state = OS_STATE_RUNNING;
        baton = n;
        pthread_cond_signal(&n->cv);
    } else {
        baton = NULL;
        pthread_cond_signal(&host_cv);
    }
}
/* Wait until this host thread owns the baton. Lock held. */
static void wait_baton(HostThread *h)
{
    while (baton != h && !quitting)
        pthread_cond_wait(&h->cv, &big);
    if (quitting) {
        pthread_mutex_unlock(&big);
        longjmp(h->exit, 1);
    }
}
static void *thread_main(void *p)
{
    HostThread *h = p;
    pthread_once(&key_once, key_init);
    pthread_setspecific(self_key, h);
    /* Guest stacks can contain instrumented return trampolines or fault-recovery frames.
     * pthread_exit forces a host unwind through them. End the guest at this boundary instead,
     * then return normally so pthread cleanup runs on the host entry frame. */
    if (setjmp(h->exit))
        return NULL;
    pthread_mutex_lock(&big);
    wait_baton(h);
    pthread_mutex_unlock(&big);
    n64c_fpu_thread_start();
    h->entry(h->arg);
    pthread_mutex_lock(&big);
    h->finished = 1;
    h->os->state = OS_STATE_STOPPED;
    trace("exit", h->os);
    dispatch();
    pthread_mutex_unlock(&big);
    return NULL;
}
/* Called by the running guest thread (lock held) after it queued itself somewhere: switch away and wait. */
static void switch_away(HostThread *h)
{
    dispatch();
    wait_baton(h);
}
/* The caller is already on the run queue and gave way to a higher priority: the preemption completes at once. */
static void preempt_away(HostThread *h)
{
    preempting = 1;
    switch_away(h);
}
/* Make t runnable; if it outranks the caller, the caller yields the baton to it. Lock held. */
static void wake(HostThread *t)
{
    HostThread *cur = self();
    runq_insert(t);
    if (cur && baton == cur && !cur->faulted && t->os->priority > cur->os->priority) {
        runq_insert(cur);
        preempt_away(cur);
    }
}
static void thread_enqueue(OSThread **q, OSThread *t)
{
    while (*q && (*q)->priority >= t->priority)
        q = &hostof(*q)->qnext;
    HostThread *ht = hostof(t);
    ht->qnext = *q;
    *q = t;
    ht->wqueue = q;
}
static OSThread *thread_pop(OSThread **q)
{
    OSThread *t = *q;
    if (t) {
        HostThread *ht = hostof(t);
        *q = ht->qnext;
        ht->qnext = NULL;
        ht->wqueue = NULL;
    }
    return t;
}
#if __SIZEOF_POINTER__ > 4
typedef struct {
    u32 mtqueue;
    u32 fullqueue;
    s32 validCount;
    s32 first;
    s32 msgCount;
    u32 msg;
} N64cGuestMesgQueue;
_Static_assert(sizeof(N64cGuestMesgQueue) == 24, "guest OSMesgQueue is 24 bytes");
typedef struct {
    void *mq;
    u32 *host_slots;
    OSThread *mtqueue;
    OSThread *fullqueue;
} GuestMqWait;
enum { GUEST_MQ_CAP = 128 };
static GuestMqWait guest_mq_waits[GUEST_MQ_CAP];
static int guest_mq_wait_count;
/* The record of a guest queue, made when the game created it (n64c_guest_osCreateMesgQueue): a queue with no record is a
 * host layout queue. A full table is a named stop, not a queue that cannot block. */
static GuestMqWait *guest_mq_wait_for(void *mq, int create)
{
    for (int i = 0; i < guest_mq_wait_count; i++)
        if (guest_mq_waits[i].mq == mq) return &guest_mq_waits[i];
    if (!create) return NULL;
    /* Sleeping threads keep pointers into this array. Reuse holes without moving a live queue. */
    for (int i = 0; i < guest_mq_wait_count; ++i) {
        if (!guest_mq_waits[i].mq) {
            guest_mq_waits[i].mq = mq;
            return &guest_mq_waits[i];
        }
    }
    if (guest_mq_wait_count == GUEST_MQ_CAP) n64c_memory_stop("mesg-wait-table-full");
    GuestMqWait *w = &guest_mq_waits[guest_mq_wait_count++];
    w->mq = mq;
    w->host_slots = NULL;
    w->mtqueue = NULL;
    w->fullqueue = NULL;
    return w;
}
void n64c_guest_release_queue(void *mq)
{
    pthread_mutex_lock(&big);
    GuestMqWait *w = guest_mq_wait_for(mq, 0);
    if (w) {
        if (w->mtqueue || w->fullqueue) n64c_memory_stop("mesg-queue-still-waiting");
        *w = (GuestMqWait){0};
    }
    pthread_mutex_unlock(&big);
}
static int is_guest_mq(const void *mq)
{
    return mq != NULL && guest_mq_wait_for((void *)mq, 0) != NULL;
}
int n64c_mesg_queue_is_guest(const void *mq)
{
    pthread_mutex_lock(&big);
    const int guest = is_guest_mq(mq);
    pthread_mutex_unlock(&big);
    return guest;
}
/* The word a message carries into a guest queue slot: the guest word of a guest object, else the message value itself (a
 * message is often a small integer held in a pointer). A host pointer too wide for a word has neither, and is named. */
static u32 mesg_word(const void *ptr)
{
    const u32 word = n64c_guest_word(ptr);
    if (word) return word;
    if ((uint64_t)(uintptr_t)ptr > UINT32_MAX) n64c_memory_stop("mesg-host-pointer");
    return (u32)(uintptr_t)ptr;
}
void n64c_guest_osCreateMesgQueue(void *mq, u32 *buf, s32 count)
{
    N64cGuestMesgQueue *gmq = (N64cGuestMesgQueue *)mq;
    memset(gmq, 0, sizeof *gmq);
    gmq->msgCount = count;
    gmq->msg = n64c_guest_word(buf);
    pthread_mutex_lock(&big);
    GuestMqWait *w = guest_mq_wait_for(mq, 1);
    if (w) {
        w->host_slots = buf;
        w->mtqueue = NULL;
        w->fullqueue = NULL;
    }
    pthread_mutex_unlock(&big);
}
#endif
void osCreateMesgQueue(OSMesgQueue *mq, OSMesg *buf, s32 count)
{
#if __SIZEOF_POINTER__ > 4
    /* A host layout queue: the game creates its own through n64c_guest_osCreateMesgQueue. A guest queue that stood at this
     * address (a stack the guest has left) is gone, and its record with it. */
    n64c_guest_release_queue(mq);
#endif
    memset(mq, 0, sizeof *mq);
    mq->msgCount = count;
    mq->msg = buf;
}
static s32 send(OSMesgQueue *mq, OSMesg msg, s32 flag, int jam)
{
    HostThread *cur = self();
    pthread_mutex_lock(&big);
#if __SIZEOF_POINTER__ > 4
    if (is_guest_mq(mq)) {
        N64cGuestMesgQueue *gmq = (N64cGuestMesgQueue *)mq;
        GuestMqWait *gw = guest_mq_wait_for(mq, 1);
        while (gmq->validCount >= gmq->msgCount) {
            if (flag == OS_MESG_NOBLOCK || !cur || !gw) {
                pthread_mutex_unlock(&big);
                return -1;
            }
            if (native_active) n64c_memory_stop("native-task-step-blocked");
            cur->os->state = OS_STATE_WAITING;
            thread_enqueue(&gw->fullqueue, cur->os);
            gmq->fullqueue = n64c_guest_word(gw->fullqueue);
            trace("block-send", cur->os);
            switch_away(cur);
        }
        u32 *slots = (gw && gw->host_slots) ? gw->host_slots : (u32 *)guest_pointer(gmq->msg);
        u32 word = mesg_word(msg.ptr);
        if (slots && gmq->msgCount > 0) {
            if (jam) {
                gmq->first = (gmq->first + gmq->msgCount - 1) % gmq->msgCount;
                slots[gmq->first] = word;
            } else {
                slots[(gmq->first + gmq->validCount) % gmq->msgCount] = word;
            }
        }
        gmq->validCount++;
        OSThread *w = gw ? thread_pop(&gw->mtqueue) : NULL;
        if (gw) gmq->mtqueue = n64c_guest_word(gw->mtqueue);
        if (w) wake(hostof(w));
        pthread_mutex_unlock(&big);
        return 0;
    }
#endif
    while (mq->validCount >= mq->msgCount) {
        if (flag == OS_MESG_NOBLOCK || !cur) {
            pthread_mutex_unlock(&big);
            return -1;
        }
        if (native_active) n64c_memory_stop("native-task-step-blocked");
        cur->os->state = OS_STATE_WAITING;
        thread_enqueue(&mq->fullqueue, cur->os);
        trace("block-send", cur->os);
        switch_away(cur);
    }
    if (jam) {
        mq->first = (mq->first + mq->msgCount - 1) % mq->msgCount;
        mq->msg[mq->first] = msg;
    } else
        mq->msg[(mq->first + mq->validCount) % mq->msgCount] = msg;
    mq->validCount++;
    OSThread *w = thread_pop(&mq->mtqueue);
    if (w)
        wake(hostof(w));
    pthread_mutex_unlock(&big);
    return 0;
}
s32 osSendMesg(OSMesgQueue *mq, OSMesg msg, s32 flag) { return send(mq, msg, flag, 0); }
s32 osJamMesg(OSMesgQueue *mq, OSMesg msg, s32 flag) { return send(mq, msg, flag, 1); }
/* waiter: a native task asking for its next message. It is queued as a waiter and the call returns -2 at once, with no
 * thread switch. NULL is the calling guest thread, which blocks as before. */
static s32 recv_mesg_for(HostThread *waiter, OSMesgQueue *mq, OSMesg *host_msg, u32 *guest_msg, s32 flag)
{
    HostThread *cur = waiter ? waiter : self();
    pthread_mutex_lock(&big);
#if __SIZEOF_POINTER__ > 4
    if (is_guest_mq(mq)) {
        N64cGuestMesgQueue *gmq = (N64cGuestMesgQueue *)mq;
        GuestMqWait *gw = guest_mq_wait_for(mq, 1);
        while (gmq->validCount == 0) {
            if (flag == OS_MESG_NOBLOCK || !cur || !gw) {
                pthread_mutex_unlock(&big);
                return -1;
            }
            if (native_active && !waiter) n64c_memory_stop("native-task-step-blocked");
            cur->os->state = OS_STATE_WAITING;
            thread_enqueue(&gw->mtqueue, cur->os);
            gmq->mtqueue = n64c_guest_word(gw->mtqueue);
            trace("block-recv", cur->os);
            if (waiter) {
                pthread_mutex_unlock(&big);
                return -2;
            }
            switch_away(cur);
        }
        u32 *slots = (gw && gw->host_slots) ? gw->host_slots : (u32 *)guest_pointer(gmq->msg);
        u32 word = (slots && gmq->msgCount > 0) ? slots[gmq->first] : 0;
        if (guest_msg) *guest_msg = word;
        if (host_msg) {
            void *p = guest_pointer(word);
            host_msg->ptr = p ? p : (void *)(uintptr_t)word;
        }
        if (gmq->msgCount > 0) gmq->first = (gmq->first + 1) % gmq->msgCount;
        gmq->validCount--;
        OSThread *w = gw ? thread_pop(&gw->fullqueue) : NULL;
        if (gw) gmq->fullqueue = n64c_guest_word(gw->fullqueue);
        if (w) wake(hostof(w));
        pthread_mutex_unlock(&big);
        return 0;
    }
#endif
    while (mq->validCount == 0) {
        if (flag == OS_MESG_NOBLOCK || !cur) {
            pthread_mutex_unlock(&big);
            return -1;
        }
        if (native_active && !waiter) n64c_memory_stop("native-task-step-blocked");
        cur->os->state = OS_STATE_WAITING;
        thread_enqueue(&mq->mtqueue, cur->os);
        trace("block-recv", cur->os);
        if (waiter) {
            pthread_mutex_unlock(&big);
            return -2;
        }
        switch_away(cur);
    }
    OSMesg m = mq->msg[mq->first];
    if (host_msg)
        *host_msg = m;
    if (guest_msg) {
#if __SIZEOF_POINTER__ > 4
        *guest_msg = mesg_word(m.ptr);
#else
        *guest_msg = m.data32;
#endif
    }
    mq->first = (mq->first + 1) % mq->msgCount;
    mq->validCount--;
    OSThread *w = thread_pop(&mq->fullqueue);
    if (w)
        wake(hostof(w));
    pthread_mutex_unlock(&big);
    return 0;
}
static s32 recv_mesg_impl(OSMesgQueue *mq, OSMesg *host_msg, u32 *guest_msg, s32 flag)
{
    return recv_mesg_for(NULL, mq, host_msg, guest_msg, flag);
}
s32 osRecvMesg(OSMesgQueue *mq, OSMesg *msg, s32 flag)
{
    return recv_mesg_impl(mq, msg, NULL, flag);
}
s32 n64c_guest_osRecvMesg(OSMesgQueue *mq, u32 *msg, s32 flag)
{
    return recv_mesg_impl(mq, NULL, msg, flag);
}
void osSetEventMesg(u32 event, OSMesgQueue *mq, OSMesg msg)
{
    if (event < OS_NUM_EVENTS) {
        pthread_mutex_lock(&big);
        events[event].mq = mq;
        events[event].msg = msg;
        pthread_mutex_unlock(&big);
    }
}
static void deliver_pending(void)
{
    for (;;) {
        pthread_mutex_lock(&big);
        u32 event;
        for (event = 0; event < OS_NUM_EVENTS; event++)
            if ((pending_events & (1u << event)) && interrupt_enabled(event)) break;
        if (event == OS_NUM_EVENTS) {
            pthread_mutex_unlock(&big);
            return;
        }
        pending_events &= ~(1u << event);
        OSMesgQueue *mq = events[event].mq;
        OSMesg msg = events[event].msg;
        OSTime now = clock_now;
        pthread_mutex_unlock(&big);
        if (event == OS_EVENT_VI) n64c_vi_interrupt();
        if (event == OS_EVENT_COUNTER) n64c_clock_advance_to(now);
        if (mq) osSendMesg(mq, msg, OS_MESG_NOBLOCK);
    }
}
void n64c_event_post(u32 event)
{
    if (event >= OS_NUM_EVENTS) return;
    pthread_mutex_lock(&big);
    pending_events |= 1u << event;
    if (event == OS_EVENT_VI && self()) frame_due = 1;
    pthread_mutex_unlock(&big);
    deliver_pending();
}
OSIntMask osSetIntMask(OSIntMask mask)
{
    pthread_mutex_lock(&big);
    OSIntMask previous = interrupt_mask;
    interrupt_mask = mask & OS_IM_ALL;
    pthread_mutex_unlock(&big);
    deliver_pending();
    return previous;
}
static OSThread *faulted_thread;
enum { CONTEXT_CAUSE = 0x100, CONTEXT_BADVADDR = 0x104, FLAG_FAULT = 2 }; /* __OSThreadContext offsets, OS_FLAG_FAULT */
OSThread *osGetCurrFaultedThread(void)
{
    pthread_mutex_lock(&big);
    OSThread *t = faulted_thread;
    pthread_mutex_unlock(&big);
    return t;
}
int n64c_sched_fault(u32 cause, u32 badvaddr)
{
    HostThread *h = self();
    if (!h)
        return 0;
    pthread_mutex_lock(&big);
    OSMesgQueue *mq = events[OS_EVENT_FAULT].mq;
    OSMesg msg = events[OS_EVENT_FAULT].msg;
    if (!mq || baton != h) {
        pthread_mutex_unlock(&big);
        fprintf(stderr, "n64c: TLB miss at 0x%08x not serviced: %s\n", (unsigned)badvaddr,
                mq ? "the faulting thread does not hold the CPU" : "no OS_EVENT_FAULT queue is set");
        return 0;
    }
    OSThread *t = h->os;
    memcpy(t->context + CONTEXT_CAUSE, &cause, sizeof cause);
    memcpy(t->context + CONTEXT_BADVADDR, &badvaddr, sizeof badvaddr);
    t->state = OS_STATE_STOPPED;
    t->flags |= FLAG_FAULT;
    h->faulted = 1;
    faulted_thread = t;
    trace("fault", t);
    pthread_mutex_unlock(&big);
    /* The faulted thread keeps the baton while it posts (wake() never requeues it), then gives it away. */
    osSendMesg(mq, msg, OS_MESG_NOBLOCK);
    pthread_mutex_lock(&big);
    if (h->faulted)
        switch_away(h);
    pthread_mutex_unlock(&big);
    return 1;
}
static void thread_limit(void)
{
    fprintf(stderr, "n64c-sched: more than 64 guest threads created\n");
    abort();
}
OSThread *n64c_running_thread(void)
{
    HostThread *h = self();
    return h ? h->os : NULL;
}
void osCreateThread(OSThread *t, OSId id, void (*entry)(void *), void *arg, void *sp, OSPri pri)
{
    (void)sp; /* guest stacks are host stacks */
    HostThread *h = calloc(1, sizeof *h);
    memset(t, 0, sizeof *t);
    t->id = id;
    t->priority = pri;
    t->state = OS_STATE_STOPPED;
    h->os = t;
    h->entry = entry;
    h->arg = arg;
    pthread_cond_init(&h->cv, NULL);
    pthread_mutex_lock(&big);
    if (n_threads == 64)
        thread_limit();
    h->slot = n_threads;
    all_threads[n_threads++] = h;
    pthread_mutex_unlock(&big);
    u32 slot = (u32)h->slot + 1;
    memcpy(t->context, &slot, sizeof slot);
#if __SIZEOF_POINTER__ > 4
    if (n64c_guest_word(t) == 0)
        h->pin_token = guest_pin(t);
#endif
}
/* A native task takes the place of a guest thread whose whole body is "wait for a message, handle it, loop". It has the
 * thread's id, priority and state, so osStartThread, osSetThreadPri and the run order treat it as the thread it replaces,
 * but it has no host thread and no stack: each message is one call of step on whichever guest thread is dispatching. The
 * step must not block. */
void Sys_TaskCreate(OSThread *t, OSId id, OSPri pri, OSMesgQueue *mq, void (*step)(void *, unsigned, void *), void *arg)
{
    HostThread *h = calloc(1, sizeof *h);
    memset(t, 0, sizeof *t);
    t->id = id;
    t->priority = pri;
    t->state = OS_STATE_STOPPED;
    h->os = t;
    h->native = 1;
    h->nqueue = mq;
    h->nstep = step;
    h->narg = arg;
    pthread_cond_init(&h->cv, NULL);
    pthread_mutex_lock(&big);
    if (n_threads == 64)
        thread_limit();
    h->slot = n_threads;
    all_threads[n_threads++] = h;
    pthread_mutex_unlock(&big);
    u32 slot = (u32)h->slot + 1;
    memcpy(t->context, &slot, sizeof slot);
#if __SIZEOF_POINTER__ > 4
    if (n64c_guest_word(t) == 0)
        h->pin_token = guest_pin(t);
#endif
}
/* Restartable decoders. A step may opt in with Sys_TaskAsync(1). While it is on, a request for a resource the step would
 * otherwise wait for is issued without waiting and noted with Sys_TaskMiss. The step then asks to be run again
 * with Sys_TaskRestart, and its task parks the message until a completion resumes it. Only the stepping thread
 * touches these, and no other guest thread runs while a step does. */
int Sys_TaskActive(void) { return native_active != NULL; }
int Sys_TaskAsync(int on)
{
    const int was = native_async;
    native_async = native_active ? on : 0;
    return was;
}
int Sys_TaskAsyncActive(void) { return native_active != NULL && native_async; }
void Sys_TaskMiss(void) { native_misses++; }
unsigned Sys_TaskTakeMisses(void)
{
    const unsigned n = native_misses;
    native_misses = 0;
    return n;
}
void Sys_TaskRestart(void) { native_restart = 1; }
int Sys_TaskTakeRestart(void)
{
    const int r = native_restart;
    native_restart = 0;
    native_async = 0;
    native_misses = 0;
    return r;
}
/* A native task step cannot take a TLB miss: it has no thread the fault can stop. It asks for the page instead, as a thread
 * that took the miss would: the same fault record on the task's own thread record and the same message to the fault queue,
 * which the pager answers by reading the page and mapping it. The step then goes on without the page and looks again
 * later by probing the TLB. Returns 0 when no step is running or no fault queue is set. */
int Sys_TaskRequestPage(u32 address)
{
    pthread_mutex_lock(&big);
    HostThread *n = native_active;
    OSMesgQueue *mq = events[OS_EVENT_FAULT].mq;
    OSMesg msg = events[OS_EVENT_FAULT].msg;
    if (!n || !mq) {
        pthread_mutex_unlock(&big);
        return 0;
    }
    OSThread *t = n->os;
    const u32 cause = 2u << 2; /* TLBL: a load */
    memcpy(t->context + CONTEXT_CAUSE, &cause, sizeof cause);
    memcpy(t->context + CONTEXT_BADVADDR, &address, sizeof address);
    t->flags |= FLAG_FAULT;
    faulted_thread = t;
    trace("fault", t);
    pthread_mutex_unlock(&big);
    osSendMesg(mq, msg, OS_MESG_NOBLOCK);
    return 1;
}
/* Are the pager mapped pages of [start, start + bytes) all in? Outside a native step the answer is always yes, since a
 * thread takes its own misses. In a step the first page that is not mapped is asked of the pager, once, and the answer is
 * no: the step leaves the read for a later run. Addresses of the cached segments need no mapping. */
static int page_wait; /* a step's pages_ready answered no and the step has not read that yet */
int Sys_TaskTakePageWait(void)
{
    const int was = page_wait;
    page_wait = 0;
    return was;
}
int Sys_TaskPagesReady(const void *start, size_t bytes)
{
    static uintptr_t asked;
    if (!native_active || !bytes) return 1;
    const uintptr_t first = (uintptr_t)start;
    for (uintptr_t page = first & ~(uintptr_t)0xFFF; page < first + bytes; page += 0x1000) {
        if (page >= 0x80000000u || n64c_probe_tlb((const void *)page) != UINT32_MAX) continue;
        if (asked != page) {
            asked = page;
            (void)Sys_TaskRequestPage((u32)(page > first ? page : first));
        }
        page_wait = 1;
        return 0;
    }
    asked = 0;
    return 1;
}
unsigned Sys_TaskSkips(void)
{
    pthread_mutex_lock(&big);
    const unsigned n = native_skips;
    pthread_mutex_unlock(&big);
    return n;
}
unsigned Sys_TaskSteps(void)
{
    pthread_mutex_lock(&big);
    const unsigned n = native_steps;
    pthread_mutex_unlock(&big);
    return n;
}
/* The boot census (boot/trace.c) notes the first thread start; absent when it is not linked. */
void osStartThread(OSThread *t)
{
    if (native_trace_event) native_trace_event("first thread start");
    HostThread *h = hostof(t);
    pthread_mutex_lock(&big);
    if (h->native && (t->flags & FLAG_FAULT)) {
        /* The pager has answered a page request the task's step made (Sys_TaskRequestPage). A thread would resume
         * now, so the task gets a resume message: the all ones word, which its step knows. */
        t->flags &= ~FLAG_FAULT;
        OSMesgQueue *queue = h->nqueue;
        pthread_mutex_unlock(&big);
        if (queue) osSendMesg(queue, (OSMesg){.data32 = UINT32_MAX}, OS_MESG_NOBLOCK);
        pthread_mutex_lock(&big);
    }
    if (t->state == OS_STATE_STOPPED && !h->finished) {
        if (!h->created) {
            if (!h->native && n64c_host_guest_thread(&h->th, slot_stack(h->slot), STACK_BYTES, thread_main, h))
                abort(); /* a guest thread the scheduler cannot start has nowhere to run */
            h->created = 1;
        }
        trace("start", t);
        h->faulted = 0;
        wake(h);
    }
    pthread_mutex_unlock(&big);
}
void osSetThreadPri(OSThread *t, OSPri pri)
{
    HostThread *cur = self();
    pthread_mutex_lock(&big);
    OSThread *tt = t ? t : (cur ? cur->os : NULL);
    if (tt) {
        tt->priority = pri;
        HostThread *th = hostof(tt);
        /* OS_PRIORITY_IDLE: a thread that lowers itself to 0 is the console's idle loop. On hardware the retrace
         * interrupt preempts it; here nothing preempts a host thread, so it would hold the baton against the host
         * driver for good and no retrace would be posted. It is parked off the run queue instead (it never has
         * work); raising its priority again makes it runnable. */
        if (th->idle && pri > 0) {
            th->idle = 0;
            runq_insert(th);
            if (cur && baton == cur && th->os->priority > cur->os->priority) {
                runq_insert(cur);
                preempt_away(cur);
            }
            pthread_mutex_unlock(&big);
            return;
        }
        if (pri == 0 && cur && th == cur && baton == cur) {
            cur->idle = 1;
            trace("idle", tt);
            switch_away(cur);
            pthread_mutex_unlock(&big);
            return;
        }
        if (th->idle) {
            pthread_mutex_unlock(&big);
            return;
        }
        if (tt->state == OS_STATE_RUNNABLE) {
            runq_remove(hostof(tt));
            runq_insert(hostof(tt));
        } else if (tt->state == OS_STATE_WAITING && th->wqueue) {
            OSThread **q = th->wqueue;
            for (OSThread **p = q; *p; p = &hostof(*p)->qnext)
                if (*p == tt) {
                    *p = th->qnext;
                    break;
                }
            th->qnext = NULL;
            th->wqueue = NULL;
            thread_enqueue(q, tt);
        }
        /* The running thread yields when someone runnable now outranks it. */
        if (cur && baton == cur && runq && runq->os->priority > cur->os->priority) {
            runq_insert(cur);
            preempt_away(cur);
        }
    }
    pthread_mutex_unlock(&big);
}
OSId osGetThreadId(OSThread *t) { HostThread *c = self(); return t ? t->id : (c ? c->os->id : 0); }
void osYieldThread(void)
{
    HostThread *cur = self();
    if (!cur)
        return;
    pthread_mutex_lock(&big);
    runq_insert(cur);
    trace("yield", cur->os);
    switch_away(cur);
    pthread_mutex_unlock(&big);
}
/* ---- virtual clock and timers ---- */
/* libultra osSetTimer: a zero countdown means the first expiry is one interval away, not now (the oracle's
 * ultramodern timer.cpp keeps the same rule). Cartridge_RunReadWorkerRev1 arms its 0xDEADBEEF tick as (0, 3750000). */
void osSetTimer(OSTimer *t, OSTime countdown, OSTime interval, OSMesgQueue *mq, OSMesg msg)
{
    pthread_mutex_lock(&big);
    HostTimer *ht = NULL;
    for (HostTimer **p = &timers; *p; p = &(*p)->next)
        if ((*p)->handle == t) {
            ht = *p;
            *p = ht->next;
            break;
        }
    if (!ht) {
        for (int i = 0; i < MAX_TIMERS; i++)
            if (!timer_pool[i].active) {
                ht = &timer_pool[i];
                break;
            }
    }
    if (!ht) {
        pthread_mutex_unlock(&big);
        fprintf(stderr, "n64c-sched: more than %d active timers\n", MAX_TIMERS);
        abort();
    }
    ht->active = 1;
    ht->handle = t;
    ht->interval = interval;
    ht->value = count_of(clock_ns) + (countdown != 0 ? countdown : interval);
    ht->mq = mq;
    ht->msg = msg;
    ht->seq = dev_seq++;
#if __SIZEOF_POINTER__ == 4
    t->value = ht->value;
#else
    if (!n64c_guest_word(t))
        t->value = ht->value;
#endif
    HostTimer **p = &timers;
    while (*p && (*p)->value <= ht->value)
        p = &(*p)->next;
    ht->next = *p;
    *p = ht;
    pthread_mutex_unlock(&big);
}
s32 osStopTimer(OSTimer *t)
{
    s32 found = -1;
    pthread_mutex_lock(&big);
    for (HostTimer **p = &timers; *p; p = &(*p)->next)
        if ((*p)->handle == t) {
            HostTimer *ht = *p;
            *p = ht->next;
            ht->active = 0;
            ht->next = NULL;
            found = 0;
            break;
        }
    pthread_mutex_unlock(&big);
    return found;
}
static void clock_jump_ns(OSTime t, OSTime ns)
{
    if (t > clock_now) {
        clock_now = t;
        clock_ns = ns;
        if (!clock_spinning)
            clock_polls = 0;
    }
}
static void clock_jump(OSTime t) { clock_jump_ns(t, ns_floor(t)); }
static OSTime clock_read(void)
{
    HostThread *h = self();
    if (h) {
        pthread_mutex_lock(&big);
        if (baton == h && n64c_wake_requested()) {
            runq_insert(h);
            switch_away(h);
        }
        int spinning = 0;
        OSTime t = 0;
        if (baton == h && (clock_spinning || ++clock_polls > N64C_SPIN_POLL_BUDGET)) {
            clock_spinning = 1;
            spinning = 1;
            t = clock_now + N64C_SPIN_STEP_TICKS;
        }
        pthread_mutex_unlock(&big);
        if (spinning)
            n64c_clock_advance_to(t);
    }
    pthread_mutex_lock(&big);
    OSTime now = count_of(clock_ns);
    pthread_mutex_unlock(&big);
    return now;
}
OSTime osGetTime(void) { return clock_read(); }
OSTime n64c_clock_now(void)
{
    pthread_mutex_lock(&big);
    OSTime now = clock_now;
    pthread_mutex_unlock(&big);
    return now;
}
/* An event started now and due d ticks on: the oracle schedules it at the start's nanosecond plus d's (lock held). */
static OSTime ns_after_now(OSTime t) { return t >= clock_now ? clock_ns + ns_floor(t - clock_now) : ns_floor(t); }
static void dev_arm(int slot, OSTime t, int kind, void (*due)(void), void (*due_arg)(void *), void *arg)
{
    pthread_mutex_lock(&big);
    OSTime ns = kind == DEV_VI ? ns_floor(t) : ns_after_now(t);
    devs[slot] = (DevEvent){1, t, ns, dev_seq++, due, due_arg, arg};
    pthread_mutex_unlock(&big);
}
void n64c_clock_arm_si(OSTime t, void (*due)(void)) { dev_arm(DEV_SI, t, DEV_SI, due, NULL, NULL); }
void n64c_clock_arm_vi(OSTime t, void (*due)(void)) { dev_arm(DEV_VI, t, DEV_VI, due, NULL, NULL); }
/* An event in the first free slot at nanosecond ns: ns_ceil for an AI buffer end, else the offset from now (lock free). */
static void dev_pool(OSTime t, int kind, void (*due)(void), void (*due_arg)(void *), void *arg)
{
    pthread_mutex_lock(&big);
    for (int i = DEV_FIXED; i < DEV_SLOTS; i++)
        if (!devs[i].armed) {
            devs[i] = (DevEvent){1, t, kind == DEV_AI ? ns_ceil(t) : ns_after_now(t), dev_seq++, due, due_arg, arg};
            pthread_mutex_unlock(&big);
            return;
        }
    pthread_mutex_unlock(&big);
    fprintf(stderr, "n64c-sched: more than %d device events in flight\n", DEV_SLOTS - DEV_FIXED);
    abort();
}
void n64c_clock_arm_ai(OSTime t, void (*due)(void)) { dev_pool(t, DEV_AI, due, NULL, NULL); }
void n64c_clock_schedule(OSTime t, void (*due)(void *), void *arg) { dev_pool(t, DEV_FIXED, NULL, due, arg); }
int n64c_clock_si_armed(void)
{
    pthread_mutex_lock(&big);
    int armed = devs[DEV_SI].armed;
    pthread_mutex_unlock(&big);
    return armed;
}
OSTime n64c_clock_now_ns(void)
{
    pthread_mutex_lock(&big);
    OSTime ns = clock_ns;
    pthread_mutex_unlock(&big);
    return ns;
}
/* The clock in nanoseconds, read without the lock and changing nothing: for the diagnostic entry trace (boot/trace.c),
 * whose hook also runs inside shim functions that hold the lock. Racy by design. */
__attribute__((no_instrument_function)) unsigned long long n64c_clock_peek_ns(void)
{
    return clock_ns;
}
void n64c_clock_advance_to(OSTime t)
{
    for (;;) {
        pthread_mutex_lock(&big);
        if (n64c_wake_requested()) {
            pthread_mutex_unlock(&big);
            return;
        }
        HostTimer *due = timers && timers->value <= t ? timers : NULL;
        /* A device event is due, earliest first. It runs before any timer that falls due later; at the same
         * tick the one armed first runs first, as the oracle's vclock_schedule orders by (time, arming order). */
        int best = -1;
        for (int i = 0; i < DEV_SLOTS; i++)
            if (devs[i].armed && devs[i].at <= t &&
                (best < 0 || devs[i].at < devs[best].at || (devs[i].at == devs[best].at && devs[i].seq < devs[best].seq)))
                best = i;
        if (best >= 0 &&
            (!due || devs[best].at < due->value || (devs[best].at == due->value && devs[best].seq < due->seq))) {
            DevEvent e = devs[best];
            devs[best].armed = 0;
            clock_jump_ns(e.at, e.at_ns);
            /* The callback can wake a higher-priority guest before it returns.
             * Its entry budget must start at the event time, not the old clock. */
            pthread_mutex_unlock(&big);
            if (e.due) e.due(); else e.due_arg(e.arg);
            if (!self()) n64c_sched_run_idle();
            continue;
        }
        if (due && !interrupt_enabled(OS_EVENT_COUNTER)) {
            pending_events |= 1u << OS_EVENT_COUNTER;
            clock_jump(t);
            pthread_mutex_unlock(&big);
            return;
        }
        if (due) {
            timers = due->next;
            clock_jump(due->value);
            OSMesgQueue *mq = due->mq;
            OSMesg msg = due->msg;
            /* Reloaded from the Count the oracle reads at the expiry's own instant (timer.cpp arm_timer runs on its timer
             * thread at ticks_to_ns(value)), not at the late service of a masked Counter: no expiry is lost or shifted. */
            if (due->interval) {
                due->value = count_of(ns_floor(due->value)) + due->interval;
                due->seq = dev_seq++;
#if __SIZEOF_POINTER__ == 4
                due->handle->value = due->value;
#else
                if (!n64c_guest_word(due->handle))
                    due->handle->value = due->value;
#endif
                HostTimer **p = &timers;
                while (*p && (*p)->value <= due->value)
                    p = &(*p)->next;
                due->next = *p;
                *p = due;
            } else {
                due->active = 0;
                due->next = NULL;
            }
            pthread_mutex_unlock(&big);
            osSendMesg(mq, msg, OS_MESG_NOBLOCK);
            if (!self()) n64c_sched_run_idle();
            continue;
        }
        clock_jump(t);
        pthread_mutex_unlock(&big);
        return;
    }
}
/* ---- host side ---- */
void n64c_sched_run_on_host(void (*fn)(void *), void *arg)
{
    if (!fn)
        return;
    HostThread *cur = self();
    if (!cur) {
        fn(arg);
        return;
    }
    pthread_mutex_lock(&big);
    host_call.fn = fn;
    host_call.arg = arg;
    host_call.waiter = cur;
    baton = NULL;
    pthread_cond_signal(&host_cv);
    wait_baton(cur);
    /* The host handed the baton back. A native task step on this thread holds none (run_native_task), or a send of the step
     * that wakes a higher priority thread would take the baton from the step's thread and run that thread inside the step. */
    if (native_active)
        baton = NULL;
    pthread_mutex_unlock(&big);
}
/* A native task runs on the thread that is dispatching, and the host driver's stack cannot be that thread. When only native
 * tasks are runnable, this thread wakes the pump: a guest thread whose body is to wait, so that it blocks again at once and
 * the tasks run as it gives up the CPU. */
static OSThread pump_thread;
static OSMesgQueue pump_queue;
static OSMesg pump_slot[1];
static int pump_made;
static void pump_main(void *arg)
{
    (void)arg;
    for (;;) {
        OSMesg message;
        osRecvMesg(&pump_queue, &message, OS_MESG_BLOCK);
    }
}
static int runq_has_native(void)
{
    for (HostThread *t = runq; t; t = t->runnext)
        if (t->native) return 1;
    return 0;
}
/* Lock held on entry and on return. */
static void wake_pump(void)
{
    pthread_mutex_unlock(&big);
    if (!pump_made) {
        pump_made = 1;
        osCreateMesgQueue(&pump_queue, pump_slot, 1);
        osCreateThread(&pump_thread, 99, pump_main, NULL, NULL, 1);
        osStartThread(&pump_thread);
    } else {
        (void)osSendMesg(&pump_queue, (OSMesg){.data32 = 0}, OS_MESG_NOBLOCK);
    }
    pthread_mutex_lock(&big);
}
void n64c_sched_run_idle(void)
{
    pthread_mutex_lock(&big);
    frame_due = 0;
    while ((runq_has_guest_thread() || runq_has_native()) && !halted && !frame_due && !n64c_wake_requested()) {
        if (!runq_has_guest_thread())
            wake_pump();
        dispatch();
        while (baton != NULL || host_call.fn != NULL) {
            if (host_call.fn) {
                void (*fn)(void *) = host_call.fn;
                void *arg = host_call.arg;
                HostThread *waiter = host_call.waiter;
                host_call.fn = NULL;
                host_call.arg = NULL;
                host_call.waiter = NULL;
                pthread_mutex_unlock(&big);
                fn(arg);
                pthread_mutex_lock(&big);
                if (!quitting && !halted && waiter) {
                    baton = waiter;
                    pthread_cond_signal(&waiter->cv);
                }
                continue;
            }
            pthread_cond_wait(&host_cv, &big);
        }
    }
    pthread_mutex_unlock(&big);
}
/* The running guest thread ends the run where it stands: it is parked for good (it never returns, so no
 * value is invented for its caller), the host gets the baton back and no thread is dispatched again until
 * n64c_sched_reset. Only a guest thread may halt. */
void n64c_sched_halt(void)
{
    HostThread *h = self();
    if (!h)
        abort();
    pthread_mutex_lock(&big);
    halted = 1;
    h->os->state = OS_STATE_STOPPED;
    trace("halt", h->os);
    baton = NULL;
    pthread_cond_signal(&host_cv);
    wait_baton(h); /* quitting returns through the host entry boundary */
    abort();
}
int n64c_sched_halted(void)
{
    pthread_mutex_lock(&big);
    int r = halted;
    pthread_mutex_unlock(&big);
    return r;
}
int n64c_sched_on_guest(void) { return self() != NULL; }
int n64c_sched_alive(void)
{
    int n = 0;
    pthread_mutex_lock(&big);
    for (int i = 0; i < n_threads; i++)
        n += all_threads[i]->created && !all_threads[i]->finished;
    pthread_mutex_unlock(&big);
    return n;
}
uint32_t n64c_sched_waiting(void)
{
    uint32_t n = 0;
    pthread_mutex_lock(&big);
    for (int i = 0; i < n_threads; i++)
        n += all_threads[i]->created && !all_threads[i]->finished && all_threads[i]->os->state == OS_STATE_WAITING;
    pthread_mutex_unlock(&big);
    return n;
}
void n64c_sched_trace(void (*sink)(const char *, void *), void *user)
{
    trace_sink = sink;
    trace_user = user;
}
void n64c_sched_reset(void)
{
    pthread_mutex_lock(&big);
    quitting = 1;
    for (int i = 0; i < n_threads; i++)
        pthread_cond_broadcast(&all_threads[i]->cv);
    pthread_mutex_unlock(&big);
    for (int i = 0; i < n_threads; i++) {
        if (all_threads[i]->created && !all_threads[i]->native)
            pthread_join(all_threads[i]->th, NULL);
#if __SIZEOF_POINTER__ > 4
        if (all_threads[i]->pin_token)
            n64c_guest_unpin(all_threads[i]->pin_token);
#endif
        pthread_cond_destroy(&all_threads[i]->cv);
        free(all_threads[i]);
        all_threads[i] = NULL;
    }
    n_threads = 0;
    pump_made = 0;
    quitting = 0;
    halted = 0;
    runq = NULL;
    baton = NULL;
    native_active = NULL;
    native_skips = 0;
    native_steps = 0;
    host_call.fn = NULL;
    host_call.arg = NULL;
    host_call.waiter = NULL;
    memset(timer_pool, 0, sizeof timer_pool);
    timers = NULL;
    clock_now = 0;
    clock_ns = 0;
    clock_polls = 0;
    clock_spinning = 0;
    memset(devs, 0, sizeof devs);
    interrupt_mask = OS_IM_ALL;
    pending_events = 0;
    memset(events, 0, sizeof events);
#if __SIZEOF_POINTER__ > 4
    memset(guest_mq_waits, 0, sizeof guest_mq_waits);
    guest_mq_wait_count = 0;
#endif
    trace_sink = NULL;
}
u32 n64c_int_disable(void)
{
    pthread_mutex_lock(&big);
    u32 previous = interrupt_mask & 1u;
    interrupt_mask &= ~1u;
    pthread_mutex_unlock(&big);
    return previous;
}
void n64c_int_restore(u32 mask)
{
    pthread_mutex_lock(&big);
    interrupt_mask = (interrupt_mask & ~1u) | (mask & 1u);
    pthread_mutex_unlock(&big);
    deliver_pending();
}
u32 osVirtualToPhysical(void *p) { return n64c_memory_physical(p); }
