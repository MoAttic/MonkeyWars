#include "PORT/SCREEN_SWITCH.H"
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
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "UTIL/HEAP.H"
#include "TYPES.H"
#include "RESMGR/X_PLUS.H"
#include "OVLGAME/NOTE_RELEASERENDERBUFFERS.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_LOOP.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "FRONTEND/SCREEN.H"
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
#include <stdlib.h>
#include <string.h>
#include "ONSCRN/HUD_DRAW.H"
#include "COMMON/FRAMETIMING_RATE.H"

enum {
    GAME_VI_HZ = 60,
    GAME_CLOCK_TICKS_PER_SECOND = 46875000,
    /** Bytes of the native arena behind the main heap and the resource cache. */
    GAME_HEAP_BYTES = 256 * 1024 * 1024
};

extern void Cache_InitializeResourceCache(s32 unused, s32 count);

/** Host memory behind the main heap, claimed by the first boot and kept for the life of the process. */
static void *s_heapArena;

/**
 * Brings up the main heap over a native arena and builds the resource cache on it, once per process.
 */
static void bootHeapAndCache(void) {
    if (s_heapArena != NULL) {
        return;
    }
    s_heapArena = calloc(1, GAME_HEAP_BYTES);
    if (s_heapArena == NULL) {
        G_Fatal("no memory for the %d byte main heap", (int)GAME_HEAP_BYTES);
    }
    Heap_InitializeArena(&g_runtimeHeap, s_heapArena, GAME_HEAP_BYTES);
    Cache_InitializeResourceCache(0, 0);
}

extern struct RenderBufferResources g_renderResourceRecord; /* the render buffer record */
extern void Pools_ResetPlayers(void *players);
extern void Player_ResetMenuPool(void *menu);
extern void CCollision_Initialize(void);
extern void Player_InitializeProfiles(void);
extern s32 Defs_ReadResourceWord(s32 size);
extern void Scene_LoadSceneResources(Shared_World *world, s32 resource);
extern s16 Ovlgame_InitializeControllerSession(void);
extern void Hud_ResetHudCharTables(void *hud);
extern void BeginModeTransition(GameSession *session, s32 targetMode);
extern void UpdateGameMode(void *session);
extern void UpdateFrameTiming(void *session);
extern void Cache_SendCompletionMessage(s32 unusedCache, s32 message);
extern UnitVp g_fullScreenViewports[];
extern s32 g_lightingBufferIndex;
extern u32 g_gameFrameCounter, g_gameLoopFrameCount;
extern int g_frameTimingTicks; /* the ticks of the frame up now, which it stays for */

/** Retraces since the frame up now was built. */
static uint32_t s_retracesSinceFrame;

static double (*s_clock)(void *user);
static void *s_clockUser;
static double s_clockOrigin;

/**
 * Sets up the frame ring: the three frames, their surfaces and the session counters.
 * @param state Render state of the session.
 */
void InitFrameRing(GameSession *state) {
    u32 i, count, previous, next;
    CGameStatus *counters;
    Frame *view;
    state->previousMode = -1;
    BeginSessionFadeIn(state);
    ((g_displayListCursor) = (0));
    {
        float *sky = (float *)&g_skyEffectProjectionMatrix;
        memset(sky, 0, 16 * sizeof(float));
        sky[0] = sky[5] = sky[10] = sky[15] = 1.0f;
    }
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
    state->clockPaused = 0;
    counters = &g_gameSettings.counters;
    counters->first = 0;
    counters->m_bCreditsSeenOnce = 0;
    view = state->ring.frames;
    if (count) do {
        previous = count - 1;
        previous = (i + previous) % count;
        next = count + 1;
        next = (i + next) % count;
        view->colorImage = ((void *)(g_colorImageBuffers[i]));

        view->previous = &state->ring.frames[previous];
        view->next = &state->ring.frames[next];
        ClearFrameDirection(view++);
        ++i;
        count = g_renderFrameBufferCount;

    } while (i < count);
    AdvanceDisplayFrame(&state->ring);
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
    bootHeapAndCache();
    Note_ClearRenderRecord(&g_renderResourceRecord);
    Note_AllocateRenderBuffers(&g_renderResourceRecord);
    g_displayedFramebufferAndRefreshRate[1] = (f32)GAME_VI_HZ;
    g_gameModeTransitionFrames = 2;
    g_lastFrameRetraceCount = 0;
    g_previousFrameRetraceCount = 0;
    g_secondPreviousFrameRetraceCount = 0;
    g_thirdPreviousFrameRetraceCount = 0;
    g_frameTimingTicks = 0;
    s_retracesSinceFrame = 0;
    InitFrameRing(session);
    for (i = 0; i < g_renderFrameBufferCount; i++) {
        memset(((void *)(g_colorImageBuffers[i])), 0, g_hudReferenceViewportWidth * g_hudReferenceViewportHeight * 2);
    }
    Pools_ResetPlayers(session->players);
    Player_ResetMenuPool(session->menu);
    Player_InitializeProfiles();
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
    G_ScreenSwitch(2);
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

uint32_t Game_RetracesSinceFrame(void) {
    return s_retracesSinceFrame;
}

uint32_t Game_FrameHoldTicks(void) {
    return (uint32_t)g_frameTimingTicks;
}

/**
 * Runs the retraces of one engine tick: the per retrace updates and the mode update, then the frame timing and the frame
 * build once the frame up now has stayed for its ticks. The cartridge's scheduler shows a frame only after the frame
 * before has been up for its ticks of retraces, never fewer than two, so it builds at most thirty frames a second.
 * @param session The game session record.
 * @param retraces Whole retraces the tick runs, 0 on a tick that does not reach the next retrace.
 * @return True when the tick built a cartridge frame.
 */
bool Game_Tick(GameSession *session, uint32_t retraces) {
    if (retraces == 0) {
        return false; /* a tick shorter than a retrace passes no authored time until its carry adds up to one */
    }
    for (uint32_t r = 0; r < retraces; ++r) {
        Control_PollControllerPaks();
        Frontend_UpdateScreenMode();
        UpdateGameMode(session);
    }
    s_retracesSinceFrame += retraces;
    if (!Game_FrameDue(s_retracesSinceFrame, (uint32_t)g_frameTimingTicks)) {
        return false;
    }
    g_thirdPreviousFrameRetraceCount = g_secondPreviousFrameRetraceCount;
    g_secondPreviousFrameRetraceCount = g_previousFrameRetraceCount;
    g_previousFrameRetraceCount = g_lastFrameRetraceCount;
    g_lastFrameRetraceCount = s_retracesSinceFrame;
    s_retracesSinceFrame = 0;
    if (session->mode == 20) {
        g_gameModeTransitionFrames++;
    } else {
        UpdateFrameTiming(session);
    }
    return true;
}

/**
 * Opens the recording of one frame and its full screen HUD pass, and sets the full screen view.
 * @param world The session timing record.
 */
void BeginFrameDisplayList(void *world) {
    UnitVp *viewport;
    Frame *root = ((Frame *)(g_gameSession.ring.current));
    (void)world;
    ((g_displayListCursor) = (root));
    Hud_FrameOpen();
    viewport = &g_fullScreenViewports[g_lightingBufferIndex];
    viewport->vscale[0] = SCREEN_WD * 2;
    viewport->vscale[1] = SCREEN_HT * 2;
    viewport->vscale[2] = 1023;
    viewport->vscale[3] = 0;
    viewport->vtrans[0] = SCREEN_WD * 2;
    viewport->vtrans[1] = SCREEN_HT * 2;
    viewport->vtrans[2] = 0;
    viewport->vtrans[3] = 0;
}

/**
 * Closes the HUD pass of the built frame, advances the ring and queues the release of its cache slot.
 * @param display Frame ring of the session.
 * @param frame The frame that was built.
 */
void Game_FrameBuilt(Display *display, Frame *frame) {
    Hud_FrameClose();
    g_gameFrameCounter++;
    g_gameLoopFrameCount++;
    g_lightingBufferIndex ^= 1;
    ((display->current) = (&display->frames[g_gameFrameCounter % g_renderFrameBufferCount]));
    Cache_SendCompletionMessage(0, (s32)frame->resourceSlot);
}

/**
 * Drops the recording of a frame build that had nothing to draw.
 */
void Game_FrameSkipped(void) {
    Hud_FrameDiscard();
}
