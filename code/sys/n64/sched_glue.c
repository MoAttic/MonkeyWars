/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Game glue for the clean n64c scheduler. The original scheduler bodies mixed the scheduling contract (which the
 * port gets from the scheduler below) with work that belongs to the game: the retrace-time frame ring and its
 * counters, the timing statistics shown by the profiler, the screen-mode and controller-pak checks, and the
 * fade after the pre-reset interrupt. That work is done here by calling the game's own functions and data, and
 * is attached to the scheduler through its hooks. Each piece cites the RW source that states what it does:
 *   EACC = Sched_HandleRetrace (sdk/libultra/sched/sched_handleretrace.CPP, one retrace)
 *   EDA0 = Sched_HandleRspCompletion (8028DF6C_6.CPP, RSP finished)   F278 = Sched_HandleRdpCompletion (8028DF6C_6.CPP, RDP finished)
 *   FA60 = Sched_StartSelectedTasks (8028DF6C_7.CPP, task start)     E930 = Sched_RunEventLoop (8028DF6C_3.CPP, the loop)
 *   FBF0 = Sched_HandleTaskCommands (sdk/libultra/sched/sched_handletaskcommands.CPP, the command message)
 * Game symbols are plain externs; the link binds them. Game data is addressed only through its own names. */
#include "sched_glue.h"
#include "core/n64c_guestq.h"
#include "core/n64c_memory.h"
#include "ui/ui_menu.h"
#include <stddef.h>

union Gfx;

/* Every record and global the glue reads is the game's own, in the guest layout: a field that holds an address is a 32-bit
 * guest word (u32), whatever the host pointer width, so the offsets and sizes below hold on i386, LP64 and LLP64 alike
 * (unconditional asserts). A word becomes a host pointer only through guest_pointer and back through n64c_guest_word
 * (n64c_memory.h): the identity where a pointer is 32 bits, the checked RDRAM conversion on a 64-bit host. */

/* One of the game's three frame descriptors (g_gameSession): the fields the scheduler reads, at the offsets RW's
 * SchedulerFrame (COMMON/WORLDSORTENTRY.H:410) and FrameSchedule (:195) give them. */
typedef struct GameFrame {
    char pad0[0x110];
    u32 buffer;     /* 0x110: guest address of the frame buffer */
    u32 commands;   /* 0x114: guest address of the display list */
    char pad118[0x0C];
    u32 duration;   /* 0x124: retraces this frame is shown at least */
    char pad128[0x18];
} GameFrame;
_Static_assert(offsetof(GameFrame, buffer) == 0x110, "frame buffer offset");
_Static_assert(offsetof(GameFrame, commands) == 0x114, "frame commands offset");
_Static_assert(offsetof(GameFrame, duration) == 0x124, "frame duration offset");
_Static_assert(sizeof(GameFrame) == 0x140, "frame descriptor size");

/* The game's three frame descriptors. A 64-bit host reaches game data through the RDRAM arena, so a test or a port that
 * places them elsewhere names where by defining N64C_GAME_SESSION (an lvalue array of three GameFrame) before this file. */
#ifndef N64C_GAME_SESSION
extern GameFrame g_gameSession[3];
#define N64C_GAME_SESSION g_gameSession
#endif
/* COMMON/OBJRECAT20V1.H; keep the game's void-pointer ABI. */
extern void SetN64_OnFrameComplete(void *schedule);
/* The screen manager's head (COMMON/INTEGERSTATE530.H ScreenManager): `current` is the open screen's index, -1 when none. */
typedef struct GameScreens {
    u32 callback;
    s32 current;
} GameScreens;
_Static_assert(sizeof(GameScreens) == 8, "screen manager head size");
_Static_assert(offsetof(GameScreens, current) == 4, "screen manager head layout");
/* ScreenManager and ScreenEntry prefixes from COMMON/INTEGERSTATE530.H. The
 * scheduler uses the guest ABI, including the 28-byte entry stride. */
typedef struct GameScreenEntry {
    u32 primary;
    s32 owner;
    char rest[20];
} GameScreenEntry;
typedef struct GameScreenStack {
    GameScreens head;
    s32 lowIndex;
    u32 screens;    /* guest address of the entry array */
} GameScreenStack;
_Static_assert(offsetof(GameScreenStack, screens) == 0x0c, "screen entries offset");
_Static_assert(offsetof(GameScreenEntry, owner) == 4, "screen entry owner offset");
_Static_assert(sizeof(GameScreenEntry) == 28, "screen entry layout");
extern int SetN64_IsModeThirteen(void); /* the session is in its gameplay mode: a match is on, the pause menu included */
extern u32 g_screenManager;     /* guest address of the GameScreens head, 0 when none */
extern u32 g_pauseMenuState; /* Frontend_CreatePauseMenu allocates it, Frontend_DestroyPauseMenu clears it: set exactly while the pause menu is up */
extern u32 g_schedulerFramebufferSchedule[];       /* ring of frames (guest addresses) waiting for their retrace */
extern u32 g_renderFrameBufferCount;                /* ring length */
extern u32 g_schedulerFrameQueueReadIndex;                /* ring read index (retrace side) */
extern u32 g_schedulerFrameQueueWriteIndex;                /* ring write index (RDP-done side) */
extern s32 g_schedulerQueuedFrameCount;                /* frames waiting in the ring */
extern s32 g_schedulerSwapPending;                /* a frame was shown since the last retrace */
extern u32 g_schedulerRetracesSinceSwap;                /* retraces since the last shown frame */
extern u32 g_schedulerPendingFramebuffer;                /* the buffer last given to the VI */
extern u32 g_displayedFramebufferAndRefreshRate;                /* the buffer shown before it */
extern u32 g_previousFrameRetraceCount, g_secondPreviousFrameRetraceCount, g_thirdPreviousFrameRetraceCount, g_lastFrameRetraceCount; /* last four frame lengths, newest g_lastFrameRetraceCount */
extern u32 g_displayListBufferOne;   /* guest address of the display list buffer the alternate frame builds in */
extern s32 g_resourceLoadPriorityBoost;                /* retraces until a thread priority is restored */
extern s32 g_resourceLoadIdlePriority;             /* that priority */
extern s32 g_resourceLoadBusyPriority;             /* the priority a boost gives it */
extern OSThread g_resourceCacheWorker;           /* that thread */
extern s32 g_schedulerShutdownPending, g_schedulerFrameCountdown;    /* pre-reset fade: running, retraces left */
extern f32 g_schedulerVideoYScale;             /* VI y-scale the fade ends on */
extern f32 g_schedulerAudioFirstDurationScale, g_schedulerAudioSecondDurationScale, g_schedulerTaskFirstDurationScale, g_schedulerTaskSecondDurationScale, g_schedulerElapsedDurationScale; /* tick to ms scales */
extern f32 g_schedulerAccumulatedGraphicsRspDuration;                /* accumulated RSP time of the frame */
extern u64 g_schedulerAudioTaskStartTime, g_schedulerGraphicsTaskStartTime;    /* start of the audio task / of the frame's RSP work */
extern s64 g_schedulerRdpTaskStartTime, g_schedulerGraphicsFirstStartTime;    /* start of the frame's RDP work / of the frame */
extern f32 g_schedulerTaskDuration, g_schedulerAudioDuration, g_schedulerElapsedFrameDuration; /* audio, RSP and RDP milliseconds shown by the profiler */
extern s32 g_schedulerRetraceCount;                /* retraces since a graphics task finished */

extern void Control_PollControllerPaks(void);       /* controller pak poll (RENDER/80263760_5.CPP:34) */
extern void Frontend_UpdateScreenMode(void);       /* screen mode check (FRONTEND/8040B45C_22.CPP:87) */
extern void Cache_SendCompletionMessage(s32 a, s32 b); /* frame finished notice, as EDA0 calls it */
extern void SoundElement_FadeOutMusic(void);       /* the three sound shutdown calls the pre-reset message makes */
extern void SoundElement_StopAudioExceptKey(s32 arg);
extern void SoundVoicePool_StopAll(void *arg);
extern void *SoundVoicePool_GetGlobalState(void);

/* Original ticks to the unit the profiler constants scale: ((now - start) << 6) / 3 (EDA0, F278). */
static f32 span(u64 since)
{
    u64 ticks = ((osGetTime() - since) << 6u) / 3u;
    return (f32)ticks;
}

/* Before the scheduler's own retrace work: EACC lines 37-40 (priority timer), E930 event 0x29A (fade), EACC
 * lines 44-65 (frame ring). Returns non-zero when the fade has ended: the original thread then never ran
 * another retrace, so neither does the scheduler. */
int n64c_game_pre_retrace(void)
{
    if (g_schedulerShutdownPending != 0) {
        g_schedulerFrameCountdown--;
        if (g_schedulerFrameCountdown <= 0) {
            Boot_DisplayBlack(1);
            return 1;
        }
    }
    if (g_resourceLoadPriorityBoost != 0) {
        g_resourceLoadPriorityBoost--;
        if (g_resourceLoadPriorityBoost == 0)
            osSetThreadPri(&g_resourceCacheWorker, g_resourceLoadIdlePriority);
    }
    g_schedulerRetracesSinceSwap++;
    if (g_schedulerSwapPending != 0) { /* a frame was shown last retrace: restart the count, remember its length */
        g_schedulerRetracesSinceSwap = 0;
        g_schedulerSwapPending = 0;
        g_displayedFramebufferAndRefreshRate = g_schedulerPendingFramebuffer;
        g_schedulerPendingFramebuffer = 0;
    }
    if (g_schedulerQueuedFrameCount != 0) { /* a queued frame is shown once it has been up long enough */
        GameFrame *frame = guest_pointer(g_schedulerFramebufferSchedule[g_schedulerFrameQueueReadIndex]);
        if (g_schedulerRetracesSinceSwap + 1 >= frame->duration) {
            g_schedulerPendingFramebuffer = frame->buffer;
            Boot_DisplaySwap(guest_pointer(frame->buffer));
            g_schedulerQueuedFrameCount--;
            g_schedulerSwapPending++;
            g_schedulerFrameQueueReadIndex++;
            if (g_schedulerFrameQueueReadIndex >= g_renderFrameBufferCount)
                g_schedulerFrameQueueReadIndex = 0;
        }
    }
    /* EACC's yielded-task recovery and its 1200-retrace hang trap are not carried: the native RSP never yields,
     * and g_schedulerRetraceCount is only kept (EDA0 clears it) for whoever reads it. */
    g_schedulerRetraceCount++;
    return 0;
}

/* FBF0 lines 38-41, for each task the command message takes: a frame's last graphics task, while no boost runs, raises
 * the resource load worker to its busy priority for the next two retraces (the timer n64c_game_pre_retrace counts down).
 * Every frame task carries OS_SC_LAST_TASK (SETN64.c), so on the cartridge the worker (busy 14) outranks the game
 * thread (13) for two retraces after each frame submission; without this the port's worker stayed at idle 11 between
 * Cache_SubmitResourceLoadAndWait calls and the boost word read 0 where the oracle's reads 1 (sweep.md "load-boost
 * class"). */
#if __SIZEOF_POINTER__ > 4
static int is_guest_task(const void *p) { return p && !n64c_record_is_host(p); } /* the layout it was tagged with (n64c_host_record) */
static u32 glue_task_type(const OSScTask *t) { return is_guest_task(t) ? ((const N64cGuestScTask *)t)->list.type : t->list.type; }
static u32 glue_task_flags(const OSScTask *t) { return is_guest_task(t) ? ((const N64cGuestScTask *)t)->flags : t->flags; }
static u32 glue_task_fb_word(const OSScTask *t) { return is_guest_task(t) ? ((const N64cGuestScTask *)t)->framebuffer : n64c_guest_word(t->framebuffer); }
#else
static u32 glue_task_type(const OSScTask *t) { return t->list.type; }
static u32 glue_task_flags(const OSScTask *t) { return t->flags; }
static u32 glue_task_fb_word(const OSScTask *t) { return n64c_guest_word(t->framebuffer); }
#endif

void n64c_game_task_command(OSScTask *task)
{
    if (glue_task_type(task) == M_GFXTASK)
        n64c_game_sync_menu_context();
    if (glue_task_type(task) == M_GFXTASK && (glue_task_flags(task) & (u32)OS_SC_LAST_TASK)) {
        extern void R_LightsFinishFrame(void);
        R_LightsFinishFrame();
    }
    if (glue_task_type(task) == M_GFXTASK && (glue_task_flags(task) & (u32)OS_SC_LAST_TASK) && g_resourceLoadPriorityBoost == 0) {
        g_resourceLoadPriorityBoost = 2;
        osSetThreadPri(&g_resourceCacheWorker, g_resourceLoadBusyPriority);
    }
}

/* E930's loop is the scheduler task (Sched_TaskStep). E930 makes its first screen check only after a retrace (the
 * message, then EACC, then Frontend_UpdateScreenMode: n64c_game_retrace below), never at the task's start. The oracle's first
 * retrace runs when every guest thread is blocked, as the host's does here. The game thread meanwhile runs
 * Items_ResetGameOptions (resolution 0), which must come before the check's -1 branch stores the selected mode (1 with 8 MB)
 * in that same byte (g_gameSettings+0x580): a check at the start ran first, and every match then used mode 0. */

/* Which of the game's own menus is up, for the options screen (ui_menu.h): the pause menu while it exists (in play no screen is
 * open, so the screen index cannot tell it), else the frontend while a screen is open. Reads the game's data only. */
unsigned n64c_game_menu_context(void)
{
#if __SIZEOF_POINTER__ > 4
    const GameScreens *screens = n64c_guest_to_host(g_screenManager, sizeof *screens);
#else
    const GameScreens *screens = guest_pointer(g_screenManager);
#endif
    if (g_pauseMenuState) return MENU_PAUSE;
    return screens && screens->current >= 0 ? MENU_MAIN : 0;
}

/* Whether a match is on: the session runs its gameplay mode, or the pause menu, which only a match opens, is up. Both are
 * the game's own state, so no menu transition is read as a match starting or ending. */
int n64c_game_match_running(void)
{
    return SetN64_IsModeThirteen() != 0 || g_pauseMenuState != 0;
}

/* Tells the options layer which menu and screen owner is up. Called at every retrace and at every graphics task, so a
 * display list built right after a screen switch is drawn under the owner that produced it. */
void n64c_game_sync_menu_context(void)
{
#if __SIZEOF_POINTER__ > 4
    const GameScreens *head = n64c_guest_to_host(g_screenManager, sizeof *head);
#else
    const GameScreens *head = guest_pointer(g_screenManager);
#endif
    const int screen = head ? head->current : -1;
    const GameScreenStack *stack = (const GameScreenStack *)head;
    const GameScreenEntry *entries = screen >= 0 ? guest_pointer(stack->screens) : NULL;
    const int owner = entries ? entries[screen].owner : -1;
    const int root_owner = entries ? entries[0].owner : -1;
    UI_MenuContextWithOwner(n64c_game_menu_context(), screen, owner, root_owner);
    extern s32 g_selectedLevelId;
    const int playing = n64c_game_match_running();
    UI_MenuMatch(playing, playing ? g_selectedLevelId : -1);
    /* The screen size Frontend_ApplyVideoMode stored for the mode in force (N64Eng_GetScreenSize reads the same pair). */
    extern s32 g_hudReferenceViewportWidth, g_hudReferenceViewportHeight;
    UI_MenuGameScreen(g_hudReferenceViewportWidth, g_hudReferenceViewportHeight);
}

/* After the scheduler has told its clients about the retrace: EACC's last call, then E930's screen mode check. */
void n64c_game_retrace(void)
{
    Control_PollControllerPaks();
    Frontend_UpdateScreenMode();
    n64c_game_sync_menu_context();
}

/* F544/F9C0 also exclude the previous and pending frame-ring buffers. The
 * scheduler owns the common current/next VI checks; these extra owners belong
 * to the game's retrace bookkeeping above. Without this check, synchronous
 * task completion can resubmit frames forever without yielding to retrace. */
int n64c_game_task_ready(const OSScTask *task)
{
    u32 buffer = glue_task_fb_word(task);
    return buffer != g_displayedFramebufferAndRefreshRate && buffer != g_schedulerPendingFramebuffer;
}

/* The descriptor the task's frame buffer belongs to; the first when it matches none (EDA0, F278). The buffer is compared as
 * the guest word the descriptors hold. */
static GameFrame *frame_of(const OSScTask *t)
{
    const u32 buffer = glue_task_fb_word(t);
    int i;
    for (i = 1; i < 3; i++)
        if (buffer != N64C_GAME_SESSION[0].buffer && buffer == N64C_GAME_SESSION[i].buffer)
            return &N64C_GAME_SESSION[i];
    return &N64C_GAME_SESSION[0];
}

/* FA60 (lines 8-10, 15-24 of the start), EDA0 (RSP done) and F278 (RDP done) as they touch game data. */
void n64c_game_task_event(OSSched *sc, OSScTask *t, N64cScTaskEvent event)
{
    u32 kind = glue_task_type(t);
    int last = kind == M_GFXTASK && (glue_task_flags(t) & (u32)OS_SC_LAST_TASK);
    u64 now;
    GameFrame *frame;
    (void)sc;
    switch (event) {
    case N64C_SC_TASK_START: /* a task is never resumed here, so the "not yielded" tests of FA60 always hold */
        if (last)
            g_schedulerRdpTaskStartTime = (s64)osGetTime();
        now = osGetTime();
        if (kind == M_AUDTASK) {
            g_schedulerAudioTaskStartTime = now;
        } else if (last) {
            g_schedulerGraphicsTaskStartTime = now;
            g_schedulerGraphicsFirstStartTime = (s64)now;
            g_schedulerAccumulatedGraphicsRspDuration = 0;
        }
        break;
    case N64C_SC_RSP_DONE:
        if (kind == M_GFXTASK) {
            g_schedulerRetraceCount = 0;
            if (last) {
                g_schedulerAccumulatedGraphicsRspDuration += span(g_schedulerGraphicsTaskStartTime) * g_schedulerAudioSecondDurationScale;
                g_schedulerAudioDuration = g_schedulerAccumulatedGraphicsRspDuration;
                g_schedulerTaskDuration = span(g_schedulerAudioTaskStartTime) * g_schedulerTaskFirstDurationScale;
                frame = frame_of(t);
                Cache_SendCompletionMessage(0, frame->commands == g_displayListBufferOne);  /* guest words, as the game stores them */
            }
        } else {
            g_schedulerTaskDuration = span(g_schedulerAudioTaskStartTime) * g_schedulerTaskSecondDurationScale;
        }
        break;
    case N64C_SC_RDP_DONE:
        if (!last)
            break;
        g_schedulerElapsedFrameDuration = span((u64)g_schedulerRdpTaskStartTime) * g_schedulerElapsedDurationScale;
        frame = frame_of(t);
        g_thirdPreviousFrameRetraceCount = g_secondPreviousFrameRetraceCount; /* shift the four-frame length history */
        g_secondPreviousFrameRetraceCount = g_previousFrameRetraceCount;
        g_previousFrameRetraceCount = g_lastFrameRetraceCount;
        g_lastFrameRetraceCount = g_schedulerRetracesSinceSwap + 1;
        if (g_lastFrameRetraceCount >= frame->duration && g_schedulerQueuedFrameCount == 0 && g_schedulerSwapPending == 0) {
            g_schedulerPendingFramebuffer = frame->buffer; /* long enough already: show it now */
            Boot_DisplaySwap(guest_pointer(frame->buffer));
            g_schedulerSwapPending++;
        } else { /* otherwise it waits in the ring for its retrace */
            g_schedulerQueuedFrameCount++;
            g_schedulerFramebufferSchedule[g_schedulerFrameQueueWriteIndex] = n64c_guest_word(frame);
            g_schedulerFrameQueueWriteIndex++;
            if (g_schedulerFrameQueueWriteIndex >= g_renderFrameBufferCount)
                g_schedulerFrameQueueWriteIndex = 0;
        }
        SetN64_OnFrameComplete(frame);
        break;
    }
}

/* E930 event 0x29D: the game stops its sound, tells every client the reset is coming (the scheduler's own
 * pre-reset record), and starts the fade that n64c_game_pre_retrace runs down. */
void n64c_game_prenmi(OSSched *sc)
{
    SoundElement_FadeOutMusic();
    SoundElement_StopAudioExceptKey(-1);
    SoundVoicePool_StopAll(SoundVoicePool_GetGlobalState());
    g_schedulerShutdownPending = 1;
    g_schedulerFrameCountdown = 0x14;
    (void)sc;
}

/* ---- the task scheduler ----
 * The game's scheduler as the game sees it: tasks arrive on the command queue, one runs at a time, the RSP and the RDP finish
 * it together, the task's own queue hears of it, and every client hears every retrace. The interrupt queue (the game made
 * it, Sched_InitializeSchedulerThread) carries the retrace, the task done and the command messages to Sched_TaskStep, a
 * native task. Audio plays through the native mixer, so a task here is a graphics task. */
enum { SC_PENDING_MAX = 8, SC_CLIENTS_MAX = 4 };
static OSSched *sc_self;
static OSMesgQueue *sc_clients[SC_CLIENTS_MAX];
static unsigned sc_client_count;
static OSScTask *sc_pending[SC_PENDING_MAX];
static unsigned sc_pending_count;
static OSScTask *sc_running;
#if __SIZEOF_POINTER__ > 4
static void *sc_task_fb(const OSScTask *t) { return is_guest_task(t) ? guest_pointer(((const N64cGuestScTask *)t)->framebuffer) : t->framebuffer; }
static OSTask *sc_task_list(OSScTask *t) { return is_guest_task(t) ? (OSTask *)&((N64cGuestScTask *)t)->list : &t->list; }
static OSMesgQueue *sc_task_msgq(const OSScTask *t) { return is_guest_task(t) ? (OSMesgQueue *)guest_pointer(((const N64cGuestScTask *)t)->msgQ) : t->msgQ; }
static OSMesg sc_task_msg(const OSScTask *t)
{
    if (is_guest_task(t)) {
        u32 w = ((const N64cGuestScTask *)t)->msg;
        void *p = guest_pointer(w);
        return (OSMesg){.ptr = p ? p : (void *)(uintptr_t)w};
    }
    return t->msg;
}
static OSMesgQueue *sc_intq(OSSched *sc) { return is_guest_task(sc) ? (OSMesgQueue *)((N64cGuestSched *)sc)->interruptQueue : &sc->interruptQueue; }
static OSMesgQueue *sc_cmdq(OSSched *sc) { return is_guest_task(sc) ? (OSMesgQueue *)((N64cGuestSched *)sc)->commandQueue : &sc->commandQueue; }
static s32 sc_queue_depth(OSMesgQueue *q) { return n64c_mesg_queue_is_guest(q) ? ((const s32 *)q)[2] : q->validCount; }
static void *sc_prenmi_message(OSSched *sc) { return is_guest_task(sc) ? (void *)&((N64cGuestSched *)sc)->prenmiMsg : (void *)&sc->prenmiMsg; }
#else
static void *sc_task_fb(const OSScTask *t) { return t->framebuffer; }
static OSTask *sc_task_list(OSScTask *t) { return &t->list; }
static OSMesgQueue *sc_task_msgq(const OSScTask *t) { return t->msgQ; }
static OSMesg sc_task_msg(const OSScTask *t) { return t->msg; }
static OSMesgQueue *sc_intq(OSSched *sc) { return &sc->interruptQueue; }
static OSMesgQueue *sc_cmdq(OSSched *sc) { return &sc->commandQueue; }
static s32 sc_queue_depth(OSMesgQueue *q) { return q->validCount; }
static void *sc_prenmi_message(OSSched *sc) { return &sc->prenmiMsg; }
#endif

/* A client hears every retrace through its own queue. */
void osScAddClient(OSSched *sc, OSScClient *client, OSMesgQueue *msgQ)
{
    (void)sc;
    (void)client;
    if (sc_client_count == SC_CLIENTS_MAX) n64c_memory_stop("sched-client-table-full");
    sc_clients[sc_client_count++] = msgQ;
}
/* The queue a client posts to: submitted tasks wake the scheduler through it. */
OSMesgQueue *osScGetCmdQ(OSSched *sc) { return sc_intq(sc); }

static void sc_enqueue(OSScTask *t)
{
    if (sc_pending_count == SC_PENDING_MAX) n64c_memory_stop("sched-task-queue-full");
    sc_pending[sc_pending_count++] = t;
}
/* Take every task waiting on the command queue. command: the command message's drain, whose tasks the game's command hook
 * sees first; the retrace's drain calls no hook. */
static void sc_drain(OSSched *sc, int command)
{
    OSMesg m;
    while (osRecvMesg(sc_cmdq(sc), &m, OS_MESG_NOBLOCK) == 0)
        if (m.ptr) {
            if (command)
                n64c_game_task_command(m.ptr);
            sc_enqueue(m.ptr);
        }
}
/* Start the oldest task when none runs. A graphics task waits while its buffer is the one on screen or the game says the
 * frame ring has no room. */
static void sc_schedule(OSSched *sc)
{
    if (sc_running || !sc_pending_count) return;
    OSScTask *t = sc_pending[0];
    if (glue_task_type(t) == M_GFXTASK) {
        void *fb = sc_task_fb(t);
        if ((fb && fb == Boot_DisplayCurrent()) || !n64c_game_task_ready(t)) return;
    }
    for (unsigned i = 1; i < sc_pending_count; i++) sc_pending[i - 1] = sc_pending[i];
    sc_pending_count--;
    sc_running = t;
    n64c_game_task_event(sc, t, N64C_SC_TASK_START);
    osSpTaskLoad(sc_task_list(t));
    osSpTaskStartGo(sc_task_list(t));
}
/* The RSP and the RDP are done with the task. The task's queue hears of it as the RSP finishes, the buffer changes hands once
 * the RDP has finished too. */
static void sc_task_done(OSSched *sc)
{
    OSScTask *t = sc_running;
    if (!t) return;
    sc_running = NULL;
    const u32 kind = glue_task_type(t);
    const u32 flags = glue_task_flags(t);
    n64c_game_task_event(sc, t, N64C_SC_RSP_DONE);
    OSMesgQueue *mq = sc_task_msgq(t);
    if (mq && (kind != M_GFXTASK || (flags & (u32)OS_SC_LAST_TASK)))
        osSendMesg(mq, sc_task_msg(t), OS_MESG_BLOCK);
    if (kind == M_GFXTASK) {
        n64c_game_task_event(sc, t, N64C_SC_RDP_DONE);
        if ((flags & (u32)OS_SC_LAST_TASK) && (flags & (u32)OS_SC_SWAPBUFFER))
            Boot_DisplaySwap(sc_task_fb(t));
    }
    sc_schedule(sc);
}
static void sc_retrace(OSSched *sc)
{
    if (n64c_game_pre_retrace())
        return;
    sc_drain(sc, 0);
    sc_schedule(sc);
    for (unsigned i = 0; i < sc_client_count; i++)
        /* The cartridge's scheduler drops retrace notifications once two messages are pending. */
        if (sc_queue_depth(sc_clients[i]) < 2)
            osSendMesg(sc_clients[i], (OSMesg){.ptr = sc}, OS_MESG_NOBLOCK);
    n64c_game_retrace();
}
/* The pre-reset message: the game stops its sound and starts the fade, and every client hears the reset is coming. */
static void sc_prenmi(OSSched *sc)
{
    n64c_game_prenmi(sc);
    for (unsigned i = 0; i < sc_client_count; i++)
        osSendMesg(sc_clients[i], (OSMesg){.ptr = sc_prenmi_message(sc)}, OS_MESG_NOBLOCK);
}
/* One interrupt queue message of the scheduler, run as a native task step with no thread and no stack. */
void Sched_TaskStep(void *message, unsigned guest_word, void *arg)
{
    OSSched *sc = arg;
    const OSMesg m = {.ptr = message};
    (void)guest_word;
    sc_self = sc;
    /* The whole slot is the key: on a 64-bit host the low half of a task pointer is never taken for a word. */
    switch (n64c_mesg_key(m)) {
    case N64C_SC_RETRACE_MSG:
        sc_retrace(sc);
        break;
    case N64C_SC_SP_DONE_MSG:
        sc_task_done(sc);
        break;
    case N64C_SC_CMD_MSG:
        sc_drain(sc, 1);
        sc_schedule(sc);
        break;
    case N64C_SC_PRENMI_MSG:
        sc_prenmi(sc);
        break;
    default:   /* a task posted straight to the queue osScGetCmdQ returned */
        if (m.ptr) {
            sc_enqueue(m.ptr);
            sc_schedule(sc);
        }
    }
}

/* The game has no thread. The first tick is the game's start (version text, floating point control, bring up); every later one
 * serves the scheduler message that is waiting in the game's queue. */
extern OSMesgQueue g_gameSchedulerMessageQueue;
extern void SetN64_RunGameThread(void);
extern void SetN64_RunGameLoop(void *session);
static int game_started;
static void game_tick(void)
{
    if (!game_started) {
        game_started = 1;
        SetN64_RunGameThread();
        return;
    }
    SetN64_RunGameLoop(N64C_GAME_SESSION);
}

void n64c_game_scheduler_attach(void)
{
    game_started = 0;
    Sys_OsSetTick(&g_gameSchedulerMessageQueue, game_tick);
    sc_client_count = 0;
    sc_pending_count = 0;
    sc_running = NULL;
}
