/* SPDX-License-Identifier: GPL-3.0-or-later */
/* sys_os: the operating system calls the game makes, with no thread of its own.
 *
 * The game runs on the caller's stack. The frame driver (n64c_frame) lets it run by calling the game tick once for every
 * message waiting in the game's scheduler queue, and the native tasks (Sys_TaskCreate) run one step for every message in
 * their queues. A receive on an empty queue does not park a thread: it runs the native tasks and moves the virtual clock to
 * the next device event or timer until a message arrives, so a wait costs game time as it did on the console and costs no
 * host thread. A wait that nothing can end is a named stop. */
#include "n64c_internal.h"
#include "n64c_memory.h"
#include "n64c_guestq.h"
#include "boot_system.h"
#include "sys_wake.h"
#include "../os/n64c_host.h"
#include "../../code/debug/dbg_hook.h"
#include "../../code/input/in_si.h"
#include <errno.h>
#include <fenv.h>
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* A native task: what a guest thread was whose whole body is "wait for a message, handle it, loop". It has the thread's id,
 * priority and state, so osStartThread, osSetThreadPri and the run order treat it as the thread it replaces, but it has no
 * stack: each message is one call of step. The step must not block. */
typedef struct NativeTask {
    OSThread *os;
    OSMesgQueue *queue;
    void (*step)(void *, unsigned, void *);
    void *arg;
    int started;
#if __SIZEOF_POINTER__ > 4
    u32 pin_token; /* guest-domain pin when the OSThread lives outside RDRAM */
#endif
} NativeTask;
enum { MAX_TASKS = 32, WAIT_ROUNDS = 7200 };
static NativeTask tasks[MAX_TASKS];
static int task_count;
static NativeTask *native_active;  /* the task whose step is running: nothing it calls may block */
static int native_async;           /* the running step opted in to requests that do not wait */
static unsigned native_misses;     /* the requests it issued without waiting */
static int native_restart;         /* the step asked its task to park the message and run it again */
static unsigned native_steps;      /* messages native tasks have handled */
static int page_wait;              /* a step's pages_ready answered no and the step has not read that yet */

/* The game: the one context that takes TLB misses. The pager sees it as the thread that faulted (osGetCurrFaultedThread). */
static OSThread game_record;
#if __SIZEOF_POINTER__ > 4
static u32 game_pin;
#endif
static OSMesgQueue *tick_queue;    /* the queue the game's scheduler messages arrive in */
static void (*tick_fn)(void);      /* the game, called once for each message in tick_queue */
static int tick_forced;            /* the game has not run yet: its first call is owed */
static int game_depth;             /* inside the game tick or a native step */
static int halted;                 /* a stop ended the run: nothing runs again until n64c_sched_reset */
static jmp_buf escape;
static int escape_armed;
static int fault_pending;          /* a TLB miss of the game waits for the pager's osStartThread */
static OSThread *faulted_thread;
static struct { OSMesgQueue *mq; OSMesg msg; } events[OS_NUM_EVENTS];
/* One active CPU/RCP mask for the cooperative native machine. Masked hardware events latch once; they are not a backlog of
 * host messages. */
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
/* Guest time is kept in nanoseconds and the game reads Count as floor(ns * 3 / 64). clock_ns is the nanosecond the clock
 * stands at for the instant clock_now names: a retrace, a timer or Compare at the floor of its tick, an AI buffer end at
 * the first nanosecond whose Count reaches it, an RSP or SI completion its exact offset from the nanosecond it was
 * started at. So a retrace at 781250 ticks reads 781249. */
static OSTime clock_ns;
static OSTime ns_floor(OSTime t) { return t * 64 / 3; }
static OSTime ns_ceil(OSTime t) { return (t * 64 + 2) / 3; }
static OSTime count_of(OSTime ns) { return ns * 3 / 64; }
/* Device events on the one clock, each fired once the clock reaches its time, earliest first (arming order breaks a tie):
 * each audio buffer finishing, the serial interface's DMA, the next VI retrace and the RSP tasks in flight. The SI and the
 * VI have a fixed slot (re-arming replaces); an AI buffer end and an RSP completion each take a free slot. */
enum { DEV_SI, DEV_VI, DEV_FIXED, DEV_SLOTS = 16, DEV_AI = -1 };
typedef struct {
    int armed;
    OSTime at;
    OSTime at_ns;
    unsigned long seq;
    void (*due)(void);
    void (*due_arg)(void *);
    void *arg;
} DevEvent;
static DevEvent devs[DEV_SLOTS];
static unsigned long dev_seq;
/* A game that keeps reading the clock without leaving its tick is waiting on it (a delay or a fault handler's watchdog
 * loop). Count moves only when the driver advances it, so each read after a full retrace worth of reads at a frozen clock
 * advances it by one spin step, and due timers fire. */
enum {
    SPIN_STEP_TICKS = 48,
    SPIN_POLL_BUDGET = (OS_CPU_COUNTER / OS_VI_GUEST_HZ) / SPIN_STEP_TICKS
};
static unsigned clock_polls;
static int clock_spinning;

/* A task's slot is kept in its OSThread's context as slot + 1, never a host pointer, so guest RAM is the same every run. */
static NativeTask *task_of(OSThread *t)
{
    u32 slot;
    if (!t) return NULL;
    memcpy(&slot, t->context, sizeof slot);
    return slot && slot <= (u32)task_count ? &tasks[slot - 1] : NULL;
}

/* ---- message queues ---- */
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
} GuestMqWait;
enum { GUEST_MQ_CAP = 128 };
static GuestMqWait guest_mq_waits[GUEST_MQ_CAP];
static int guest_mq_wait_count;
/* The record of a guest queue, made when the game created it (n64c_guest_osCreateMesgQueue): a queue with no record is a
 * host layout queue. A full table is a named stop. */
static GuestMqWait *guest_mq_wait_for(void *mq, int create)
{
    for (int i = 0; i < guest_mq_wait_count; i++)
        if (guest_mq_waits[i].mq == mq) return &guest_mq_waits[i];
    if (!create) return NULL;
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
    return w;
}
void n64c_guest_release_queue(void *mq)
{
    GuestMqWait *w = guest_mq_wait_for(mq, 0);
    if (w) *w = (GuestMqWait){0};
}
static int is_guest_mq(const void *mq)
{
    return mq != NULL && guest_mq_wait_for((void *)mq, 0) != NULL;
}
int n64c_mesg_queue_is_guest(const void *mq) { return is_guest_mq(mq); }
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
    GuestMqWait *w = guest_mq_wait_for(mq, 1);
    if (w) w->host_slots = buf;
}
#endif
void osCreateMesgQueue(OSMesgQueue *mq, OSMesg *buf, s32 count)
{
#if __SIZEOF_POINTER__ > 4
    /* A host layout queue: the game creates its own through n64c_guest_osCreateMesgQueue. A guest queue that stood at this
     * address (a stack the game has left) is gone, and its record with it. */
    n64c_guest_release_queue(mq);
#endif
    memset(mq, 0, sizeof *mq);
    mq->msgCount = count;
    mq->msg = buf;
}
/* How many messages wait in a queue of either layout. */
static s32 queue_valid(OSMesgQueue *mq)
{
#if __SIZEOF_POINTER__ > 4
    if (is_guest_mq(mq)) return ((N64cGuestMesgQueue *)mq)->validCount;
#endif
    return mq->validCount;
}
static s32 queue_capacity(OSMesgQueue *mq)
{
#if __SIZEOF_POINTER__ > 4
    if (is_guest_mq(mq)) return ((N64cGuestMesgQueue *)mq)->msgCount;
#endif
    return mq->msgCount;
}

/* ---- running what is runnable, and waiting ---- */
static int step_task(NativeTask *n)
{
    OSMesgQueue *mq = n->queue;
    OSMesg msg;
    u32 word = 0;
#if __SIZEOF_POINTER__ > 4
    const int guest_queue = is_guest_mq(mq);
#else
    const int guest_queue = 1;
#endif
    native_active = n;
    game_depth++;
    n->os->state = OS_STATE_RUNNING;
    const s32 got = n64c_sched_recv(mq, &msg, guest_queue ? &word : NULL);
    if (got == 0 && !guest_queue) {
        word = n64c_guest_word(msg.ptr);
        if (!word && (uintptr_t)msg.ptr <= UINT32_MAX) word = (u32)(uintptr_t)msg.ptr;
    }
    if (got == 0) {
        n->step(msg.ptr, word, n->arg);
        native_async = 0; /* the opt in lasts one step */
        native_misses = 0;
        native_steps++;
    }
    n->os->state = OS_STATE_WAITING;
    game_depth--;
    native_active = NULL;
    return got == 0;
}
/* Every started task with a message waiting runs one step per message, the highest priority first, until none has one. */
static int run_native_tasks(void)
{
    int ran = 0;
    for (;;) {
        NativeTask *best = NULL;
        for (int i = 0; i < task_count; i++) {
            NativeTask *n = &tasks[i];
            if (!n->started || queue_valid(n->queue) <= 0) continue;
            if (!best || n->os->priority > best->os->priority) best = n;
        }
        if (!best || Sys_WakeRequested()) break;
        ran += step_task(best);
    }
    return ran;
}
static int next_due(OSTime *at)
{
    int found = 0;
    OSTime best = 0;
    if (timers) {
        best = timers->value;
        found = 1;
    }
    for (int i = 0; i < DEV_SLOTS; i++)
        if (devs[i].armed && (!found || devs[i].at < best)) {
            best = devs[i].at;
            found = 1;
        }
    *at = best;
    return found;
}
/* The game and the native tasks run on one stack of the guest stack range (os/n64c_host.h), so the host addresses the game
 * stores in guest RAM (pointers to its locals) are guest words. The floating point environment the game leaves is the one
 * it finds on the next call. */
static void (*stack_job)(void);
static int on_stack;
static fenv_t game_env;
static int game_env_ready;
static void stack_entry(void *unused)
{
    (void)unused;
    if (game_env_ready) fesetenv(&game_env);
    stack_job();
    fegetenv(&game_env);
    game_env_ready = 1;
}
static void on_game_stack(void (*job)(void))
{
    if (on_stack) {
        job();
        return;
    }
    stack_job = job;
    on_stack = 1;
    n64c_host_run_on_stack(n64c_host_guest_stack(0, N64C_GUEST_STACK_BYTES, N64C_GUEST_STACK_SLOT, N64C_GUEST_STACK_GUARD),
                           N64C_GUEST_STACK_BYTES, stack_entry, NULL);
    on_stack = 0;
}
static void (*wait_hook)(void);
static int retrace_seen; /* a VI retrace fired since the last look */
static int tasks_ran;
static void wait_job(void *unused)
{
    (void)unused;
    wait_hook();
}
static void run_tasks_job(void) { tasks_ran = run_native_tasks(); }
/* One round of waiting: the native tasks run, else the clock moves to the next thing due. 0 when nothing can happen. */
static int pump_once(void)
{
    on_game_stack(run_tasks_job);
    if (tasks_ran) return 1;
    OSTime at;
    if (!next_due(&at)) return 0;
    n64c_clock_advance_to(at > clock_now ? at : clock_now);
    if (retrace_seen) {
        /* A retrace passed while the game waits. The host owes the window and the sound a turn at every one, as it had them
         * when the game was a thread that blocked and the host went on. */
        retrace_seen = 0;
        if (wait_hook) {
            if (on_stack) n64c_host_call_on_caller(wait_job, NULL);
            else wait_hook();
        }
    }
    return 1;
}
static _Noreturn void leave_run(void)
{
    if (escape_armed) longjmp(escape, 1);
    abort();
}
/* Wait until ready(mq) holds. A native step may not wait; a wait that nothing can end is a named stop. Returns 0, or -1 when
 * a quit was asked outside a run. */
static int wait_for(OSMesgQueue *mq, int need_space)
{
    for (int rounds = 0;; rounds++) {
        const s32 valid = queue_valid(mq);
        if (need_space ? valid < queue_capacity(mq) : valid > 0) return 0;
        if (native_active) n64c_memory_stop("native-task-step-blocked");
        if (Sys_WakeRequested()) {
            if (escape_armed) leave_run();
            return -1;
        }
        if (rounds >= WAIT_ROUNDS || !pump_once()) n64c_memory_stop(need_space ? "mesg-send-wait" : "mesg-recv-wait");
    }
}
/* The messages themselves, with no waiting: the queue is known to have room or a message. */
static void put(OSMesgQueue *mq, OSMesg msg, int jam)
{
#if __SIZEOF_POINTER__ > 4
    if (is_guest_mq(mq)) {
        N64cGuestMesgQueue *gmq = (N64cGuestMesgQueue *)mq;
        GuestMqWait *gw = guest_mq_wait_for(mq, 1);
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
        return;
    }
#endif
    if (jam) {
        mq->first = (mq->first + mq->msgCount - 1) % mq->msgCount;
        mq->msg[mq->first] = msg;
    } else
        mq->msg[(mq->first + mq->validCount) % mq->msgCount] = msg;
    mq->validCount++;
}
static s32 send(OSMesgQueue *mq, OSMesg msg, s32 flag, int jam)
{
    if (queue_valid(mq) >= queue_capacity(mq)) {
        if (flag == OS_MESG_NOBLOCK) return -1;
        if (wait_for(mq, 1) != 0) return -1;
    }
    put(mq, msg, jam);
    /* A blocking handoff from the game releases the consumer before the producer can reuse its data.
     * A task posting to another task is already in the dispatch loop and must not recurse. */
    if (flag == OS_MESG_BLOCK && game_depth && !native_active) {
        for (int i = 0; i < task_count; ++i) {
            if (tasks[i].started && tasks[i].queue == mq) {
                run_native_tasks();
                break;
            }
        }
    }
    return 0;
}
s32 osSendMesg(OSMesgQueue *mq, OSMesg msg, s32 flag) { return send(mq, msg, flag, 0); }
s32 osJamMesg(OSMesgQueue *mq, OSMesg msg, s32 flag) { return send(mq, msg, flag, 1); }
/* One message out of a queue that has one: its host value, and its guest word when asked. */
static void take(OSMesgQueue *mq, OSMesg *host_msg, u32 *guest_msg)
{
#if __SIZEOF_POINTER__ > 4
    if (is_guest_mq(mq)) {
        N64cGuestMesgQueue *gmq = (N64cGuestMesgQueue *)mq;
        GuestMqWait *gw = guest_mq_wait_for(mq, 1);
        u32 *slots = (gw && gw->host_slots) ? gw->host_slots : (u32 *)guest_pointer(gmq->msg);
        u32 word = (slots && gmq->msgCount > 0) ? slots[gmq->first] : 0;
        if (guest_msg) *guest_msg = word;
        if (host_msg) {
            void *p = guest_pointer(word);
            host_msg->ptr = p ? p : (void *)(uintptr_t)word;
        }
        if (gmq->msgCount > 0) gmq->first = (gmq->first + 1) % gmq->msgCount;
        gmq->validCount--;
        return;
    }
#endif
    OSMesg m = mq->msg[mq->first];
    if (host_msg) *host_msg = m;
    if (guest_msg) {
#if __SIZEOF_POINTER__ > 4
        *guest_msg = mesg_word(m.ptr);
#else
        *guest_msg = m.data32;
#endif
    }
    mq->first = (mq->first + 1) % mq->msgCount;
    mq->validCount--;
}
/* A receive that never waits: -1 when the queue is empty. */
s32 n64c_sched_recv(OSMesgQueue *mq, OSMesg *host_msg, u32 *guest_msg)
{
    if (queue_valid(mq) <= 0) return -1;
    take(mq, host_msg, guest_msg);
    return 0;
}
static s32 recv_mesg(OSMesgQueue *mq, OSMesg *host_msg, u32 *guest_msg, s32 flag)
{
    if (queue_valid(mq) <= 0) {
        if (flag == OS_MESG_NOBLOCK) return -1;
        if (wait_for(mq, 0) != 0) return -1;
    }
    take(mq, host_msg, guest_msg);
    return 0;
}
s32 osRecvMesg(OSMesgQueue *mq, OSMesg *msg, s32 flag) { return recv_mesg(mq, msg, NULL, flag); }
s32 n64c_guest_osRecvMesg(OSMesgQueue *mq, u32 *msg, s32 flag) { return recv_mesg(mq, NULL, msg, flag); }

/* ---- events and the interrupt mask ---- */
void osSetEventMesg(u32 event, OSMesgQueue *mq, OSMesg msg)
{
    if (event < OS_NUM_EVENTS) {
        events[event].mq = mq;
        events[event].msg = msg;
    }
}
static void deliver_pending(void)
{
    for (;;) {
        u32 event;
        for (event = 0; event < OS_NUM_EVENTS; event++)
            if ((pending_events & (1u << event)) && interrupt_enabled(event)) break;
        if (event == OS_NUM_EVENTS) return;
        pending_events &= ~(1u << event);
        OSMesgQueue *mq = events[event].mq;
        OSMesg msg = events[event].msg;
        OSTime now = clock_now;
        if (event == OS_EVENT_VI) Boot_DisplayNotify();
        if (event == OS_EVENT_COUNTER) n64c_clock_advance_to(now);
        if (mq) osSendMesg(mq, msg, OS_MESG_NOBLOCK);
    }
}
void n64c_event_post(u32 event)
{
    if (event >= OS_NUM_EVENTS) return;
    pending_events |= 1u << event;
    deliver_pending();
}
OSIntMask osSetIntMask(OSIntMask mask)
{
    OSIntMask previous = interrupt_mask;
    interrupt_mask = mask & OS_IM_ALL;
    deliver_pending();
    return previous;
}
u32 n64c_int_disable(void)
{
    u32 previous = interrupt_mask & 1u;
    interrupt_mask &= ~1u;
    return previous;
}
void n64c_int_restore(u32 mask)
{
    interrupt_mask = (interrupt_mask & ~1u) | (mask & 1u);
    deliver_pending();
}

/* ---- TLB misses ---- */
enum { CONTEXT_CAUSE = 0x100, CONTEXT_BADVADDR = 0x104, FLAG_FAULT = 2 }; /* __OSThreadContext offsets, OS_FLAG_FAULT */
OSThread *osGetCurrFaultedThread(void) { return faulted_thread; }
/* The game took a TLB miss. Its context records the cause and address, OS_EVENT_FAULT is posted, and the pager's tasks run
 * until osStartThread resumes the game. Returns 0, with nothing changed, outside the game or when no queue receives
 * OS_EVENT_FAULT or the pager never answers. */
int n64c_sched_fault(u32 cause, u32 badvaddr)
{
    if (game_depth <= 0 || native_active) return 0;
    OSMesgQueue *mq = events[OS_EVENT_FAULT].mq;
    OSMesg msg = events[OS_EVENT_FAULT].msg;
    if (!mq) {
        fprintf(stderr, "n64c: TLB miss at 0x%08x not serviced: no OS_EVENT_FAULT queue is set\n", (unsigned)badvaddr);
        return 0;
    }
    OSThread *t = &game_record;
    memcpy(t->context + CONTEXT_CAUSE, &cause, sizeof cause);
    memcpy(t->context + CONTEXT_BADVADDR, &badvaddr, sizeof badvaddr);
    t->state = OS_STATE_STOPPED;
    t->flags |= FLAG_FAULT;
    faulted_thread = t;
    fault_pending = 1;
    osSendMesg(mq, msg, OS_MESG_NOBLOCK);
    for (int rounds = 0; fault_pending; rounds++) {
        if (rounds >= WAIT_ROUNDS || !pump_once()) {
            fault_pending = 0;
            t->state = OS_STATE_RUNNING;
            t->flags &= ~FLAG_FAULT;
            fprintf(stderr, "n64c: TLB miss at 0x%08x not serviced: the pager did not answer\n", (unsigned)badvaddr);
            return 0;
        }
    }
    return 1;
}
/* A native task step cannot take a TLB miss: it has no context the fault can stop. It asks for the page instead, as the
 * game would have faulted on it: the same fault record on the task's own thread record and the same message to the fault
 * queue, which the pager answers by reading the page and mapping it. The step then goes on without the page and looks again
 * later by probing the TLB. Returns 0 when no step is running or no fault queue is set. */
int Sys_TaskRequestPage(u32 address)
{
    NativeTask *n = native_active;
    OSMesgQueue *mq = events[OS_EVENT_FAULT].mq;
    OSMesg msg = events[OS_EVENT_FAULT].msg;
    if (!n || !mq) return 0;
    OSThread *t = n->os;
    const u32 cause = 2u << 2; /* TLBL: a load */
    memcpy(t->context + CONTEXT_CAUSE, &cause, sizeof cause);
    memcpy(t->context + CONTEXT_BADVADDR, &address, sizeof address);
    t->flags |= FLAG_FAULT;
    faulted_thread = t;
    osSendMesg(mq, msg, OS_MESG_NOBLOCK);
    return 1;
}

/* ---- threads: the native tasks, and what is left of the thread calls ---- */
void osCreateThread(OSThread *t, OSId id, void (*entry)(void *), void *arg, void *sp, OSPri pri)
{
    (void)entry;
    (void)arg;
    (void)sp;
    memset(t, 0, sizeof *t);
    t->id = id;
    t->priority = pri;
    t->state = OS_STATE_STOPPED;
}
void Sys_TaskCreate(OSThread *t, OSId id, OSPri pri, OSMesgQueue *mq, void (*step)(void *, unsigned, void *), void *arg)
{
    if (task_count == MAX_TASKS) n64c_memory_stop("native-task-table-full");
    NativeTask *n = &tasks[task_count++];
    memset(t, 0, sizeof *t);
    t->id = id;
    t->priority = pri;
    t->state = OS_STATE_STOPPED;
    *n = (NativeTask){.os = t, .queue = mq, .step = step, .arg = arg};
    u32 slot = (u32)task_count;
    memcpy(t->context, &slot, sizeof slot);
#if __SIZEOF_POINTER__ > 4
    if (n64c_guest_word(t) == 0)
        n->pin_token = guest_pin(t);
#endif
}
/* Restartable decoders. A step may opt in with Sys_TaskAsync(1). While it is on, a request for a resource the step would
 * otherwise wait for is issued without waiting and noted with Sys_TaskMiss. The step then asks to be run again with
 * Sys_TaskRestart, and its task parks the message until a completion resumes it. */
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
int Sys_TaskTakePageWait(void)
{
    const int was = page_wait;
    page_wait = 0;
    return was;
}
/* Are the pager mapped pages of [start, start + bytes) all in? Outside a native step the answer is always yes, since the game
 * takes its own misses. In a step the first page that is not mapped is asked of the pager, once, and the answer is no: the
 * step leaves the read for a later run. Addresses of the cached segments need no mapping. */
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
unsigned Sys_TaskSkips(void) { return 0; }
unsigned Sys_TaskSteps(void) { return native_steps; }
/* The boot census (boot/trace.c) notes the first thread start; absent when it is not linked. */
void osStartThread(OSThread *t)
{
    if (Dbg_TraceEvent) Dbg_TraceEvent("first thread start");
    if (t == &game_record) {
        /* The pager has answered the game's miss. */
        t->state = OS_STATE_RUNNING;
        t->flags &= ~FLAG_FAULT;
        fault_pending = 0;
        return;
    }
    NativeTask *n = task_of(t);
    if (!n) n64c_memory_stop("guest-thread-start");
    if (t->flags & FLAG_FAULT) {
        /* The pager has answered a page request the task's step made (Sys_TaskRequestPage). A thread would resume now, so
         * the task gets a resume message: the all ones word, which its step knows. */
        t->flags &= ~FLAG_FAULT;
        if (n->queue) osSendMesg(n->queue, (OSMesg){.data32 = UINT32_MAX}, OS_MESG_NOBLOCK);
    }
    n->started = 1;
    if (t->state == OS_STATE_STOPPED) t->state = OS_STATE_WAITING;
}
void osSetThreadPri(OSThread *t, OSPri pri)
{
    OSThread *tt = t ? t : (native_active ? native_active->os : &game_record);
    tt->priority = pri;
}
OSId osGetThreadId(OSThread *t) { return t ? t->id : (native_active ? native_active->os->id : (game_depth > 0 ? 1 : 0)); }
void osYieldThread(void) {}
OSThread *n64c_running_thread(void)
{
    if (native_active) return native_active->os;
    return game_depth > 0 ? &game_record : NULL;
}

/* ---- virtual clock and timers ---- */
/* libultra osSetTimer: a zero countdown means the first expiry is one interval away, not now. Cartridge_RunReadWorkerRev1
 * arms its 0xDEADBEEF tick as (0, 3750000). */
void osSetTimer(OSTimer *t, OSTime countdown, OSTime interval, OSMesgQueue *mq, OSMesg msg)
{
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
        fprintf(stderr, "sys-os: more than %d active timers\n", MAX_TIMERS);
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
}
s32 osStopTimer(OSTimer *t)
{
    for (HostTimer **p = &timers; *p; p = &(*p)->next)
        if ((*p)->handle == t) {
            HostTimer *ht = *p;
            *p = ht->next;
            ht->active = 0;
            ht->next = NULL;
            return 0;
        }
    return -1;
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
OSTime osGetTime(void)
{
    if (game_depth > 0 && (clock_spinning || ++clock_polls > SPIN_POLL_BUDGET)) {
        clock_spinning = 1;
        n64c_clock_advance_to(clock_now + SPIN_STEP_TICKS);
    }
    return count_of(clock_ns);
}
OSTime n64c_clock_now(void) { return clock_now; }
/* An event started now and due d ticks on: it is scheduled at the start's nanosecond plus d's. */
static OSTime ns_after_now(OSTime t) { return t >= clock_now ? clock_ns + ns_floor(t - clock_now) : ns_floor(t); }
static void dev_arm(int slot, OSTime t, int kind, void (*due)(void), void (*due_arg)(void *), void *arg)
{
    OSTime ns = kind == DEV_VI ? ns_floor(t) : ns_after_now(t);
    devs[slot] = (DevEvent){1, t, ns, dev_seq++, due, due_arg, arg};
}
void n64c_clock_arm_si(OSTime t, void (*due)(void)) { dev_arm(DEV_SI, t, DEV_SI, due, NULL, NULL); }
void n64c_clock_arm_vi(OSTime t, void (*due)(void)) { dev_arm(DEV_VI, t, DEV_VI, due, NULL, NULL); }
/* An event in the first free slot at nanosecond ns: ns_ceil for an AI buffer end, else the offset from now. */
static void dev_pool(OSTime t, int kind, void (*due)(void), void (*due_arg)(void *), void *arg)
{
    for (int i = DEV_FIXED; i < DEV_SLOTS; i++)
        if (!devs[i].armed) {
            devs[i] = (DevEvent){1, t, kind == DEV_AI ? ns_ceil(t) : ns_after_now(t), dev_seq++, due, due_arg, arg};
            return;
        }
    fprintf(stderr, "sys-os: more than %d device events in flight\n", DEV_SLOTS - DEV_FIXED);
    abort();
}
void n64c_clock_arm_ai(OSTime t, void (*due)(void)) { dev_pool(t, DEV_AI, due, NULL, NULL); }
void n64c_clock_schedule(OSTime t, void (*due)(void *), void *arg) { dev_pool(t, DEV_FIXED, NULL, due, arg); }
int n64c_clock_si_armed(void) { return devs[DEV_SI].armed; }
OSTime n64c_clock_now_ns(void) { return clock_ns; }
/* The clock in nanoseconds, read changing nothing: for the diagnostic entry trace (boot/trace.c). */
__attribute__((no_instrument_function)) unsigned long long n64c_clock_peek_ns(void)
{
    return clock_ns;
}
void n64c_clock_advance_to(OSTime t)
{
    for (;;) {
        if (Sys_WakeRequested()) return;
        HostTimer *due = timers && timers->value <= t ? timers : NULL;
        /* A device event is due, earliest first. It runs before any timer that falls due later; at the same tick the one
         * armed first runs first. */
        int best = -1;
        for (int i = 0; i < DEV_SLOTS; i++)
            if (devs[i].armed && devs[i].at <= t &&
                (best < 0 || devs[i].at < devs[best].at || (devs[i].at == devs[best].at && devs[i].seq < devs[best].seq)))
                best = i;
        if (best >= 0 &&
            (!due || devs[best].at < due->value || (devs[best].at == due->value && devs[best].seq < due->seq))) {
            DevEvent e = devs[best];
            devs[best].armed = 0;
            if (best == DEV_VI) retrace_seen = 1;
            clock_jump_ns(e.at, e.at_ns);
            if (e.due) e.due(); else e.due_arg(e.arg);
            continue;
        }
        if (due && !interrupt_enabled(OS_EVENT_COUNTER)) {
            pending_events |= 1u << OS_EVENT_COUNTER;
            clock_jump(t);
            return;
        }
        if (due) {
            timers = due->next;
            clock_jump(due->value);
            OSMesgQueue *mq = due->mq;
            OSMesg msg = due->msg;
            /* Reloaded from the Count of the expiry's own instant, not of the late service of a masked Counter: no expiry
             * is lost or shifted. */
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
            osSendMesg(mq, msg, OS_MESG_NOBLOCK);
            continue;
        }
        clock_jump(t);
        return;
    }
}

/* ---- the game tick ---- */
/* The game is called once for every message in queue, and once first when Sys_OsStartGame says it has not run yet. */
void Sys_OsSetTick(OSMesgQueue *queue, void (*tick)(void))
{
    tick_queue = queue;
    tick_fn = tick;
    memset(&game_record, 0, sizeof game_record);
    game_record.id = 1;
    game_record.state = OS_STATE_RUNNING;
#if __SIZEOF_POINTER__ > 4
    if (n64c_guest_word(&game_record) == 0 && !game_pin)
        game_pin = guest_pin(&game_record);
#endif
}
void Sys_OsStartGame(void) { tick_forced = 1; }
static int tick_ready(void)
{
    return tick_fn && (tick_forced || (tick_queue && queue_valid(tick_queue) > 0));
}
static int round_progress;
/* One round on the game stack: the native tasks, then the game for one message. */
static void round_job(void)
{
    if (setjmp(escape)) {
        game_depth = 0;
        native_active = NULL;
        escape_armed = 0;
        round_progress = 0;
        return;
    }
    escape_armed = 1;
    int progress = run_native_tasks() != 0;
    if (!halted && !Sys_WakeRequested() && tick_ready()) {
        tick_forced = 0;
        game_depth++;
        tick_fn();
        game_depth--;
        progress = 1;
    }
    escape_armed = 0;
    round_progress = progress;
}
void Sys_OsSetWaitHook(void (*fn)(void)) { wait_hook = fn; }
/* Host driver: run the game and the native tasks until none has anything waiting. */
void n64c_sched_run_idle(void)
{
    if (halted || Sys_WakeRequested()) return;
    clock_polls = 0;
    clock_spinning = 0;
    retrace_seen = 0;
    for (;;) {
        round_progress = 0;
        on_game_stack(round_job);
        if (!round_progress || halted || Sys_WakeRequested()) break;
    }
}
void n64c_sched_run_on_host(void (*fn)(void *), void *arg)
{
    if (on_stack) n64c_host_call_on_caller(fn, arg);
    else fn(arg);
}
/* The game ends the run where it stands: control leaves the tick for good, nothing runs again until n64c_sched_reset. */
void n64c_sched_halt(void)
{
    halted = 1;
    if (game_depth > 0) leave_run();
    abort();
}
int n64c_sched_halted(void) { return halted; }
int n64c_sched_on_guest(void) { return game_depth > 0; }
int n64c_sched_alive(void) { return tick_fn != NULL && !halted; }
uint32_t n64c_sched_waiting(void) { return tick_fn && !halted && !tick_ready() ? 1u : 0u; }
void n64c_sched_reset(void)
{
#if __SIZEOF_POINTER__ > 4
    for (int i = 0; i < task_count; i++)
        if (tasks[i].pin_token) n64c_guest_unpin(tasks[i].pin_token);
    if (game_pin) n64c_guest_unpin(game_pin);
    game_pin = 0;
#endif
    memset(tasks, 0, sizeof tasks);
    task_count = 0;
    native_active = NULL;
    native_async = 0;
    native_misses = 0;
    native_restart = 0;
    native_steps = 0;
    page_wait = 0;
    memset(&game_record, 0, sizeof game_record);
    tick_queue = NULL;
    tick_fn = NULL;
    tick_forced = 0;
    wait_hook = NULL;
    retrace_seen = 0;
    game_depth = 0;
    halted = 0;
    escape_armed = 0;
    fault_pending = 0;
    faulted_thread = NULL;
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
}
u32 osVirtualToPhysical(void *p) { return n64c_memory_physical(p); }
