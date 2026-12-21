/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Scheduler goldens, derived by hand from the public contract: audio runs before graphics, a task owes the
 * RSP and RDP until both report, the last graphics task swaps the buffer and tells its owner, clients with fewer
 * than two pending messages hear each retrace, a removed client does not. */
#include "../n64c_os.h"
#include "../core/n64c_internal.h"
#include "../core/n64c_memory.h"
#include <stdio.h>
#include <string.h>

/* The scheduler is a native task, which runs on a guest thread that gives up the CPU. This thread does nothing else: a run
 * of the idle loop or a frame wakes it, it blocks again at once, and the scheduler's step runs as it blocks. */
static OSThread pump_thread;
static OSMesgQueue pump_queue;
static OSMesg pump_slot[1];
static int pump_ready;
static void pump_main(void *arg)
{
    (void)arg;
    for (;;) {
        OSMesg message;
        osRecvMesg(&pump_queue, &message, OS_MESG_BLOCK);
    }
}
static void wake_pump(void)
{
    if (!pump_ready) {
        osCreateMesgQueue(&pump_queue, pump_slot, 1);
        osCreateThread(&pump_thread, 99, pump_main, NULL, NULL, 1);
        osStartThread(&pump_thread);
        pump_ready = 1;
    }
    (void)osSendMesg(&pump_queue, (OSMesg){.data32 = 0}, OS_MESG_NOBLOCK);
}
static void run_idle_pumped(void)
{
    wake_pump();
    n64c_run_idle();
}
static void frame_pumped(void)
{
    wake_pump();
    n64c_frame();
    run_idle_pumped(); /* the frame's retrace reached the scheduler task after the first dispatch */
}

static char logbuf[256];
static int fails;
static void L(const char *s) { strncat(logbuf, s, sizeof logbuf - strlen(logbuf) - 1); }
static void expect(const char *name, const char *want)
{
    if (strcmp(logbuf, want)) {
        printf("FAIL %s\n  want: %s\n  got:  %s\n", name, want, logbuf);
        fails++;
    } else
        printf("ok   %s: %s\n", name, logbuf);
    logbuf[0] = 0;
}
static void check(const char *name, int ok)
{
    if (!ok) {
        printf("FAIL %s\n", name);
        fails++;
    } else
        printf("ok   %s\n", name);
}
static OSSched sc;
static OSScClient client, client2;
static OSMesgQueue cq, cq2, done;
static OSMesg cbuf[8], cbuf2[8], dbuf[8];
static int hooks;
static void gfx_handler(OSTask *t, void *u) { (void)t; (void)u; L("g"); }
static void aud_handler(OSTask *t, void *u) { (void)t; (void)u; L("a"); }
static void hook(void) { hooks++; }
static OSScTask *commanded[4];
static int commands;
static void command_hook(OSScTask *t) { if (commands < 4) commanded[commands] = t; commands++; }
static OSScTask task(u32 type, u32 flags, void *fb)
{
    OSScTask t;
    memset(&t, 0, sizeof t);
    t.list.type = type;
    t.flags = flags;
    t.framebuffer = fb;
    t.msgQ = &done;
    t.msg.data32 = type * 100 + (flags & OS_SC_LAST_TASK ? 1 : 0);
    return t;
}
static void submit(OSScTask *t)
{
    osSendMesg(&sc.commandQueue, (OSMesg){.ptr = t}, OS_MESG_NOBLOCK);
    osSendMesg(&sc.interruptQueue, N64C_MESG_WORD(N64C_SC_CMD_MSG), OS_MESG_NOBLOCK);
}
static int drain_done(void)
{
    OSMesg m;
    int n = 0;
    while (osRecvMesg(&done, &m, OS_MESG_NOBLOCK) == 0)
        n = n * 1000 + (int)m.data32;
    return n;
}
#define GFX_LAST (OS_SC_NEEDS_RSP | OS_SC_NEEDS_RDP | OS_SC_LAST_TASK | OS_SC_SWAPBUFFER)
/* The RSP finishes a task a fixed guest time after it starts (graphics 8 ms, audio 2 ms): let the clock run past
 * that, a chained task included, and let the woken scheduler thread act. */
static void settle(void)
{
    for (int i = 0; i < 3; i++) {
        run_idle_pumped();
        n64c_clock_advance_to(n64c_clock_now() + OS_CPU_COUNTER / 125);
    }
    run_idle_pumped();
}

/* A message slot is one host pointer wide on every host. A word travels as a pointer wide integer, so no half of a
 * pointer message can pass for a word and a word never leaves stale high bytes; a queue keeps whole 64-bit pointers. */
static void check_message_width(void)
{
    OSMesgQueue q;
    OSMesg slots[4], got;
    check("message_is_one_pointer_wide", sizeof(OSMesg) == sizeof(void *) && sizeof slots == 4 * sizeof(void *));
    check("word_is_the_whole_slot", n64c_mesg_key(N64C_MESG_WORD(N64C_SC_CMD_MSG)) == (uintptr_t)N64C_SC_CMD_MSG &&
          n64c_mesg_key(N64C_MESG_WORD(0xFFFFFFFFu)) == (uintptr_t)0xFFFFFFFFu);
    check("word_reads_back_as_data32", N64C_MESG_WORD(0x1234ABCDu).data32 == 0x1234ABCDu);
#if __SIZEOF_POINTER__ == 8
    /* a pointer whose low half is a scheduler word is not that word */
    const uintptr_t aliased = ((uintptr_t)0x7F12u << 32) | N64C_SC_CMD_MSG;
    check("pointer_low_half_is_not_a_word", n64c_mesg_key((OSMesg){.ptr = (void *)aliased}) != (uintptr_t)N64C_SC_CMD_MSG);
    osCreateMesgQueue(&q, slots, 4);
    const uintptr_t wide[3] = {aliased, ((uintptr_t)0xFFFFFFFFu << 32) | 1u, (uintptr_t)0x7FFF00001000ull};
    for (int i = 0; i < 3; i++)
        check("wide_pointer_message_queued", osSendMesg(&q, (OSMesg){.ptr = (void *)wide[i]}, OS_MESG_NOBLOCK) == 0);
    check("queue_holds_three_wide_messages", q.validCount == 3 && q.msgCount == 4);
    for (int i = 0; i < 3; i++)
        check("wide_pointer_message_exact_in_order",
              osRecvMesg(&q, &got, OS_MESG_NOBLOCK) == 0 && (uintptr_t)got.ptr == wide[i]);
#else
    osCreateMesgQueue(&q, slots, 4);
    check("word_message_queued", osSendMesg(&q, N64C_MESG_WORD(0xFFFFFFFFu), OS_MESG_NOBLOCK) == 0 &&
          osRecvMesg(&q, &got, OS_MESG_NOBLOCK) == 0 && n64c_mesg_key(got) == (uintptr_t)0xFFFFFFFFu);
#endif
    check("empty_queue_refuses", osRecvMesg(&q, &got, OS_MESG_NOBLOCK) == -1);
}

static void check_retrace_backlog(void)
{
    OSMesg message;
    /* Sched_HandleRetrace tests the total queue depth, including completion messages. */
    for (int pending = 1; pending <= 3; pending++) {
        while (osRecvMesg(&cq, &message, OS_MESG_NOBLOCK) == 0) {}
        while (osRecvMesg(&cq2, &message, OS_MESG_NOBLOCK) == 0) {}
        for (int i = 0; i < pending; i++)
            osSendMesg(&cq, (OSMesg){.data32 = (u32)(100 + i)}, OS_MESG_NOBLOCK);

        const int before_hooks = hooks;
        const u32 before_frames = sc.frameCount;
        frame_pumped();
        check("retrace_queue_depth_matches_original", cq.validCount == (pending < 2 ? pending + 1 : pending));
        for (int i = 0; i < pending; i++)
            check("retrace_preserves_pending_messages",
                  osRecvMesg(&cq, &message, OS_MESG_NOBLOCK) == 0 && message.data32 == (u32)(100 + i));
        if (pending < 2)
            check("retrace_delivered_below_limit",
                  osRecvMesg(&cq, &message, OS_MESG_NOBLOCK) == 0 && message.ptr == &sc);
        check("retrace_does_not_accumulate_behind_backlog", osRecvMesg(&cq, &message, OS_MESG_NOBLOCK) == -1);
        check("backlog_does_not_suppress_other_client",
              osRecvMesg(&cq2, &message, OS_MESG_NOBLOCK) == 0 && message.ptr == &sc);
        check("backlog_keeps_retrace_hook", hooks == before_hooks + 1);
        check("backlog_keeps_scheduler_frame_count", sc.frameCount == before_frames + 1);

        frame_pumped();
        check("retrace_resumes_after_backlog_drains",
              osRecvMesg(&cq, &message, OS_MESG_NOBLOCK) == 0 && message.ptr == &sc);
    }
}

int main(void)
{
    N64cConfig cfg = {0};
    char fba[4], fbb[4];
    n64c_init(&cfg);
    check_message_width();
    n64c_set_task_handler(M_GFXTASK, gfx_handler, 0);
    n64c_set_task_handler(M_AUDTASK, aud_handler, 0);
    osCreateMesgQueue(&cq, cbuf, 8);
    osCreateMesgQueue(&cq2, cbuf2, 8);
    osCreateMesgQueue(&done, dbuf, 8);
    n64c_host_record(&sc); /* the host layout: a record the test builds is tagged when it is made */
    osCreateScheduler(&sc, 0, 40, 0, 1);
    n64c_sc_set_retrace_hook(hook);
    osScAddClient(&sc, &client, &cq);
    osScAddClient(&sc, &client2, &cq2);
    run_idle_pumped();
    check("get_cmdq_is_interrupt_queue", osScGetCmdQ(&sc) == &sc.interruptQueue);
    check("client_list_newest_first", sc.clientList == &client2 && client2.next == &client);

    OSScTask g = task(M_GFXTASK, GFX_LAST, fba);
    n64c_host_record(&g); n64c_host_record(&g.list);
    submit(&g);
    settle();
    expect("last_gfx_task_runs", "g");
    check("last_gfx_done_message", drain_done() == 101);
    check("task_owes_nothing", g.state == 0 && !sc.curRSPTask && !sc.curRDPTask);
    check("swap_requested", n64c_vi_next_framebuffer() == fba);

    OSScTask first = task(M_GFXTASK, OS_SC_NEEDS_RSP | OS_SC_NEEDS_RDP, fbb);
    n64c_host_record(&first); n64c_host_record(&first.list);
    submit(&first);
    settle();
    expect("first_of_two_runs", "g");
    check("first_of_two_silent", drain_done() == 0 && n64c_vi_next_framebuffer() == fba);

    /* both queued behind one command: audio goes first, then graphics once the RSP frees */
    OSScTask g2 = task(M_GFXTASK, GFX_LAST, fbb), a = task(M_AUDTASK, OS_SC_NEEDS_RSP, 0);
    n64c_host_record(&g2); n64c_host_record(&g2.list); n64c_host_record(&a); n64c_host_record(&a.list);
    osSendMesg(&sc.commandQueue, (OSMesg){.ptr = &g2}, OS_MESG_NOBLOCK);
    osSendMesg(&sc.commandQueue, (OSMesg){.ptr = &a}, OS_MESG_NOBLOCK);
    osSendMesg(&sc.interruptQueue, N64C_MESG_WORD(N64C_SC_CMD_MSG), OS_MESG_NOBLOCK);
    settle();
    expect("audio_before_graphics", "ag");
    check("both_done_audio_first", drain_done() == 200 * 1000 + 101);

    /* a task posted straight to the queue osScGetCmdQ returned */
    OSScTask direct = task(M_AUDTASK, OS_SC_NEEDS_RSP, 0);
    n64c_host_record(&direct); n64c_host_record(&direct.list);
    osSendMesg(osScGetCmdQ(&sc), (OSMesg){.ptr = &direct}, OS_MESG_NOBLOCK);
    settle();
    expect("direct_post_runs", "a");
    check("direct_post_done", drain_done() == 200);

    /* retrace: every client hears the scheduler's retrace record; the hook runs once */
    OSMesg m;
    while (osRecvMesg(&cq, &m, OS_MESG_NOBLOCK) == 0) {} /* retraces that came due while the RSP tasks ran */
    while (osRecvMesg(&cq2, &m, OS_MESG_NOBLOCK) == 0) {}
    const int hooks0 = hooks;
    const u32 frames0 = sc.frameCount;
    frame_pumped();
    check("client_hears_retrace", osRecvMesg(&cq, &m, OS_MESG_NOBLOCK) == 0 && m.ptr == &sc && *(s32 *)m.ptr == 1);
    check("second_client_hears_retrace", osRecvMesg(&cq2, &m, OS_MESG_NOBLOCK) == 0 && m.ptr == &sc);
    check("hook_ran_once", hooks == hooks0 + 1);
    check("frame_counted", sc.frameCount == frames0 + 1);

    check_retrace_backlog();

    /* a task waiting at retrace is started there */
    OSScTask g3 = task(M_GFXTASK, GFX_LAST, fba);
    n64c_host_record(&g3); n64c_host_record(&g3.list);
    osSendMesg(&sc.commandQueue, (OSMesg){.ptr = &g3}, OS_MESG_NOBLOCK);
    frame_pumped();
    settle();
    expect("retrace_drains_commands", "g");
    check("retrace_task_done", drain_done() == 101);

    while (osRecvMesg(&cq, &m, OS_MESG_NOBLOCK) == 0) {}
    while (osRecvMesg(&cq2, &m, OS_MESG_NOBLOCK) == 0) {}
    frame_pumped();
    check("both_clients_hear", osRecvMesg(&cq2, &m, OS_MESG_NOBLOCK) == 0 && osRecvMesg(&cq, &m, OS_MESG_NOBLOCK) == 0);
    check("list_has_both", sc.clientList == &client2 && client2.next == &client && client.next == NULL);
    /* The original's admission query excludes current, not next, VI ownership.
     * A game's pending ring ownership is enforced by its task-ready hook. */
    char fbc[4];
    n64c_vi_swap_buffer(fbb);
    OSScTask pending = task(M_GFXTASK, OS_SC_NEEDS_RSP | OS_SC_NEEDS_RDP | OS_SC_LAST_TASK, fbb);
    n64c_host_record(&pending); n64c_host_record(&pending.list);
    submit(&pending);
    settle();
    expect("next_buffer_is_admitted", "g");
    check("next_buffer_completes_once", drain_done() == 101 && !sc.gfxListHead);
    frame_pumped();
    OSScTask displayed = task(M_GFXTASK, OS_SC_NEEDS_RSP | OS_SC_NEEDS_RDP | OS_SC_LAST_TASK, fbb);
    n64c_host_record(&displayed); n64c_host_record(&displayed.list);
    OSScTask audio = task(M_AUDTASK, OS_SC_NEEDS_RSP, NULL);
    n64c_host_record(&audio); n64c_host_record(&audio.list);
    submit(&displayed);
    submit(&audio);
    settle();
    expect("audio_bypasses_displayed_framebuffer", "a");
    check("displayed_buffer_keeps_task_queued", sc.gfxListHead == &displayed && drain_done() == 200);
    n64c_vi_swap_buffer(fbc);
    frame_pumped();
    expect("retrace_releases_waiting_graphics", "g");
    settle();
    check("released_task_completes_once", drain_done() == 101 && !sc.gfxListHead && !sc.gfxListTail);

    frame_pumped();
    OSScTask g4 = task(M_GFXTASK, GFX_LAST, fba);
    n64c_host_record(&g4); n64c_host_record(&g4.list);
    osSendMesg(&sc.commandQueue, (OSMesg){.ptr = &g4}, OS_MESG_NOBLOCK);
    frame_pumped();
    settle();
    drain_done();
    /* The original notifies at SP completion while DP still owns the buffer. */
    OSScTask early = task(M_GFXTASK, GFX_LAST, fba);
    n64c_host_record(&early); n64c_host_record(&early.list);
    early.state = OS_SC_NEEDS_RSP | OS_SC_NEEDS_RDP;
    sc.curRSPTask = &early;
    sc.curRDPTask = &early;
    n64c_sc_set_task_hook(NULL);
    n64c_sc_sp_done(&sc);
    check("rsp_notifies_with_rdp_still_pending", drain_done() == 101 &&
          early.state == OS_SC_NEEDS_RDP && sc.curRDPTask == &early);
    n64c_sc_dp_done(&sc);
    check("rdp_releases_without_duplicate_notice", drain_done() == 0 && early.state == 0);

    /* The command hook (Sched_HandleTaskCommands' per-task work, the load boost): every task the command message takes,
     * in order, before it is queued; a retrace's drain and a direct post call none (sweep.md "load-boost class"). */
    n64c_sc_set_command_hook(command_hook);
    frame_pumped();
    char fbe[4], fbd[4]; /* buffers the VI has never owned: admission cannot hold a task back */
    OSScTask c1 = task(M_GFXTASK, GFX_LAST, fbe), c2 = task(M_AUDTASK, OS_SC_NEEDS_RSP, 0);
    n64c_host_record(&c1); n64c_host_record(&c1.list); n64c_host_record(&c2); n64c_host_record(&c2.list);
    osSendMesg(&sc.commandQueue, (OSMesg){.ptr = &c1}, OS_MESG_NOBLOCK);
    osSendMesg(&sc.commandQueue, (OSMesg){.ptr = &c2}, OS_MESG_NOBLOCK);
    osSendMesg(&sc.interruptQueue, N64C_MESG_WORD(N64C_SC_CMD_MSG), OS_MESG_NOBLOCK);
    settle();
    check("command_hook_sees_each_commanded_task", commands == 2 && commanded[0] == &c1 && commanded[1] == &c2);
    int done_value = drain_done();
    if (done_value != 200 * 1000 + 101) printf("  commanded tasks done: %d\n", done_value);
    check("commanded_tasks_complete", done_value == 200 * 1000 + 101);
    logbuf[0] = 0;
    commands = 0;
    OSScTask c3 = task(M_GFXTASK, GFX_LAST, fbd);
    n64c_host_record(&c3); n64c_host_record(&c3.list);
    osSendMesg(&sc.commandQueue, (OSMesg){.ptr = &c3}, OS_MESG_NOBLOCK);
    frame_pumped();
    settle();
    check("retrace_drain_calls_no_command_hook", commands == 0);
    done_value = drain_done();
    if (done_value != 101) printf("  retrace-drained task done: %d (rsp %p rdp %p gfx head %p)\n", done_value,
                                  (void *)sc.curRSPTask, (void *)sc.curRDPTask, (void *)sc.gfxListHead);
    check("retrace_drained_task_runs", done_value == 101);
    OSScTask c4 = task(M_AUDTASK, OS_SC_NEEDS_RSP, 0);
    n64c_host_record(&c4); n64c_host_record(&c4.list);
    osSendMesg(osScGetCmdQ(&sc), (OSMesg){.ptr = &c4}, OS_MESG_NOBLOCK);
    settle();
    check("direct_post_calls_no_command_hook", commands == 0 && drain_done() == 200);
    logbuf[0] = 0;
    n64c_sc_set_command_hook(NULL);

    /* The cartridge's list pop leaves the popped task's next link (Sched_SelectRunnableTasks): the frame descriptors keep
     * naming the task queued behind them (w3bd: g_gameSession+0x160 = the next frame's task on the oracle). */
    char fbf[4], fbg[4], fbh[4];
    OSScTask p1 = task(M_GFXTASK, GFX_LAST, fbf), p2 = task(M_GFXTASK, GFX_LAST, fbg);
    n64c_host_record(&p1); n64c_host_record(&p1.list); n64c_host_record(&p2); n64c_host_record(&p2.list);
    osSendMesg(&sc.commandQueue, (OSMesg){.ptr = &p1}, OS_MESG_NOBLOCK);
    osSendMesg(&sc.commandQueue, (OSMesg){.ptr = &p2}, OS_MESG_NOBLOCK);
    osSendMesg(&sc.interruptQueue, N64C_MESG_WORD(N64C_SC_CMD_MSG), OS_MESG_NOBLOCK);
    settle();
    frame_pumped();
    settle();
    check("popped_task_keeps_next_link", p1.next == &p2 && !sc.gfxListHead);
    drain_done();
    logbuf[0] = 0;
    /* __scYield: audio commanded while a graphics task holds the RSP marks that task OS_SC_YIELD; it is never yielded
     * (it completes as usual, audio after it) and the mark stays until the task is appended again (w3bd: frame task
     * state 0x10 on the oracle). */
    frame_pumped();
    OSScTask y1 = task(M_GFXTASK, GFX_LAST, fbh), ya = task(M_AUDTASK, OS_SC_NEEDS_RSP, 0);
    n64c_host_record(&y1); n64c_host_record(&y1.list); n64c_host_record(&ya); n64c_host_record(&ya.list);
    submit(&y1);
    run_idle_pumped();
    check("graphics_holds_rsp", sc.curRSPTask == &y1 && !(y1.state & OS_SC_YIELD));
    submit(&ya);
    run_idle_pumped();
    check("command_marks_running_graphics_yield", (y1.state & OS_SC_YIELD) && sc.curRSPTask == &y1);
    settle();
    check("yield_mark_never_yields", drain_done() == 101 * 1000 + 200 && y1.state == OS_SC_YIELD);
    expect("marked_task_runs_once_then_audio", "ga");
    /* the retrace's drain asks the same */
    OSScTask y2 = task(M_GFXTASK, GFX_LAST, fbh), yb = task(M_AUDTASK, OS_SC_NEEDS_RSP, 0);
    n64c_host_record(&y2); n64c_host_record(&y2.list); n64c_host_record(&yb); n64c_host_record(&yb.list);
    y2.state = OS_SC_NEEDS_RSP | OS_SC_NEEDS_RDP;
    sc.curRSPTask = &y2;
    osSendMesg(&sc.commandQueue, (OSMesg){.ptr = &yb}, OS_MESG_NOBLOCK);
    n64c_sc_retrace(&sc);
    check("retrace_marks_running_graphics_yield", (y2.state & OS_SC_YIELD) && sc.audioListHead == &yb);
    sc.curRSPTask = NULL;
    OSScTask a2 = task(M_AUDTASK, OS_SC_NEEDS_RSP, 0);
    n64c_host_record(&a2); n64c_host_record(&a2.list);
    sc.curRSPTask = &a2; /* an audio task holding the RSP is not marked */
    a2.state = OS_SC_NEEDS_RSP;
    n64c_sc_yield(&sc);
    check("yield_skips_audio", a2.state == OS_SC_NEEDS_RSP);
    sc.curRSPTask = NULL;
    n64c_sc_command(&sc);
    settle();
    drain_done();
    logbuf[0] = 0;

    n64c_shutdown();
    return fails ? 1 : 0;
}
