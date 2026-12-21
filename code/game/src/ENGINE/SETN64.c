#include "include_asm.h"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/GAME_SESSION.H"
#include "TYPES.H"
#include "COMMON/GFX.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "RENDER/SESSION_HANDLER_AND_RENDER_STATE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SCENE_FRAME_AND_EFFECT_UPDATES.H"
#include "COMMON/CACHE_ALLOCATERESOURCE.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GROUP.H"
#include "COMMON/STATERECAT34.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/WORLDSORTENTRY.H"
#include "COMMON/OBJRECAT20V1.H"
#include "COMMON/LEVEL.H"
#include "CAMERA/CCINEMA_RESETSEQUENCECONTEXT.H"
#include "OVLGAME/MATCH_INITPARTICLEQUAD.H"
#include "RENDER/SETN64.H"
#include "RENDER/SETN64_ADVANCEDISPLAYFRAME.H"
#include "RENDER/SETN64_UPDATEFADETRANSITION.H"
#include "COMMON/HOST_LIBC.H"
#include "TYPES.H"
#include "n64c_guest_os.h"
#include "RESMGR/X_PLUS.H"
#include "OVLGAME/NOTE_RELEASERENDERBUFFERS.H"
#include "RESMGR/TSMOS_UPDATEFRONTEND.H"
#include "TEXTURE/AUDIOMGR_INITHEAP.H"

void SetN64_InitFrameRing(RenderState *state) {
    u32 i, count, previous, next;
    CGameStatus *counters;
    Frame *view;
#if __SIZEOF_POINTER__ > 4
    osCreateMesgQueue(&g_gameSchedulerMessageQueue, GUEST_PTR(GUEST_WORD(s32, g_gameSchedulerMessages), void **), 4096);
    XPlus_FillMemory(g_schedulerThreadStack, 7, 0x2000);
    Sched_InitializeSchedulerThread((void *)&g_systemScheduler, GUEST_WORD(s32, (g_schedulerThreadStack + 0x2000)), g_schedulerThreadPriority, 0, 1);
#else
#line 39
    osCreateMesgQueue(&g_gameSchedulerMessageQueue, GUEST_PTR(g_gameSchedulerMessages, void *), 4096);
    XPlus_FillMemory(g_schedulerThreadStack, 7, 0x2000);
    Sched_InitializeSchedulerThread((void *)&g_systemScheduler, (s32)(g_schedulerThreadStack + 0x2000), g_schedulerThreadPriority, 0, 1);
#endif
#line 42
    osScAddClient(&g_systemScheduler, &g_gameSchedulerClient, &g_gameSchedulerMessageQueue);
    state->handle = -1;
    SetN64_BeginSessionFadeIn(state);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_displayListCursor, 0);
#else
#line 45
    g_displayListCursor = 0;
#endif
    guMtxIdent((void *)&g_skyEffectProjectionMatrix);
    if (g_systemBootMarkerComparison) {
        Control_ResetActorSnapshot();
        Items_ResetGameOptions(&g_gameSettings);
    }
    i = 0;
    CCinema_ResetSequenceContext();
    Match_InitParticleQuad();
    Ovlgame_InitializeRenderDirection(&state->settings);
    count = g_renderFrameBufferCount;
    state->transitionBlocked = 0;
    state->enabled = 1;
    state->reservedTransitionState = 0;
    state->clockPaused = 0;
    counters = &g_gameSettings.counters;
    counters->first = 0;
    counters->m_bCreditsSeenOnce = 0;
    view = state->ring.views;
    if (count) do {
        previous = count - 1;
        previous = (i + previous) % count;
        next = count + 1;
        next = (i + next) % count;
        view->done.type = 2;
#if __SIZEOF_POINTER__ > 4
        view->colorImage = GUEST_WORD(unsigned int, GUEST_GET(g_colorImageBuffers[i], void *));

        view->previous = GUEST_WORD(unsigned int, &state->ring.views[previous]);
        view->next = GUEST_WORD(unsigned int, &state->ring.views[next]);
#else
#line 73
        view->colorImage = g_colorImageBuffers[i];

        view->previous = &state->ring.views[previous];
        view->next = &state->ring.views[next];
#endif
#line 77
        SetN64_ClearFrameDirection(view++);
        ++i;
        count = g_renderFrameBufferCount;

    } while (i < count);
    SetN64_AdvanceDisplayFrame(&state->ring.display);
    SoundElement_InitializeContext();
}

#include "COMMON/GAME_SESSION.H"
#include "COMMON/DISPLAY.H"
#include "COMMON/MENURECAT24.H"
#include "COMMON/BOOT_TV_TYPE.H"
#include "SYSTEM/VIMGR.H"
#if defined(VERSION_EU)
extern void System_CreateVideoManagerEu(s32 pri);
#endif
#include "COMMON/RECORDRECAT1C.H"
extern struct RenderBufferResources g_renderResourceRecord; /* the render buffer record */
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_gameSchedulerMessage;
#else
#line 113
extern s16 *g_gameSchedulerMessage;
#endif
extern s32 g_schedulerRetracesSinceSwap;
extern s32 g_schedulerSwapPending;
extern s32 g_schedulerFrameQueueWriteIndex;
extern s32 g_schedulerQueuedFrameCount;
extern s32 g_schedulerFrameQueueReadIndex;
extern s32 g_schedulerPendingFramebuffer;
#if defined(VERSION_US_REV1)
extern char addrLow_Tengine_QueryArtsendOverride[];
extern void Libultra_SetDebugLinkCallback(void *segment);
#endif
extern void n64c_vi_black(s32 active);
extern void Pools_ResetPlayers(void *players);
extern void Player_ResetMenuPool(void *menu);
extern void CCollision_Initialize(void);
extern s32 Defs_ReadResourceWord(s32 size);
extern void Scene_LoadSceneResources(Shared_World *world, s32 resource);
extern s16 Ovlgame_InitializeControllerSession(void);
extern void Hud_ResetHudCharTables(void *hud);
extern void SetN64_BeginModeTransition(GameSession *session, s32 targetMode);
extern void SetN64_UpdateGameMode(void *session);
extern void SetN64_UpdateFrameTiming(void *session);
/* The game settings record and its round counters. */
static inline Shared_Game *currentGame(void) {
    return &g_gameSettings;
}
static inline CGameStatus *gameStatus(void) {
    return &g_gameSettings.counters;
}
/* Main game thread: brings up video and the overlays, clears the frame buffers, starts the menu and
   player state, then serves the scheduler's messages forever. */
void SetN64_RunGameLoop(GameSession *session) {
    u32 i;
    s16 *msg;
    Audiomgr_InitHeap();
#if defined(VERSION_EU)
    System_CreateVideoManagerEu(254);
#else
    System_CreateVideoManager(254);
#endif
    n64c_vi_black(1);
#if defined(VERSION_US) || defined(VERSION_US_REV1)
    if (g_consoleTvType != 1 && g_consoleTvType != 2) {
#else
    if (g_consoleTvType != 0) {
#endif
        for (;;) {
        }
    }
    Note_ClearRenderRecord(&g_renderResourceRecord);
    Note_AllocateRenderBuffers(&g_renderResourceRecord);
#if __SIZEOF_POINTER__ > 4
    n64c_vi_swap_buffer(GUEST_WORD(s32, GUEST_GET(g_colorImageBuffers[0], void *)));
#else
#line 148
    n64c_vi_swap_buffer((s32)g_colorImageBuffers[0]);
#endif
#line 149
    n64c_vi_black(0);
    if (g_consoleTvType == 0) {
        g_displayedFramebufferAndRefreshRate[1] = 50.0f;
    } else {
        g_displayedFramebufferAndRefreshRate[1] = 60.0f;
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_gameSchedulerMessage, 0);
#else
#line 155
    g_gameSchedulerMessage = 0;
#endif
    g_gameModeTransitionFrames = 2;
    g_schedulerRetracesSinceSwap = 0;
    g_lastFrameRetraceCount = 0;
    g_previousFrameRetraceCount = 0;
    g_secondPreviousFrameRetraceCount = 0;
    g_thirdPreviousFrameRetraceCount = 0;
    g_schedulerSwapPending = 0;
    g_schedulerFrameQueueWriteIndex = 0;
    g_schedulerQueuedFrameCount = 0;
    g_schedulerFrameQueueReadIndex = 0;
    g_displayedFramebufferAndRefreshRate[0] = 0.0f;
    g_schedulerPendingFramebuffer = 0;
    SetN64_InitFrameRing((RenderState *)session);
#if defined(VERSION_US_REV1)
    Libultra_SetDebugLinkCallback(addrLow_Tengine_QueryArtsendOverride);
#endif
    for (i = 0; i < g_renderFrameBufferCount; i++) {
#if __SIZEOF_POINTER__ > 4
        XPlus_FillMemory(GUEST_GET(g_colorImageBuffers[i], void *), 0, g_hudReferenceViewportWidth * g_hudReferenceViewportHeight * 2);
#else
#line 174
        XPlus_FillMemory(g_colorImageBuffers[i], 0, g_hudReferenceViewportWidth * g_hudReferenceViewportHeight * 2);
#endif
    }
    Pools_ResetPlayers(session->players);
    Player_ResetMenuPool(session->menu);
    CCollision_Initialize();
    session->resource = Defs_ReadResourceWord(24) & 0x3FFFFFFF;
    Pools_ResetActorPools(session->players, 0);
    Player_InitializePlayerPool(session->menu, 0, 0);
    Scene_LoadSceneResources(&g_world, session->resource);
    if (g_controllerPresenceBits[0] == 0) {
        Ovlgame_InitializeControllerSession();
    }
    Hud_ResetHudCharTables(&session->hud);
    Note_AllocateScratchBuffer();
    Tsmos_InitFrontendOnce();
    SmXlate_SwitchScreen(2);
    g_frontendEntryState = 3;
    g_pakScanActive = 0;
    g_pakRecheckRequested = 0;
    g_pakRequestLatched = 0;
    g_pakUsable = 1;
    g_pakProbeRequested = 0;
    Control_EnableAllControllerPaks();
    gameStatus()->transitionActive = 0;
    SetN64_BeginModeTransition(session, 0);
    for (;;) {
        Shared_Game *game = currentGame();
#if __SIZEOF_POINTER__ > 4
        {
            OSMesg schedMsg;
            osRecvMesg(&g_gameSchedulerMessageQueue, &schedMsg, 1);
            msg = GUEST_PTR(schedMsg, s32 *);
            GUEST_SET(g_gameSchedulerMessage, msg);
        }
#else
#line 222
        osRecvMesg(&g_gameSchedulerMessageQueue, (OSMesg *)&g_gameSchedulerMessage, 1);
        msg = g_gameSchedulerMessage;
#endif
#line 224
        switch (*msg) {
        case 1:
            SetN64_UpdateGameMode(session);
            break;
        case 2:
            if (msg == &session->ring.frames[0].done.type) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_currentTaskFrame, &session->ring.frames[0]);
#else
#line 233
                g_currentTaskFrame = &session->ring.frames[0];
#endif
            } else if (msg == &session->ring.frames[1].done.type) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_currentTaskFrame, &session->ring.frames[1]);
#else
#line 235
                g_currentTaskFrame = &session->ring.frames[1];
#endif
            } else if (msg == &session->ring.frames[2].done.type) {
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(g_currentTaskFrame, &session->ring.frames[2]);
#else
#line 237
                g_currentTaskFrame = &session->ring.frames[2];
#endif
            }
            if (session->mode == 20) {
                g_gameModeTransitionFrames++;
            } else {
                SetN64_UpdateFrameTiming(session);
            }
            /* The ROM keeps only the hoisted &g_gameSettings of this test: the store is dead (the next receive overwrites msg). */
            if (game->flags) {
                msg = 0;
            }
            break;
        case 4:
            g_systemBootMarker = 0;
            Control_ResetControllerProfiles();
            Control_SetControllerMode(0);
            session->fastFade = 1;
            session->transitionBlocked = 1;
            SetN64_SetTransitionTarget(session, 20);
            break;
        }
    }
}

#include "abi.h"
#include "TYPES.H"
#include "COMMON/GFX.H"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "gbi.h"

#include "COMMON/DISPLAY.H"
extern UnitVp g_fullScreenViewports[];
extern s32 g_lightingBufferIndex;

#include "COMMON/VIDEO_DIMENSIONS.H"
#if __SIZEOF_POINTER__ > 4
#include "render/native_queue.h"
extern void n64c_native_view_viewport(const void *record, unsigned int screen_width, unsigned int screen_height);
extern void n64c_native_view_reset(void);
#endif
/* Starts the frame display list in the current ring buffer: segment 0, the two setup lists, the depth image, a
 * full-screen viewport (SCREEN_WD x SCREEN_HT) in g_fullScreenViewports_Setn64[g_lightingBufferIndex] and a full-screen scissor. */
void SetN64_BeginFrameDisplayList(void *world) {
    UnitVp *viewport;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_displayListCursor, GUEST_PTR(GUEST_GET(g_gameSession.ring.current, Frame *)->commands, Gfx *));
    /* The native submissions of this frame belong to its list (render/native_queue.h), on no view loaded yet. */
    n64c_native_queue_begin(GUEST_PTR(GUEST_GET(g_gameSession.ring.current, Frame *)->commands, const void *));
    n64c_native_view_reset();
#else
#line 260
    g_displayListCursor = g_gameSession.ring.current->commands;
#endif
#line 261
#if __SIZEOF_POINTER__ > 4
    gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0);
#else
#line 261
    gSPSegment(g_displayListCursor++, 0, 0);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), &g_cameraViewDisplayListFirst);
#else
#line 262
    gSPDisplayList(g_displayListCursor++, &g_cameraViewDisplayListFirst);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), &g_cameraViewDisplayListSecond_de);
#else
#line 263
    gSPDisplayList(g_displayListCursor++, &g_cameraViewDisplayListSecond_de);
#endif
    viewport = &g_fullScreenViewports[g_lightingBufferIndex];
#if __SIZEOF_POINTER__ > 4
    gDPSetDepthImage(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), GUEST_GET(g_depthImageBuffer, void *));
#else
#line 265
    gDPSetDepthImage(g_displayListCursor++, g_depthImageBuffer);
#endif
    viewport->vscale[0] = SCREEN_WD * 2;
    viewport->vscale[1] = SCREEN_HT * 2;
    viewport->vscale[2] = 1023;
    viewport->vscale[3] = 0;
    viewport->vtrans[0] = SCREEN_WD * 2;
    viewport->vtrans[1] = SCREEN_HT * 2;
    viewport->vtrans[2] = 0;
    viewport->vtrans[3] = 0;
#if __SIZEOF_POINTER__ > 4
    n64c_native_view_viewport(viewport, SCREEN_WD, SCREEN_HT);
    gSPViewport(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), viewport);
#else
#line 274
    gSPViewport(g_displayListCursor++, viewport);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetScissor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_SC_NON_INTERLACE, 0, 0, SCREEN_WD - 1, SCREEN_HT - 1);
#else
#line 275
    gDPSetScissor(g_displayListCursor++, G_SC_NON_INTERLACE, 0, 0, SCREEN_WD - 1, SCREEN_HT - 1);
#endif
}

/* rspboot text is 0xD0 bytes: it ends where the first graphics microcode text (g_graphicsMicrocodeText) starts. */
extern u64 rspbootTextStart[], rspbootTextEnd[], g_graphicsMicrocodeText[], g_graphicsMicrocodeData[], g_alternateGraphicsMicrocodeText[], g_alternateGraphicsMicrocodeData[], g_graphicsTaskYieldBuffer[];
extern u32 g_gameFrameCounter, g_gameLoopFrameCount;
#if __SIZEOF_POINTER__ > 4
extern void Sched_SendSchedulerTask(void *, void *);
#else
extern void Sched_SendSchedulerTask(int, int);
#endif
/* Fills the frame's graphics task (and the second one when the frame is dual), hands them to the scheduler,
   then advances the ring and gives the next frame the other pair of command buffers. */
void SetN64_SubmitFrameTasks(Display *display, Frame *frame)
{
    OSScTask_s *task;
    task = &frame->task;
    {
        s32 size, bytes;
        u64 *base;
#if __SIZEOF_POINTER__ > 4
        task->list.data_ptr = GUEST_WORD(unsigned int, GUEST_PTR(frame->commands, u64 *));
#else
#line 292
        task->list.data_ptr = (u64 *)frame->commands;
#endif
#line 293
        bytes = frame->commandBytes;
        size = g_graphicsMicrocodeTextSize;
        task->list.type = 1;
#if __SIZEOF_POINTER__ > 4
        task->list.ucode_boot = GUEST_WORD(unsigned int, rspbootTextStart);
#else
#line 296
        task->list.ucode_boot = rspbootTextStart;
#endif
#line 297
#if __SIZEOF_POINTER__ > 4
        base = GUEST_GET(g_graphicsMicrocodeDataSize, u64 *);
#else
#line 297
        base = g_graphicsMicrocodeDataSize;
#endif
        task->list.ucode_boot_size = (u8 *)rspbootTextEnd - (u8 *)rspbootTextStart;
        task->list.ucode_size = 0x1000;
        task->list.ucode_data_size = 0x800;
#if __SIZEOF_POINTER__ > 4
        task->list.yield_data_ptr = GUEST_WORD(unsigned int, g_graphicsTaskYieldBuffer);
        task->list.yield_data_size = 3072;
        task->list.ucode = GUEST_WORD(unsigned int, g_graphicsMicrocodeText);
        task->list.ucode_data = GUEST_WORD(unsigned int, g_graphicsMicrocodeData);
#else
#line 301
        task->list.yield_data_ptr = g_graphicsTaskYieldBuffer;
        task->list.yield_data_size = 3072;
        task->list.ucode = g_graphicsMicrocodeText;
        task->list.ucode_data = g_graphicsMicrocodeData;
#endif
#line 305
        task->list.flags = 0;
        task->list.dram_stack = 0;
        task->list.dram_stack_size = 0;
#if __SIZEOF_POINTER__ > 4
        task->list.output_buff = GUEST_WORD(unsigned int, base);
        task->list.output_buff_size = GUEST_WORD(unsigned int, (u64 *)((u8 *)base + size));
#else
#line 308
        task->list.output_buff = base;
        task->list.output_buff_size = (u64 *)((u8 *)base + size);
#endif
#line 310
        task->list.data_size = bytes;
    }
    frame->task.next = 0;
#if __SIZEOF_POINTER__ > 4
    task->msgQ = GUEST_WORD(unsigned int, &g_gameSchedulerMessageQueue);
    task->msg = GUEST_WORD(unsigned int, &frame->done);
#else
#line 313
    task->msgQ = &g_gameSchedulerMessageQueue;
    task->msg = &frame->done;
#endif
#line 315
    task->framebuffer = frame->colorImage;
    if (frame->dual) task->flags = 3; else task->flags = 0x23;
    if (frame->dual) {
        s32 size, bytes;
        u64 *base;
        task = &frame->secondTask;
#if __SIZEOF_POINTER__ > 4
        task->list.data_ptr = GUEST_WORD(unsigned int, GUEST_PTR(frame->secondCommands, u64 *));
#else
#line 321
        task->list.data_ptr = (u64 *)frame->secondCommands;
#endif
#line 322
        bytes = frame->secondCommandBytes;
        size = g_graphicsMicrocodeTextSize;
        task->list.type = 1;
#if __SIZEOF_POINTER__ > 4
        task->list.ucode_boot = GUEST_WORD(unsigned int, rspbootTextStart);
#else
#line 325
        task->list.ucode_boot = rspbootTextStart;
#endif
#line 326
#if __SIZEOF_POINTER__ > 4
        base = GUEST_GET(g_graphicsMicrocodeDataSize, u64 *);
#else
#line 326
        base = g_graphicsMicrocodeDataSize;
#endif
        task->list.ucode_boot_size = (u8 *)rspbootTextEnd - (u8 *)rspbootTextStart;
        task->list.ucode_size = 0x1000;
        task->list.ucode_data_size = 0x800;
#if __SIZEOF_POINTER__ > 4
        task->list.yield_data_ptr = GUEST_WORD(unsigned int, g_graphicsTaskYieldBuffer);
        task->list.yield_data_size = 3072;
        task->list.ucode = GUEST_WORD(unsigned int, g_alternateGraphicsMicrocodeText);
        task->list.ucode_data = GUEST_WORD(unsigned int, g_alternateGraphicsMicrocodeData);
#else
#line 330
        task->list.yield_data_ptr = g_graphicsTaskYieldBuffer;
        task->list.yield_data_size = 3072;
        task->list.ucode = g_alternateGraphicsMicrocodeText;
        task->list.ucode_data = g_alternateGraphicsMicrocodeData;
#endif
#line 334
        task->list.flags = 0;
        task->list.dram_stack = 0;
        task->list.dram_stack_size = 0;
#if __SIZEOF_POINTER__ > 4
        task->list.output_buff = GUEST_WORD(unsigned int, base);
        task->list.output_buff_size = GUEST_WORD(unsigned int, (u64 *)((u8 *)base + size));
#else
#line 337
        task->list.output_buff = base;
        task->list.output_buff_size = (u64 *)((u8 *)base + size);
#endif
#line 339
        task->list.data_size = bytes;
        frame->secondTask.next = 0;
        task->flags = 0x23;
#if __SIZEOF_POINTER__ > 4
        task->msgQ = GUEST_WORD(unsigned int, &g_gameSchedulerMessageQueue);
        task->msg = GUEST_WORD(unsigned int, &frame->done);
#else
#line 342
        task->msgQ = &g_gameSchedulerMessageQueue;
        task->msg = &frame->done;
#endif
#line 344
        task->framebuffer = frame->colorImage;
    }
#if __SIZEOF_POINTER__ > 4
    Sched_SendSchedulerTask(&g_systemScheduler, &frame->task);
#else
    Sched_SendSchedulerTask(GUEST_WORD(int, &g_systemScheduler), GUEST_WORD(int, &frame->task));
#endif
#if __SIZEOF_POINTER__ > 4
    if (frame->dual) Sched_SendSchedulerTask(&g_systemScheduler, &frame->secondTask);
#else
    if (frame->dual) Sched_SendSchedulerTask(GUEST_WORD(int, &g_systemScheduler), GUEST_WORD(int, &frame->secondTask));
#endif
    g_gameFrameCounter++;
    g_gameLoopFrameCount++;
    g_lightingBufferIndex ^= 1;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(display->current, &display->frames[g_gameFrameCounter % g_renderFrameBufferCount]);
#else
#line 352
    display->current = &display->frames[g_gameFrameCounter % g_renderFrameBufferCount];
#endif
#line 353
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(display->current, Frame *)->commands = GUEST_WORD(unsigned int, displayListBuffer(g_lightingBufferIndex ? g_displayListBufferOne : g_displayListBufferZero));
#else
#line 353
    display->current->commands = g_lightingBufferIndex ? g_displayListBufferOne : g_displayListBufferZero;
#endif
#line 354
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(display->current, Frame *)->secondCommands = GUEST_WORD(unsigned int, displayListBuffer(g_lightingBufferIndex ? g_secondaryDisplayListBufferZero : g_secondaryDisplayListBufferOne));
#else
#line 354
    display->current->secondCommands = g_lightingBufferIndex ? g_secondaryDisplayListBufferZero : g_secondaryDisplayListBufferOne;
#endif
#line 355
}
