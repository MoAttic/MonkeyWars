/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The game glue against mocked game symbols: frame ring, counters, priority timer, fade, pre-reset message,
 * task events, and the attach through the real scheduler. Expected values come from RW's scheduler bodies. */
#include "os/n64c_host.h"
/* Every address the glue reads is a guest word (u32). Where a pointer is 32 bits wide the word is the host pointer, so
 * ordinary host objects stand in for game memory. On a 64-bit host a word reaches only the RDRAM arena, so the buffers,
 * display lists, screen head and frame descriptors the test names live there (guest_memory). */
#if __SIZEOF_POINTER__ > 4
#define N64C_GAME_SESSION arena_session
static struct GameFrame *arena_session;
extern int n64c_pi_open(const char *path);
#endif
#include "sched_glue.c"
#include <stdio.h>
#include <stdlib.h>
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
#include "core/n64c_frame_timing.h"
#if __SIZEOF_POINTER__ > 4
#define g_gameSession arena_session
static void *guest_memory(u32 physical, u32 bytes) { return n64c_memory_ram(physical, bytes); }
#else
/* The game session is far larger than its three frame descriptors: the glue reads clockPaused 0x26DD4 in. */
union { GameFrame frames[3]; char bytes[0x27000]; } mock_session_obj __asm__("g_gameSession");
#define mock_session mock_session_obj.bytes
static char host_memory[0x1000] __attribute__((aligned(16)));
static void *guest_memory(u32 physical, u32 bytes) { (void)bytes; return host_memory + physical; }
#endif
#define GW(pointer) n64c_guest_word(pointer)
static GameScreens *screens_mock;
static int mode_thirteen;
int SetN64_IsModeThirteen(void) { return mode_thirteen; }
u32 g_screenManager;
u32 g_pauseMenuState;
s32 g_selectedLevelId = 12;
s32 g_hudReferenceViewportWidth, g_hudReferenceViewportHeight;
u32 g_schedulerFramebufferSchedule[4];
u32 g_renderFrameBufferCount = 4, g_schedulerFrameQueueReadIndex, g_schedulerFrameQueueWriteIndex;
s32 g_schedulerQueuedFrameCount, g_schedulerSwapPending;
u32 g_schedulerRetracesSinceSwap, g_schedulerPendingFramebuffer, g_displayedFramebufferAndRefreshRate, g_previousFrameRetraceCount, g_secondPreviousFrameRetraceCount, g_thirdPreviousFrameRetraceCount, g_lastFrameRetraceCount;
u32 g_displayListBufferOne;
s32 g_resourceLoadPriorityBoost, g_resourceLoadIdlePriority, g_resourceLoadBusyPriority, g_schedulerShutdownPending, g_schedulerFrameCountdown, g_schedulerRetraceCount;
OSThread g_resourceCacheWorker;
f32 g_schedulerVideoYScale = 1.0f, g_schedulerAudioFirstDurationScale = 1, g_schedulerAudioSecondDurationScale = 1, g_schedulerTaskFirstDurationScale = 1, g_schedulerTaskSecondDurationScale = 1, g_schedulerElapsedDurationScale = 1;
f32 g_schedulerAccumulatedGraphicsRspDuration, g_schedulerTaskDuration, g_schedulerAudioDuration, g_schedulerElapsedFrameDuration;
u64 g_schedulerAudioTaskStartTime, g_schedulerGraphicsTaskStartTime;
s64 g_schedulerRdpTaskStartTime, g_schedulerGraphicsFirstStartTime;
static char logbuf[128];
static int fails;
static unsigned completed_frames;
static void *completed_frame;
static char completion_order[16];
static unsigned completion_events;
static void completion_event(char event)
{
    if (completion_events + 1 < sizeof completion_order) {
        completion_order[completion_events++] = event;
        completion_order[completion_events] = 0;
    }
}
void SetN64_OnFrameComplete(void *schedule)
{
    completed_frames++;
    completed_frame = schedule;
    completion_event('c');
}
static void task_event(OSSched *sc, OSScTask *task, N64cScTaskEvent event)
{
    if (event == N64C_SC_RSP_DONE) completion_event('r');
    if (event == N64C_SC_RDP_DONE) completion_event('d');
    n64c_game_task_event(sc, task, event);
}
static void L(const char *s) { strncat(logbuf, s, sizeof logbuf - strlen(logbuf) - 1); }
static s32 notice_a, notice_b;
void Control_PollControllerPaks(void) { L("p"); }
/* The slice of Frontend_UpdateScreenMode (SCREEN.c) that the boot order decides: index -1 selects 1 for 8 MB and
 * stores it in the resolution byte g_gameSettings+0x580 (0x80146848). */
static s32 screen_mode_index = -1;
static u8 resolution_byte;
void Frontend_UpdateScreenMode(void)
{
    L("m");
    if (screen_mode_index == -1) {
        screen_mode_index = 1;
        resolution_byte = (u8)screen_mode_index;
    }
}
void Cache_SendCompletionMessage(s32 a, s32 b) { notice_a = a; notice_b = b; L("n"); }
void SoundElement_FadeOutMusic(void) { L("1"); }
void SoundElement_StopAudioExceptKey(s32 arg) { L(arg == -1 ? "2" : "?"); }
void SoundVoicePool_StopAll(void *arg) { L(arg == (void *)0x1234 ? "3" : "?"); }
void *SoundVoicePool_GetGlobalState(void) { return (void *)0x1234; }
static void check(const char *name, int ok)
{
    if (!ok) {
        printf("FAIL %s\n", name);
        fails++;
    } else
        printf("ok   %s\n", name);
}
static void idle(void *arg) { (void)arg; }
static char *fb0, *fb1, *fb2, *completion_buffer;
static u64 *primary_commands, *alternate_commands;
static unsigned rendered;
static void render(OSTask *task, void *user) { (void)task; (void)user; rendered++; }
static OSScTask gfx(u32 flags, void *fb)
{
    OSScTask t;
    memset(&t, 0, sizeof t);
    t.list.type = M_GFXTASK;
    t.flags = flags;
    t.framebuffer = fb;
    return t;
}
int main(void)
{
    N64cConfig cfg = {0};
    OSScTask t = {0};
    char stack[1];
    n64c_host_record(&t); /* the host layout: a record the test builds is tagged when it is made, and its OSTask with it */
    n64c_host_record(&t.list);
    n64c_init(&cfg);
#if __SIZEOF_POINTER__ > 4
    {
        const N64cMemoryConfig memory = {.rdram_bytes = 0x400000u, .rom_bytes = 0x1000u, .video_clock_hz = 48681812u};
        n64c_pi_open("/dev/zero");
        if (!n64c_memory_open(&memory)) {
            printf("FAIL arena_opens\n");
            return 1;
        }
        arena_session = guest_memory(0x10000, 3 * sizeof(GameFrame));
    }
#endif
    fb0 = guest_memory(0x100, 4); fb1 = guest_memory(0x110, 4); fb2 = guest_memory(0x120, 4);
    completion_buffer = guest_memory(0x130, 4);
    alternate_commands = guest_memory(0x140, 16); primary_commands = guest_memory(0x150, 16);
    screens_mock = guest_memory(0x160, sizeof *screens_mock);
    screens_mock->callback = 0; screens_mock->current = -1;
    g_screenManager = GW(screens_mock);
    check("session_is_a_guest_object", GW(&g_gameSession[1]) != 0 && GW(&g_gameSession[1]) != GW(&g_gameSession[2]));
    /* Boot order, oracle boot-trace.tsv rows 54 Sched_RunEventLoop (enters, blocks), 59 Items_ResetGameOptions
     * (0x80444030: resolution = 0), 74 Sched_HandleRetrace, 76 Control_PollControllerPaks, 77 Frontend_UpdateScreenMode.
     * The oracle's byte at 0x80146848 at poll 12936 of pp-1p-match is 0x01; the port's was 0x00 with the screen check
     * at scheduler entry. */
    check("startup_makes_no_screen_check", logbuf[0] == 0);
    check("startup_does_not_tick_or_poll", n64c_vi_retrace_count() == 0 && g_schedulerRetracesSinceSwap == 0);
    resolution_byte = 0; /* Items_ResetGameOptions, on the game thread while the scheduler waits */
    n64c_game_retrace();
    check("first_retrace_polls_then_checks_screen", !strncmp(logbuf, "pm", 2));
    check("first_retrace_keeps_oracle_resolution_byte", resolution_byte == 0x01 && screen_mode_index == 1);
    logbuf[0] = 0;
    g_gameSession[0].buffer = GW(fb0); g_gameSession[1].buffer = GW(fb1); g_gameSession[2].buffer = GW(fb2);
    g_displayListBufferOne = GW(alternate_commands);
    g_gameSession[1].commands = g_displayListBufferOne;
    g_gameSession[0].duration = g_gameSession[1].duration = g_gameSession[2].duration = 1;

    /* retrace counters (EACC) */
    g_schedulerRetracesSinceSwap = 4;
    check("retrace_not_stopped", n64c_game_pre_retrace() == 0);
    check("retrace_counts", g_schedulerRetracesSinceSwap == 5 && g_schedulerRetraceCount == 1);
    g_schedulerSwapPending = 1; g_schedulerPendingFramebuffer = 0x40;
    n64c_game_pre_retrace();
    check("shown_frame_restarts_count", g_schedulerRetracesSinceSwap == 0 && g_schedulerSwapPending == 0 && g_displayedFramebufferAndRefreshRate == 0x40 && g_schedulerPendingFramebuffer == 0);

    /* priority timer (EACC) */
    osCreateThread(&g_resourceCacheWorker, 9, idle, 0, stack + 1, 5);
    g_resourceLoadPriorityBoost = 2; g_resourceLoadIdlePriority = 20;
    n64c_game_pre_retrace();
    check("timer_counts_down", g_resourceLoadPriorityBoost == 1 && g_resourceCacheWorker.priority == 5);
    n64c_game_pre_retrace();
    check("timer_restores_priority", g_resourceLoadPriorityBoost == 0 && g_resourceCacheWorker.priority == 20);
    /* the command message's boost (FBF0): a frame's last graphics task, while no boost runs, raises the worker for two
     * retraces; anything else, or a boost already running, leaves both alone (sweep.md "load-boost class") */
    g_resourceLoadBusyPriority = 30;
    t = gfx(OS_SC_NEEDS_RSP | OS_SC_NEEDS_RDP, fb0);
    n64c_game_task_command(&t);
    check("command_boost_skips_non_last_task", g_resourceLoadPriorityBoost == 0 && g_resourceCacheWorker.priority == 20);
    t = gfx(OS_SC_NEEDS_RSP | OS_SC_NEEDS_RDP | OS_SC_LAST_TASK, fb0);
    t.list.type = M_AUDTASK;
    n64c_game_task_command(&t);
    check("command_boost_skips_audio", g_resourceLoadPriorityBoost == 0 && g_resourceCacheWorker.priority == 20);
    t = gfx(OS_SC_NEEDS_RSP | OS_SC_NEEDS_RDP | OS_SC_LAST_TASK, fb0);
    n64c_game_task_command(&t);
    check("command_boost_raises_worker", g_resourceLoadPriorityBoost == 2 && g_resourceCacheWorker.priority == 30);
    n64c_game_pre_retrace();
    g_resourceCacheWorker.priority = 25;
    n64c_game_task_command(&t);
    check("command_boost_waits_for_running_boost", g_resourceLoadPriorityBoost == 1 && g_resourceCacheWorker.priority == 25);
    n64c_game_pre_retrace();
    check("command_boost_ends_after_two_retraces", g_resourceLoadPriorityBoost == 0 && g_resourceCacheWorker.priority == 20);

    /* RDP done (F278): long enough already, shown now */
    g_schedulerRetracesSinceSwap = 5; g_schedulerSwapPending = 0; g_schedulerQueuedFrameCount = 0;
    g_previousFrameRetraceCount = 11; g_secondPreviousFrameRetraceCount = 22; g_thirdPreviousFrameRetraceCount = 33; g_lastFrameRetraceCount = 44;
    t = gfx(OS_SC_LAST_TASK, fb1);
    task_event(0, &t, N64C_SC_RSP_DONE);
    check("rsp_leaves_frame_callback_pending", completed_frames == 0);
    task_event(0, &t, N64C_SC_RDP_DONE);
    check("rdp_callback_after_bookkeeping", !strcmp(completion_order, "rdc"));
    check("shown_now", n64c_vi_next_framebuffer() == fb1 && g_schedulerSwapPending == 1 && g_schedulerQueuedFrameCount == 0 && g_schedulerPendingFramebuffer == GW(fb1));
    check("length_history", g_lastFrameRetraceCount == 6 && g_previousFrameRetraceCount == 44 && g_secondPreviousFrameRetraceCount == 11 && g_thirdPreviousFrameRetraceCount == 22);
    check("shown_frame_completes_once", completed_frames == 1 && completed_frame == &g_gameSession[1]);
    /* a frame not yet long enough waits in the ring, then shows at its retrace */
    g_gameSession[2].duration = 100; g_schedulerSwapPending = 0; g_schedulerQueuedFrameCount = 0; g_schedulerFrameQueueWriteIndex = 3; g_schedulerFrameQueueReadIndex = 3;
    t = gfx(OS_SC_LAST_TASK, fb2);
    task_event(0, &t, N64C_SC_RSP_DONE);
    check("queued_rsp_leaves_callback_pending", completed_frames == 1);
    task_event(0, &t, N64C_SC_RDP_DONE);
    check("queued_in_ring", g_schedulerQueuedFrameCount == 1 && g_schedulerFramebufferSchedule[3] == GW(&g_gameSession[2]) && g_schedulerFrameQueueWriteIndex == 0);
    check("queued_frame_completes_once", completed_frames == 2 && completed_frame == &g_gameSession[2]);
    g_schedulerRetracesSinceSwap = 10;
    n64c_game_pre_retrace();
    check("not_shown_early", g_schedulerQueuedFrameCount == 1 && n64c_vi_next_framebuffer() == fb1);
    g_schedulerRetracesSinceSwap = 98;
    n64c_game_pre_retrace();
    check("showing_queued_frame_does_not_complete_again", completed_frames == 2);
    check("shown_at_retrace", g_schedulerQueuedFrameCount == 0 && g_schedulerSwapPending == 1 && n64c_vi_next_framebuffer() == fb2 && g_schedulerFrameQueueReadIndex == 0);
    /* a non-last graphics task leaves the ring alone */
    g_schedulerSwapPending = 0;
    t = gfx(0, fb0);
    n64c_game_task_event(0, &t, N64C_SC_RDP_DONE);
    check("first_of_two_ignored", g_schedulerQueuedFrameCount == 0 && g_schedulerSwapPending == 0);

    /* RSP done (EDA0) */
    g_schedulerRetraceCount = 9; logbuf[0] = 0;
    t = gfx(OS_SC_LAST_TASK, fb1);
    n64c_game_task_event(0, &t, N64C_SC_TASK_START);
    n64c_game_task_event(0, &t, N64C_SC_RSP_DONE);
    check("rsp_done_notice", !strcmp(logbuf, "n") && notice_a == 0 && notice_b == 1 && g_schedulerRetraceCount == 0);
    check("rsp_done_times", g_schedulerAudioDuration >= 0 && g_schedulerTaskDuration >= 0 && g_schedulerAccumulatedGraphicsRspDuration >= 0);
    g_gameSession[1].commands = GW(primary_commands);
    logbuf[0] = 0;
    n64c_game_task_event(0, &t, N64C_SC_RSP_DONE);
    check("primary_commands_do_not_match_alternate", !strcmp(logbuf, "n") && notice_a == 0 && notice_b == 0);
    t = gfx(0, fb1); logbuf[0] = 0;
    n64c_game_task_event(0, &t, N64C_SC_RSP_DONE);
    check("not_last_no_notice", logbuf[0] == 0);

    /* Only final graphics RDP completion owns this callback. */
    {
        unsigned before = completed_frames;
        t = gfx(OS_SC_LAST_TASK, fb1);
        n64c_game_task_event(0, &t, N64C_SC_TASK_START);
        n64c_game_task_event(0, &t, N64C_SC_RDP_DONE);
        t.flags = 0;
        n64c_game_task_event(0, &t, N64C_SC_RSP_DONE);
        n64c_game_task_event(0, &t, N64C_SC_RDP_DONE);
        t.flags = OS_SC_LAST_TASK;
        t.list.type = M_AUDTASK;
        n64c_game_task_event(0, &t, N64C_SC_TASK_START);
        n64c_game_task_event(0, &t, N64C_SC_RSP_DONE);
        n64c_game_task_event(0, &t, N64C_SC_RDP_DONE);
        check("nonfinal_rdp_and_audio_do_not_complete", completed_frames == before + 1);
        t = gfx(OS_SC_LAST_TASK, 0);
        n64c_game_task_event(0, &t, N64C_SC_RDP_DONE);
        check("unknown_buffer_completes_first_frame_once", completed_frames == before + 2 && completed_frame == &g_gameSession[0]);
        g_schedulerQueuedFrameCount = 0;
    }

    /* retrace after-hook (EACC end, then E930 mode check) */
    logbuf[0] = 0;
    n64c_game_retrace();
    check("after_hook_order", !strcmp(logbuf, "pm"));

    /* which game menu is up: none without an open screen, the frontend with one, the pause menu while it exists even with no
     * screen open (in play the screen index is -1: the in-match pause read as none and the play-through never saw it) */
    {
        check("menu_none", n64c_game_menu_context() == 0);
        screens_mock->current = 0;
        check("menu_main", n64c_game_menu_context() == MENU_MAIN);
        screens_mock->current = -1;
        g_pauseMenuState = GW(screens_mock); /* any live address: the glue only asks whether the pause menu exists */
        check("menu_pause_in_play", n64c_game_menu_context() == MENU_PAUSE);
        g_screenManager = 0;
        check("menu_pause_no_manager", n64c_game_menu_context() == MENU_PAUSE);
        g_pauseMenuState = 0;
        check("menu_no_manager", n64c_game_menu_context() == 0);
        g_screenManager = GW(screens_mock);
#if __SIZEOF_POINTER__ > 4
        /* a word outside RDRAM is the null pointer (no screen open), never a host address cut down to fit */
        g_screenManager = 0x12345678u;
        check("menu_unmapped_manager_is_none", n64c_game_menu_context() == 0);
        g_screenManager = 0x80400000u + 0x1000u;
        check("menu_manager_past_rdram_is_none", n64c_game_menu_context() == 0);
        g_screenManager = GW(screens_mock);
#endif
    }

    /* A match is reported from the game's own state: its session in the gameplay mode, or the pause menu up. The menu
     * that is up (a frontend screen, none) reports nothing about it. */
    {
        screens_mock->current = 0;
        n64c_game_sync_menu_context();
        check("match_off_in_frontend", menu_match_running() == 0);
        mode_thirteen = 1;
        screens_mock->current = -1;
        n64c_game_sync_menu_context();
        check("match_on_in_play", menu_match_running() == 1);
        check("match_level_in_play", menu_presentation().level == g_selectedLevelId);
        screens_mock->current = 0; /* a frontend screen in front of a running match is no end of it */
        n64c_game_sync_menu_context();
        check("match_on_behind_a_screen", menu_match_running() == 1);
        mode_thirteen = 0;
        g_pauseMenuState = GW(screens_mock);
        n64c_game_sync_menu_context();
        check("match_on_in_pause", menu_match_running() == 1);
        g_pauseMenuState = 0;
        n64c_game_sync_menu_context();
        check("match_off_after_play", menu_match_running() == 0);
        check("match_level_cleared", menu_presentation().level == -1);
        /* The game's screen size follows its video mode at every report: the match's mode, then the menus' small one. */
        g_hudReferenceViewportWidth = 480;
        g_hudReferenceViewportHeight = 360;
        n64c_game_sync_menu_context();
        check("game_screen_of_the_match_mode",
              menu_presentation().screen_width == 480 && menu_presentation().screen_height == 360);
        g_hudReferenceViewportWidth = 284;
        g_hudReferenceViewportHeight = 222;
        n64c_game_sync_menu_context();
        check("game_screen_of_the_menu_mode",
              menu_presentation().screen_width == 284 && menu_presentation().screen_height == 222);
    }

    /* fade after the pre-reset message (E930 0x29D, 0x29A) */
    {
        OSSched sc;
        OSScClient c;
        OSMesgQueue q;
        OSMesg qb[2], m;
        memset(&sc, 0, sizeof sc);
        n64c_host_record(&sc);
        osCreateMesgQueue(&q, qb, 2);
        c.msgQ = &q; c.next = 0; sc.clientList = &c;
        logbuf[0] = 0;
        n64c_game_prenmi(&sc);
        check("prenmi_order_and_fade", !strcmp(logbuf, "123") && g_schedulerShutdownPending == 1 && g_schedulerFrameCountdown == 20);
        check("prenmi_client_told", osRecvMesg(&q, &m, OS_MESG_NOBLOCK) == 0 && m.ptr == &sc.prenmiMsg);
        g_schedulerFrameCountdown = 2;
        check("fade_runs", n64c_game_pre_retrace() == 0 && g_schedulerFrameCountdown == 1);
        check("fade_ends", n64c_game_pre_retrace() == 1);
        g_schedulerShutdownPending = 0;
    }

    /* through the real scheduler: one retrace runs both hooks */
    {
        OSSched sc = {0};
        OSMesgQueue cq;
        OSScClient cl;
        OSMesg cb[8];
        osCreateMesgQueue(&cq, cb, 8);
        n64c_host_record(&sc);
        osCreateScheduler(&sc, 0, 40, 0, 1);
        n64c_game_scheduler_attach();
        osScAddClient(&sc, &cl, &cq);
        run_idle_pumped();
        g_schedulerRetracesSinceSwap = 0; g_schedulerSwapPending = 0; g_schedulerQueuedFrameCount = 0; logbuf[0] = 0;
        frame_pumped();
        run_idle_pumped();
        check("scheduler_runs_glue", g_schedulerRetracesSinceSwap == 1 && !strcmp(logbuf, "pm") && sc.frameCount == 1);
        /* F544's game-owned buffers must gate the real task queue, including
         * tasks without SWAPBUFFER (the game swaps through its own ring). */
        n64c_set_task_handler(M_GFXTASK, render, NULL);
        t = gfx(OS_SC_NEEDS_RSP | OS_SC_NEEDS_RDP, fb0);
        g_displayedFramebufferAndRefreshRate = GW(fb0);
        g_schedulerPendingFramebuffer = 0;
        osSendMesg(&sc.commandQueue, (OSMesg){.ptr = &t}, OS_MESG_NOBLOCK);
        osSendMesg(&sc.interruptQueue, N64C_MESG_WORD(N64C_SC_CMD_MSG), OS_MESG_NOBLOCK);
        run_idle_pumped();
        check("previous_game_buffer_blocks_submission", rendered == 0 && sc.gfxListHead == &t);
        g_displayedFramebufferAndRefreshRate = 0;
        g_schedulerPendingFramebuffer = GW(fb0);
        osSendMesg(&sc.interruptQueue, N64C_MESG_WORD(N64C_SC_CMD_MSG), OS_MESG_NOBLOCK);
        run_idle_pumped();
        check("pending_game_buffer_blocks_submission", rendered == 0 && sc.gfxListHead == &t);
        g_schedulerPendingFramebuffer = 0;
        frame_pumped();
        check("released_game_buffer_submits_on_retrace", rendered == 1 && !sc.gfxListHead && sc.curRSPTask == &t && sc.curRDPTask == &t);
        /* Graphics completes asynchronously on the virtual clock, before the next VI. */
        frame_pumped();
        check("submitted_game_buffer_completes_before_next_retrace", rendered == 1 && !sc.gfxListHead && !sc.curRSPTask && !sc.curRDPTask);
        n64c_sc_set_task_ready_hook(NULL);
        /* Observe the real scheduler's event stream, not an invented event order. */
        {
            unsigned before = completed_frames;
            /* The VI can still own fb1 from the direct ring tests. Use a fresh
             * frame buffer so admission, rather than event order, cannot block. */
            g_gameSession[2].buffer = GW(completion_buffer);
            g_gameSession[2].duration = 1;
            g_schedulerSwapPending = 0;
            g_schedulerQueuedFrameCount = 0;
            completion_events = 0; completion_order[0] = 0;
            n64c_sc_set_task_hook(task_event);
            g_resourceLoadPriorityBoost = 0;
            osSetThreadPri(&g_resourceCacheWorker, g_resourceLoadIdlePriority);
            t = gfx(OS_SC_NEEDS_RSP | OS_SC_NEEDS_RDP | OS_SC_LAST_TASK, completion_buffer);
            osSendMesg(&sc.commandQueue, (OSMesg){.ptr = &t}, OS_MESG_NOBLOCK);
            osSendMesg(&sc.interruptQueue, N64C_MESG_WORD(N64C_SC_CMD_MSG), OS_MESG_NOBLOCK);
            run_idle_pumped();
            /* attach wires the command boost: the frame's command message raised the worker */
            check("scheduler_command_boosts_worker",
                  g_resourceLoadPriorityBoost == 2 && g_resourceCacheWorker.priority == g_resourceLoadBusyPriority);
            frame_pumped();
            frame_pumped();
            check("scheduler_rsp_rdp_callback_order", !strcmp(completion_order, "rdc"));
            check("scheduler_final_frame_completes_once", completed_frames == before + 1 && completed_frame == &g_gameSession[2]);
            n64c_sc_set_task_hook(n64c_game_task_event);
        }
    }
    /* jPJM4_yd2AVF: the arena opening is a cinematic, and the cartridge held its pictures to at least 4 retraces (15 a
     * second). The recorded frame lengths were never the cause: a frame completes right after a swap, so each records 1. */
    check("cinema_floor_is_two_not_four",
          n64c_cinema_frame_ticks(0) == 2 && n64c_cinema_frame_ticks(1) == 2 && n64c_cinema_frame_ticks(2) == 2);
    check("cinema_follows_slow_frames", n64c_cinema_frame_ticks(3) == 3 && n64c_cinema_frame_ticks(4) == 4 && n64c_cinema_frame_ticks(9) == 9);
    n64c_shutdown();
    return fails ? 1 : 0;
}
