/* SPDX-License-Identifier: GPL-3.0-or-later */
/* n64c_scsched: the task scheduler the port links in place of the original sample scheduler.
 * Written from the public libultra scheduler contract (a thread that serves one interrupt queue, an audio list
 * and a graphics list, one RSP and one RDP owner, completion messages to the task's queue, a retrace message to
 * every client). The RSP runs inside osSpTaskStartGo here, so a task never yields and no yield path exists.
 * Per-frame game bookkeeping (frame ring, timing statistics, screen-mode checks) is not the scheduler's job;
 * the game attaches it through n64c_sc_set_retrace_hook. */
#include "n64c_internal.h"
#include "n64c_memory.h"
#include "n64c_guestq.h"
#include <string.h>

#define NEEDS_UNITS (OS_SC_NEEDS_RDP | OS_SC_NEEDS_RSP)

static void (*retrace_hook)(void);

static int (*pre_retrace_hook)(void);
static void (*task_hook)(OSSched *, OSScTask *, N64cScTaskEvent);
static void (*prenmi_hook)(OSSched *);
static int (*task_ready_hook)(const OSScTask *);
static void (*command_hook)(OSScTask *);
void n64c_sc_set_retrace_hook(void (*hook)(void)) { retrace_hook = hook; }
void n64c_sc_set_pre_retrace_hook(int (*hook)(void)) { pre_retrace_hook = hook; }
void n64c_sc_set_task_hook(void (*hook)(OSSched *, OSScTask *, N64cScTaskEvent)) { task_hook = hook; }
void n64c_sc_set_prenmi_hook(void (*hook)(OSSched *)) { prenmi_hook = hook; }
void n64c_sc_set_task_ready_hook(int (*hook)(const OSScTask *)) { task_ready_hook = hook; }
void n64c_sc_set_command_hook(void (*hook)(OSScTask *)) { command_hook = hook; }

#if __SIZEOF_POINTER__ == 4
/* The offsets the game's own code addresses. */
_Static_assert(offsetof(OSSched, interruptQueue) == 0x40, "interrupt queue offset");
_Static_assert(offsetof(OSSched, commandQueue) == 0x78, "command queue offset");
_Static_assert(offsetof(OSSched, clientList) == 0x2E0, "client list offset");
_Static_assert(offsetof(OSSched, curRSPTask) == 0x2F4, "RSP owner offset");
_Static_assert(offsetof(OSSched, curRDPTask) == 0x2F8, "RDP owner offset");
_Static_assert(offsetof(OSSched, doAudio) == 0x300, "audio flag offset");
_Static_assert(offsetof(OSScTask, list) == 0x10, "task list offset");
#else
/* LP64 and LLP64: the scheduler is a host object, so its pointer members and their offsets follow the host width. What
 * the guest reads by offset is only the words ahead of the first pointer, and those keep their 32-bit places. The
 * message slots are one host pointer each (n64c_os.h), so the queue stride is the host's. */
_Static_assert(offsetof(OSSched, retraceMsg) == 0, "retrace message offset");
_Static_assert(offsetof(OSSched, prenmiMsg) == 0x20, "pre-NMI message offset");
_Static_assert(offsetof(OSSched, interruptQueue) == 0x40, "interrupt queue offset");
_Static_assert(sizeof(((OSSched *)0)->interruptSlots) == 8 * sizeof(void *), "interrupt slot stride");
_Static_assert(offsetof(OSSched, commandSlots) - offsetof(OSSched, commandQueue) == sizeof(OSMesgQueue),
               "command slots follow their queue");
_Static_assert(offsetof(OSScTask, state) == sizeof(void *), "task state follows the list link");
#endif

#if __SIZEOF_POINTER__ > 4
/* The layout a record has is the one it was tagged with when made (n64c_host_record), not a fact read off where it lies. */
static int is_guest_ptr(const void *p) { return p && !n64c_record_is_host(p); }
static u32 task_type(const OSScTask *t) { return is_guest_ptr(t) ? ((const N64cGuestScTask *)t)->list.type : t->list.type; }
static u32 task_flags(const OSScTask *t) { return is_guest_ptr(t) ? ((const N64cGuestScTask *)t)->flags : t->flags; }
static u32 task_state(const OSScTask *t) { return is_guest_ptr(t) ? ((const N64cGuestScTask *)t)->state : t->state; }
static void task_set_state(OSScTask *t, u32 st) { if (is_guest_ptr(t)) ((N64cGuestScTask *)t)->state = st; else t->state = st; }
static void *task_fb(const OSScTask *t) { return is_guest_ptr(t) ? n64c_guest_pointer(((const N64cGuestScTask *)t)->framebuffer) : t->framebuffer; }
static OSTask *task_list(OSScTask *t) { return is_guest_ptr(t) ? (OSTask *)&((N64cGuestScTask *)t)->list : &t->list; }
static OSMesgQueue *task_msgq(const OSScTask *t) { return is_guest_ptr(t) ? (OSMesgQueue *)n64c_guest_pointer(((const N64cGuestScTask *)t)->msgQ) : t->msgQ; }
static OSMesg task_msg(const OSScTask *t)
{
    if (is_guest_ptr(t)) {
        u32 w = ((const N64cGuestScTask *)t)->msg;
        void *p = n64c_guest_pointer(w);
        return (OSMesg){.ptr = p ? p : (void *)(uintptr_t)w};
    }
    return t->msg;
}
static OSScTask *task_next(const OSScTask *t) { return is_guest_ptr(t) ? (OSScTask *)n64c_guest_pointer(((const N64cGuestScTask *)t)->next) : t->next; }
static void task_set_next(OSScTask *t, OSScTask *n) { if (is_guest_ptr(t)) ((N64cGuestScTask *)t)->next = n64c_guest_word(n); else t->next = n; }
static OSMesgQueue *sched_intq(OSSched *sc) { return is_guest_ptr(sc) ? (OSMesgQueue *)((N64cGuestSched *)sc)->interruptQueue : &sc->interruptQueue; }
static OSMesgQueue *sched_cmdq(OSSched *sc) { return is_guest_ptr(sc) ? (OSMesgQueue *)((N64cGuestSched *)sc)->commandQueue : &sc->commandQueue; }
static OSScTask *sched_cur_rsp(OSSched *sc) { return is_guest_ptr(sc) ? (OSScTask *)n64c_guest_pointer(((N64cGuestSched *)sc)->curRSPTask) : sc->curRSPTask; }
static void sched_set_cur_rsp(OSSched *sc, OSScTask *t) { if (is_guest_ptr(sc)) ((N64cGuestSched *)sc)->curRSPTask = n64c_guest_word(t); else sc->curRSPTask = t; }
static OSScTask *sched_cur_rdp(OSSched *sc) { return is_guest_ptr(sc) ? (OSScTask *)n64c_guest_pointer(((N64cGuestSched *)sc)->curRDPTask) : sc->curRDPTask; }
static void sched_set_cur_rdp(OSSched *sc, OSScTask *t) { if (is_guest_ptr(sc)) ((N64cGuestSched *)sc)->curRDPTask = n64c_guest_word(t); else sc->curRDPTask = t; }
static OSScTask *sched_audio_head(OSSched *sc) { return is_guest_ptr(sc) ? (OSScTask *)n64c_guest_pointer(((N64cGuestSched *)sc)->audioListHead) : sc->audioListHead; }
static OSScTask *sched_gfx_head(OSSched *sc) { return is_guest_ptr(sc) ? (OSScTask *)n64c_guest_pointer(((N64cGuestSched *)sc)->gfxListHead) : sc->gfxListHead; }
static s32 sched_do_audio(OSSched *sc) { return is_guest_ptr(sc) ? ((N64cGuestSched *)sc)->doAudio : sc->doAudio; }
static void sched_set_do_audio(OSSched *sc, s32 v) { if (is_guest_ptr(sc)) ((N64cGuestSched *)sc)->doAudio = v; else sc->doAudio = v; }
#else
static u32 task_type(const OSScTask *t) { return t->list.type; }
static u32 task_flags(const OSScTask *t) { return t->flags; }
static u32 task_state(const OSScTask *t) { return t->state; }
static void task_set_state(OSScTask *t, u32 st) { t->state = st; }
static void *task_fb(const OSScTask *t) { return t->framebuffer; }
static OSTask *task_list(OSScTask *t) { return &t->list; }
static OSMesgQueue *task_msgq(const OSScTask *t) { return t->msgQ; }
static OSMesg task_msg(const OSScTask *t) { return t->msg; }
static OSScTask *task_next(const OSScTask *t) { return t->next; }
static void task_set_next(OSScTask *t, OSScTask *n) { t->next = n; }
static OSMesgQueue *sched_intq(OSSched *sc) { return &sc->interruptQueue; }
static OSMesgQueue *sched_cmdq(OSSched *sc) { return &sc->commandQueue; }
static OSScTask *sched_cur_rsp(OSSched *sc) { return sc->curRSPTask; }
static void sched_set_cur_rsp(OSSched *sc, OSScTask *t) { sc->curRSPTask = t; }
static OSScTask *sched_cur_rdp(OSSched *sc) { return sc->curRDPTask; }
static void sched_set_cur_rdp(OSSched *sc, OSScTask *t) { sc->curRDPTask = t; }
static OSScTask *sched_audio_head(OSSched *sc) { return sc->audioListHead; }
static OSScTask *sched_gfx_head(OSSched *sc) { return sc->gfxListHead; }
static s32 sched_do_audio(OSSched *sc) { return sc->doAudio; }
static void sched_set_do_audio(OSSched *sc, s32 v) { sc->doAudio = v; }
#endif

void osCreateScheduler(OSSched *sc, void *stack, OSPri priority, u8 mode, u8 numFields)
{
    (void)mode;
#if __SIZEOF_POINTER__ > 4
    if (is_guest_ptr(sc)) {
        N64cGuestSched *gsc = (N64cGuestSched *)sc;
        memset(gsc, 0, sizeof *gsc);
        gsc->retraceMsg = 1;
        gsc->prenmiMsg = 4;
        n64c_guest_osCreateMesgQueue(gsc->interruptQueue, gsc->interruptSlots, 8);
        n64c_guest_osCreateMesgQueue(gsc->commandQueue, gsc->commandSlots, 8);
        osCreateViManager(OS_PRIORITY_VIMGR);
        osViSetEvent((OSMesgQueue *)gsc->interruptQueue, N64C_MESG_WORD(N64C_SC_RETRACE_MSG), numFields);
        osSetEventMesg(OS_EVENT_SP, (OSMesgQueue *)gsc->interruptQueue, N64C_MESG_WORD(N64C_SC_SP_DONE_MSG));
        osSetEventMesg(OS_EVENT_DP, (OSMesgQueue *)gsc->interruptQueue, N64C_MESG_WORD(N64C_SC_DP_DONE_MSG));
        osSetEventMesg(OS_EVENT_PRENMI, (OSMesgQueue *)gsc->interruptQueue, N64C_MESG_WORD(N64C_SC_PRENMI_MSG));
        osCreateThread(&gsc->th.thread, 5, n64c_sc_main, sc, stack, priority);
        osStartThread(&gsc->th.thread);
        return;
    }
#endif
    memset(sc, 0, sizeof *sc);
    sc->retraceMsg = 1;
    sc->prenmiMsg = 4;
    osCreateMesgQueue(&sc->interruptQueue, sc->interruptSlots, 8);
    osCreateMesgQueue(&sc->commandQueue, sc->commandSlots, 8);
    osCreateViManager(OS_PRIORITY_VIMGR);
    osViSetEvent(&sc->interruptQueue, N64C_MESG_WORD(N64C_SC_RETRACE_MSG), numFields);
    osSetEventMesg(OS_EVENT_SP, &sc->interruptQueue, N64C_MESG_WORD(N64C_SC_SP_DONE_MSG));
    osSetEventMesg(OS_EVENT_DP, &sc->interruptQueue, N64C_MESG_WORD(N64C_SC_DP_DONE_MSG));
    osSetEventMesg(OS_EVENT_PRENMI, &sc->interruptQueue, N64C_MESG_WORD(N64C_SC_PRENMI_MSG));
    osCreateThread(&sc->th.thread, 5, n64c_sc_main, sc, stack, priority);
    osStartThread(&sc->th.thread);
}

void osScAddClient(OSSched *sc, OSScClient *client, OSMesgQueue *msgQ)
{
    u32 mask = n64c_int_disable();
#if __SIZEOF_POINTER__ > 4
    if (is_guest_ptr(sc)) {
        N64cGuestSched *gsc = (N64cGuestSched *)sc;
        N64cGuestScClient *gc = (N64cGuestScClient *)client;
        gc->msgQ = n64c_guest_word(msgQ);
        gc->next = gsc->clientList;
        gsc->clientList = n64c_guest_word(client);
        n64c_int_restore(mask);
        return;
    }
#endif
    client->msgQ = msgQ;
    client->next = sc->clientList;
    sc->clientList = client;
    n64c_int_restore(mask);
}

void osScRemoveClient(OSSched *sc, OSScClient *client)
{
    u32 mask = n64c_int_disable();
#if __SIZEOF_POINTER__ > 4
    if (is_guest_ptr(sc)) {
        N64cGuestSched *gsc = (N64cGuestSched *)sc;
        u32 target = n64c_guest_word(client);
        u32 *link = &gsc->clientList;
        while (*link && *link != target) {
            N64cGuestScClient *gc = (N64cGuestScClient *)n64c_guest_pointer(*link);
            if (!gc) break;
            link = &gc->next;
        }
        if (*link == target) {
            N64cGuestScClient *gc = (N64cGuestScClient *)client;
            *link = gc->next;
        }
        n64c_int_restore(mask);
        return;
    }
#endif
    OSScClient **link = &sc->clientList;
    while (*link && *link != client)
        link = &(*link)->next;
    if (*link)
        *link = client->next;
    n64c_int_restore(mask);
}

/* The queue a client posts to: submitted tasks wake the scheduler thread through it. */
OSMesgQueue *osScGetCmdQ(OSSched *sc) { return sched_intq(sc); }

/* Queue a task on its list in arrival order; it owes the units its flags name. */
void n64c_sc_append(OSSched *sc, OSScTask *t)
{
    u32 kind = task_type(t);
    task_set_next(t, NULL);
    task_set_state(t, task_flags(t) & NEEDS_UNITS);
#if __SIZEOF_POINTER__ > 4
    if (is_guest_ptr(sc)) {
        N64cGuestSched *gsc = (N64cGuestSched *)sc;
        u32 *head = kind == M_AUDTASK ? &gsc->audioListHead : &gsc->gfxListHead;
        u32 *tail = kind == M_AUDTASK ? &gsc->audioListTail : &gsc->gfxListTail;
        u32 tw = n64c_guest_word(t);
        if (*tail)
            task_set_next((OSScTask *)n64c_guest_pointer(*tail), t);
        else
            *head = tw;
        *tail = tw;
        if (kind == M_AUDTASK)
            gsc->doAudio = 1;
        return;
    }
#endif
    OSScTask **head = kind == M_AUDTASK ? &sc->audioListHead : &sc->gfxListHead;
    OSScTask **tail = kind == M_AUDTASK ? &sc->audioListTail : &sc->gfxListTail;
    if (*tail)
        task_set_next(*tail, t);
    else
        *head = t;
    *tail = t;
    if (kind == M_AUDTASK)
        sc->doAudio = 1;
}

/* Take every task waiting on the command queue. command: the command message's drain, whose tasks the game's command
 * hook sees first (Sched_HandleTaskCommands); the retrace's drain (Sched_HandleRetrace) calls no hook. */
static void drain(OSSched *sc, int command)
{
    OSMesg m;
    while (osRecvMesg(sched_cmdq(sc), &m, OS_MESG_NOBLOCK) == 0)
        if (m.ptr) {
            if (command && command_hook)
                command_hook(m.ptr);
            n64c_sc_append(sc, m.ptr);
        }
}

/* Take the head task. Its next link is left as it was: the cartridge's scheduler (Sched_SelectRunnableTasks) never
 * clears it, so a frame's task keeps naming the task queued behind it until it is appended again (the lockstep
 * compares the game's frame descriptors; sweep.md "scheduler class"). */
static OSScTask *pop_list(OSSched *sc, int audio)
{
#if __SIZEOF_POINTER__ > 4
    if (is_guest_ptr(sc)) {
        N64cGuestSched *gsc = (N64cGuestSched *)sc;
        u32 *head = audio ? &gsc->audioListHead : &gsc->gfxListHead;
        u32 *tail = audio ? &gsc->audioListTail : &gsc->gfxListTail;
        OSScTask *t = (OSScTask *)n64c_guest_pointer(*head);
        OSScTask *nxt = task_next(t);
        *head = n64c_guest_word(nxt);
        if (!*head)
            *tail = 0;
        return t;
    }
#endif
    OSScTask **head = audio ? &sc->audioListHead : &sc->gfxListHead;
    OSScTask **tail = audio ? &sc->audioListTail : &sc->gfxListTail;
    OSScTask *t = *head;
    *head = task_next(t);
    if (!*head)
        *tail = NULL;
    return t;
}

/* Sched_GetTaskWithAvailableFramebuffer excludes the displayed VI buffer.
 * The game adapter excludes its previous and pending frame-ring buffers. */
static int graphics_ready(const OSScTask *t)
{
    void *fb = task_fb(t);
    if (fb && fb == osViGetCurrentFramebuffer())
        return 0;
    return !task_ready_hook || task_ready_hook(t);
}

/* Start the next task when the RSP is free: audio first, then graphics once its
 * RDP and framebuffer are free. Blocked graphics must not hold up audio. */
static void schedule(OSSched *sc)
{
    OSScTask *t;
    if (sched_cur_rsp(sc))
        return;
    if (sched_audio_head(sc)) {
        t = pop_list(sc, 1);
        if (!sched_audio_head(sc))
            sched_set_do_audio(sc, 0);
    } else if (sched_gfx_head(sc) && !((task_state(sched_gfx_head(sc)) & OS_SC_NEEDS_RDP) && sched_cur_rdp(sc)) &&
               graphics_ready(sched_gfx_head(sc))) {
        t = pop_list(sc, 0);
    } else
        return;
    sched_set_cur_rsp(sc, t);
    if (task_state(t) & OS_SC_NEEDS_RDP)
        sched_set_cur_rdp(sc, t);
    if (task_hook)
        task_hook(sc, t, N64C_SC_TASK_START);
    osSpTaskLoad(task_list(t));
    osSpTaskStartGo(task_list(t));
}

/* Buffer ownership ends when both units finish. The RSP completion tells the
 * submitter separately, as Sched_HandleRspCompletion does in the original. */
static void finish(OSSched *sc, OSScTask *t)
{
    (void)sc;
    if (task_state(t) & NEEDS_UNITS)
        return;
    if (task_type(t) == M_GFXTASK) {
        if (!(task_flags(t) & OS_SC_LAST_TASK))
            return;
        if (task_flags(t) & OS_SC_SWAPBUFFER)
            osViSwapBuffer(task_fb(t));
    }
}

static void unit_done(OSSched *sc, int is_rsp, u32 unit)
{
    OSScTask *t = is_rsp ? sched_cur_rsp(sc) : sched_cur_rdp(sc);
    if (!t)
        return;
    if (is_rsp)
        sched_set_cur_rsp(sc, NULL);
    else
        sched_set_cur_rdp(sc, NULL);
    task_set_state(t, task_state(t) & ~unit);
    if (task_hook)
        task_hook(sc, t, unit == OS_SC_NEEDS_RSP ? N64C_SC_RSP_DONE : N64C_SC_RDP_DONE);
    OSMesgQueue *mq = task_msgq(t);
    if (unit == OS_SC_NEEDS_RSP && mq &&
        (task_type(t) != M_GFXTASK || (task_flags(t) & OS_SC_LAST_TASK)))
        osSendMesg(mq, task_msg(t), OS_MESG_BLOCK);
    finish(sc, t);
    schedule(sc);
}

void n64c_sc_retrace(OSSched *sc)
{
    if (pre_retrace_hook && pre_retrace_hook())
        return;
#if __SIZEOF_POINTER__ > 4
    if (is_guest_ptr(sc))
        ((N64cGuestSched *)sc)->frameCount++;
    else
#endif
        sc->frameCount++;
    drain(sc, 0);
    if (sched_do_audio(sc) && sched_cur_rsp(sc))
        n64c_sc_yield(sc);
    schedule(sc);
#if __SIZEOF_POINTER__ > 4
    if (is_guest_ptr(sc)) {
        N64cGuestSched *gsc = (N64cGuestSched *)sc;
        for (u32 cw = gsc->clientList; cw; ) {
            N64cGuestScClient *gc = (N64cGuestScClient *)n64c_guest_pointer(cw);
            if (!gc) break;
            cw = gc->next;
            OSMesgQueue *q = (OSMesgQueue *)n64c_guest_pointer(gc->msgQ);
            if (!q) continue;
            s32 vc = n64c_mesg_queue_is_guest(q) ? ((const s32 *)q)[2] : q->validCount;
            if (vc < 2)
                osSendMesg(q, (OSMesg){.ptr = sc}, OS_MESG_NOBLOCK);
        }
    } else
#endif
    {
        OSScClient *c;
        for (c = sc->clientList; c; c = c->next) {
            /* RageWarsDecomp/sdk/libultra/sched/sched_handleretrace.CPP:134 drops
             * retrace notifications once two messages are pending. */
            if (c->msgQ->validCount < 2)
                osSendMesg(c->msgQ, (OSMesg){.ptr = sc}, OS_MESG_NOBLOCK);
        }
    }
    if (retrace_hook)
        retrace_hook();
}

/* The RSP finished its task / the RDP finished its task. */
void n64c_sc_sp_done(OSSched *sc) { unit_done(sc, 1, OS_SC_NEEDS_RSP); }
void n64c_sc_dp_done(OSSched *sc) { unit_done(sc, 0, OS_SC_NEEDS_RDP); }
/* A task was submitted: take everything waiting on the command queue and start what can start. */
void n64c_sc_command(OSSched *sc)
{
    drain(sc, 1);
    if (sched_do_audio(sc) && sched_cur_rsp(sc))
        n64c_sc_yield(sc);
    schedule(sc);
}
/* Ask the RSP task to yield, as the cartridge's scheduler does when audio waits behind a running task (__scYield, from
 * Sched_HandleTaskCommands and Sched_HandleRetrace): a graphics task is marked OS_SC_YIELD. The native RSP runs every
 * task to completion, so it never yields (the oracle's runtime ignores the request too) and the mark only stays in
 * the task until it is appended again (sweep.md "scheduler class"). */
void n64c_sc_yield(OSSched *sc)
{
    OSScTask *cur = sched_cur_rsp(sc);
    if (cur && task_type(cur) == M_GFXTASK)
        task_set_state(cur, task_state(cur) | OS_SC_YIELD);
}

void n64c_sc_main(void *arg)
{
    OSSched *sc = arg;
    OSMesg m;
    for (;;) {
        osRecvMesg(sched_intq(sc), &m, OS_MESG_BLOCK);
        /* The whole slot is the key: on a 64-bit host the low half of a task pointer is never taken for a word. */
        switch (n64c_mesg_key(m)) {
        case N64C_SC_RETRACE_MSG:
            n64c_sc_retrace(sc);
            break;
        case N64C_SC_SP_DONE_MSG:
            n64c_sc_sp_done(sc);
            break;
        case N64C_SC_DP_DONE_MSG:
            n64c_sc_dp_done(sc);
            break;
        case N64C_SC_CMD_MSG:
            n64c_sc_command(sc);
            break;
        case N64C_SC_PRENMI_MSG:
            if (prenmi_hook)
                prenmi_hook(sc); /* the native machine raises none; a test or host may post it */
            break;
        default:   /* a task posted straight to the queue osScGetCmdQ returned */
            if (m.ptr) {
                n64c_sc_append(sc, m.ptr);
                schedule(sc);
            }
        }
    }
}
