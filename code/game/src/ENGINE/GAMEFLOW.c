#include "include_asm.h"
#include "COMMON/LONE/HUD_REFERENCE_VIEWPORT_HEIGHT.H"
#include "COMMON/GAME_SESSION.H"
#include "TYPES.H"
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
#include "RENDER/GAMEFLOW.H"
#include "RENDER/ADVANCEDISPLAYFRAME.H"
#include "RENDER/UPDATEFADETRANSITION.H"
#include "COMMON/HOST_LIBC.H"
#include "TYPES.H"
#include "RESMGR/X_PLUS.H"
#include "OVLGAME/NOTE_RELEASERENDERBUFFERS.H"
#include "RESMGR/TSMOS_UPDATEFRONTEND.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_LOOP.H"
#include "motech/status.h"

#include "COMMON/DISPLAY.H"
#include "COMMON/MENURECAT24.H"
#include "COMMON/BOOT_TV_TYPE.H"
#include "SYSTEM/VIMGR.H"
#include "COMMON/RECORDRECAT1C.H"
#include "abi.h"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/VIDEO_DIMENSIONS.H"
#include "renderer/r_queue.h"

enum {
    GAME_VI_HZ = 60,
    GAME_CLOCK_TICKS_PER_SECOND = 46875000
};

extern struct RenderBufferResources g_renderResourceRecord; /* the render buffer record */
extern void Pools_ResetPlayers(void *players);
extern void Player_ResetMenuPool(void *menu);
extern void CCollision_Initialize(void);
extern s32 Defs_ReadResourceWord(s32 size);
extern void Scene_LoadSceneResources(Shared_World *world, s32 resource);
extern s16 Ovlgame_InitializeControllerSession(void);
extern void Hud_ResetHudCharTables(void *hud);
extern void BeginModeTransition(GameSession *session, s32 targetMode);
extern void UpdateGameMode(void *session);
extern void UpdateFrameTiming(void *session);
extern void Cache_SendCompletionMessage(s32 unusedCache, s32 message);
extern void R_CaptureViewReset(void);
extern void R_CaptureSurface(unsigned, unsigned);
extern void R_CaptureViewport(const void *);
extern void R_CaptureScissor(unsigned, unsigned, unsigned, unsigned);
extern UnitVp g_fullScreenViewports[];
extern s32 g_lightingBufferIndex;
extern u32 g_gameFrameCounter, g_gameLoopFrameCount;

static double (*s_clock)(void *user);
static void *s_clockUser;
static double s_clockOrigin;
static const void *s_builtRoot;

/**
 * Sets up the frame ring: the three frames, their surfaces and the session counters.
 * @param state Render state of the session.
 */
void InitFrameRing(RenderState *state) {
    u32 i, count, previous, next;
    CGameStatus *counters;
    Frame *view;
    state->handle = -1;
    BeginSessionFadeIn(state);
    ((g_displayListCursor) = (0));
    R_MtxIdent((void *)&g_skyEffectProjectionMatrix);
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
        view->colorImage = ((void *)(g_colorImageBuffers[i]));

        view->previous = &state->ring.views[previous];
        view->next = &state->ring.views[next];
        ClearFrameDirection(view++);
        ++i;
        count = g_renderFrameBufferCount;

    } while (i < count);
    AdvanceDisplayFrame(&state->ring.display);
    SoundElement_InitializeContext();
}

/**
 * Binds the clock the frame timing reads.
 * @param clock Seconds from a monotonic clock.
 * @param user Argument passed to the clock.
 */
void Game_ClockBind(double (*clock)(void *user), void *user) {
    s_clock = clock;
    s_clockUser = user;
    s_clockOrigin = clock(user);
}

/**
 * Reads the frame timing clock in ticks of 46.875 million a second.
 * @return Ticks since the clock was bound.
 */
uint64_t Game_ClockTicks(void) {
    if (s_clock == NULL) {
        G_Fatal("the frame timing clock is read before Game_ClockBind");
    }
    return (uint64_t)((s_clock(s_clockUser) - s_clockOrigin) * (double)GAME_CLOCK_TICKS_PER_SECOND);
}

/**
 * The game settings record and its round counters.
 * @return The game settings record.
 */
static inline CGameStatus *gameStatus(void) {
    return &g_gameSettings.counters;
}

/**
 * Brings up the session once: frame ring, buffers, menu and player state.
 * @param session The game session record.
 */
void Game_Boot(GameSession *session) {
    u32 i;
    Game_FormatVersion();
    Note_ClearRenderRecord(&g_renderResourceRecord);
    Note_AllocateRenderBuffers(&g_renderResourceRecord);
    g_displayedFramebufferAndRefreshRate[1] = (f32)GAME_VI_HZ;
    g_gameModeTransitionFrames = 2;
    g_lastFrameRetraceCount = 0;
    g_previousFrameRetraceCount = 0;
    g_secondPreviousFrameRetraceCount = 0;
    g_thirdPreviousFrameRetraceCount = 0;
    InitFrameRing((RenderState *)session);
    for (i = 0; i < g_renderFrameBufferCount; i++) {
        XPlus_FillMemory(((void *)(g_colorImageBuffers[i])), 0, g_hudReferenceViewportWidth * g_hudReferenceViewportHeight * 2);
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
    BeginModeTransition(session, 0);
}

/**
 * Runs one cartridge frame: the mode update, then the frame timing and the frame build.
 * @param session The game session record.
 * @param retraces Video retraces the frame lasts, at least 1.
 */
void Game_Tick(GameSession *session, uint32_t retraces) {
    UpdateGameMode(session);
    g_thirdPreviousFrameRetraceCount = g_secondPreviousFrameRetraceCount;
    g_secondPreviousFrameRetraceCount = g_previousFrameRetraceCount;
    g_previousFrameRetraceCount = g_lastFrameRetraceCount;
    g_lastFrameRetraceCount = retraces;
    if (session->mode == 20) {
        g_gameModeTransitionFrames++;
    } else {
        UpdateFrameTiming(session);
    }
}

/**
 * Takes the capture of the frame built by the last Game_Tick.
 * @param scene Receives the captured scene.
 * @return True when a frame was built since the last call.
 */
bool Game_TakeBuiltScene(R_Scene *scene) {
    const void *root = s_builtRoot;
    s_builtRoot = NULL;
    return root != NULL && R_QueueTakeScene(root, scene);
}

/**
 * Opens the capture of one frame and sets the full screen view.
 * @param world The session timing record.
 */
void BeginFrameDisplayList(void *world) {
    UnitVp *viewport;
    Frame *root = ((Frame *)(g_gameSession.ring.current));
    (void)world;
    ((g_displayListCursor) = (root));
    R_QueueBegin(root);
    R_CaptureViewReset();
    R_CaptureSurface((unsigned)SCREEN_WD, (unsigned)SCREEN_HT);
    viewport = &g_fullScreenViewports[g_lightingBufferIndex];
    viewport->vscale[0] = SCREEN_WD * 2;
    viewport->vscale[1] = SCREEN_HT * 2;
    viewport->vscale[2] = 1023;
    viewport->vscale[3] = 0;
    viewport->vtrans[0] = SCREEN_WD * 2;
    viewport->vtrans[1] = SCREEN_HT * 2;
    viewport->vtrans[2] = 0;
    viewport->vtrans[3] = 0;
    R_CaptureViewport(viewport);
    R_CaptureScissor(0, 0, (SCREEN_WD - 1) * 4, (SCREEN_HT - 1) * 4);
}

/**
 * Marks the frame as captured, advances the ring and queues the release of its cache slot.
 * @param display Frame ring of the session.
 * @param frame The frame that was built.
 */
void Game_FrameBuilt(Display *display, Frame *frame) {
    s_builtRoot = frame;
    g_gameFrameCounter++;
    g_gameLoopFrameCount++;
    g_lightingBufferIndex ^= 1;
    ((display->current) = (&display->frames[g_gameFrameCounter % g_renderFrameBufferCount]));
    Cache_SendCompletionMessage(0, (s32)frame->resourceSlot);
}

/**
 * Marks that the last frame build had nothing to draw.
 */
void Game_FrameSkipped(void) {
    s_builtRoot = NULL;
}
