#include "PORT/PAUSE_STATE.H"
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
#include "COMMON/SESSIONHANDLERROW.H"
#include "RENDER/ADVANCEDISPLAYFRAME.H"
#include "RENDER/UPDATEFADETRANSITION.H"
#include "COMMON/HOST_LIBC.H"
#include "COMMON/LONE/RUNTIME_HEAP.H"
#include "UTIL/HEAP.H"
#include "TYPES.H"
#include "RESMGR/X_PLUS.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_LOOP.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "FRONTEND/SCREEN.H"
#include "motech/status.h"

#include "COMMON/DISPLAY.H"
#include "COMMON/MENURECAT24.H"
#include "COMMON/RECORDRECAT1C.H"
#include "abi.h"
#include "COMMON/VIEWFLAGS.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/VIDEO_DIMENSIONS.H"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "ONSCRN/HUD_DRAW.H"
#include "SCENE/MATCH_TEXTURES.H"
#include "COMMON/FIXED_STEP.H"

enum {
    GAME_CLOCK_NANOSECONDS_PER_SECOND = 1000000000,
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
extern s32 g_lightingBufferIndex;
extern u32 g_gameFrameCounter, g_gameLoopFrameCount;

/** Game time the frame build that runs now passes. */
static float s_frameStep;
/** Tick time spent in the mode switch toward its next transition frame. */
static double s_switchSeconds;
/** g_gameLoopFrameCount counts thirtieths of a second of tick time: the time into the next one, the length of the last tick
 *  and whether the frame that is built now ends one. */
static double s_loopSeconds;
static double s_loopTick;
static bool s_loopCounts = true;
/** A sum of equal ticks can round to just short of a period, and a nanosecond covers that. */
static const double k_loopSlack = 1e-9;

static double (*s_clock)(void *user);
static void *s_clockUser;
static double s_clockOrigin;

/**
 * Sets up the frame ring: the three frames, their surfaces and the session counters.
 * @param state Render state of the session.
 */
static void InitFrameRing(GameSession *state) {
    u32 i, count, previous, next;
    CGameStatus *counters;
    Frame *view;
    state->previousMode = -1;
    BeginSessionFadeIn(state);
    {
        float *sky = g_skyEffectProjectionMatrix;
        memset(sky, 0, sizeof g_skyEffectProjectionMatrix);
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
    G_PauseStateReset();
    counters = &g_gameSettings.counters;
    counters->first = 0;
    counters->m_bCreditsSeenOnce = 0;
    view = state->ring.frames;
    if (count) do {
        previous = count - 1;
        previous = (i + previous) % count;
        next = count + 1;
        next = (i + next) % count;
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
 * Reads the frame timing clock.
 * @return Nanoseconds since the clock was bound.
 */
uint64_t Game_ClockTicks(void) {
    if (s_clock == NULL) {
        G_Fatal("the frame timing clock is read before Game_ClockBind");
    }
    return (uint64_t)((s_clock(s_clockUser) - s_clockOrigin) * (double)GAME_CLOCK_NANOSECONDS_PER_SECOND);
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
    Game_FormatVersion();
    bootHeapAndCache();
    g_gameModeTransitionFrames = 2;
    s_switchSeconds = 0.0;
    Game_LoopRestart();
    InitFrameRing(session);
    Pools_ResetPlayers(session->players);
    Player_ResetMenuPool(session->menu);
    Player_InitializeProfiles();
    CCollision_Initialize();
    session->resource = (s32)((u32)Defs_ReadResourceWord(24) & 0x3FFFFFFFu);
    Pools_ResetActorPools(session->players, 0);
    Player_InitializePlayerPool(session->menu, 0, 0);
    Scene_LoadSceneResources(&g_world, session->resource);
    if (g_controllerPresenceBits[0] == 0) {
        Ovlgame_InitializeControllerSession();
    }
    Hud_ResetHudCharTables(&session->hud);
    Scene_RegisterCommonTextures(&g_world);
    Note_AllocateScratchBuffer();
    G_ScreenSwitch(2);
    g_frontendEntryState = 3;
    g_pakScanActive = 0;
    g_pakRequestLatched = 0;
    g_pakUsable = 1;
    g_pakProbeRequested = 0;
    Control_EnableAllControllerPaks();
    gameStatus()->transitionActive = 0;
    BeginModeTransition(session, 0);
}

float Game_FrameStep(void) {
    return s_frameStep;
}

void Game_LoopRestart(void) {
    s_loopSeconds = 0.0;
    s_loopTick = 0.0;
    s_loopCounts = true;
}

/**
 * Adds a tick to the time of the loop count.
 * @param seconds Length of the tick.
 * @return True when a thirtieth of a second ended. A longer tick owes one count, not a run of them.
 */
static bool advance_loop(double seconds) {
    s_loopTick = seconds;
    s_loopSeconds += seconds;
    if (s_loopSeconds < GAME_AUTHORED_SECONDS - k_loopSlack) {
        return false;
    }
    s_loopSeconds = fmod(s_loopSeconds - GAME_AUTHORED_SECONDS, GAME_AUTHORED_SECONDS);
    return true;
}

double Game_LoopPassed(double alpha) {
    const double share = alpha > 0.0 ? fmin(alpha, 1.0) : 0.0;
    /* The count goes up once its frame is built, so on the build itself it is one behind the time. */
    const double now = s_loopSeconds / GAME_AUTHORED_SECONDS + (s_loopCounts ? 1.0 : 0.0);
    return fmin(fmax(now - (1.0 - share) * (s_loopTick / GAME_AUTHORED_SECONDS), 0.0), 2.0);
}

/**
 * Counts the transition frames of the mode switch by tick time, one for each authored frame of it, so a switch waits as
 * long at any tick rate.
 * @param seconds Length of the tick.
 */
static void advanceModeSwitch(double seconds) {
    /* A sum of equal ticks can round to just short of a period, and a nanosecond covers that. */
    static const double slack = 1e-9;
    s_switchSeconds += seconds;
    if (s_switchSeconds >= GAME_AUTHORED_SECONDS - slack) {
        s_switchSeconds = fmax(0.0, s_switchSeconds - GAME_AUTHORED_SECONDS);
        g_gameModeTransitionFrames++;
    }
}

/**
 * Runs one simulation step: the per step updates and the mode update, then the frame timing and the frame build.
 * @param session The game session record.
 * @param fixed_dt Length of the step in seconds.
 */
void Game_Tick(GameSession *session, double fixed_dt) {
    g_tickSeconds = fixed_dt;
    Control_PollControllerPaks();
    Frontend_UpdateScreenMode();
    const bool counts = advance_loop(fixed_dt);
    /* The mode update builds two transition frames of its own after a switch. Each is a whole authored frame, so a switch
     * passes the same game time at any tick rate. */
    s_frameStep = GAME_AUTHORED_STEP;
    s_loopCounts = true;
    UpdateGameMode(session);
    s_frameStep = Game_StepUnits(fixed_dt);
    s_loopCounts = counts;
    if (session->mode == 20) {
        advanceModeSwitch(fixed_dt);
    } else {
        s_switchSeconds = 0.0;
        UpdateFrameTiming(session);
    }
}

/**
 * Closes the HUD pass of the built frame, advances the ring and queues the release of its cache slot.
 * @param display Frame ring of the session.
 * @param frame The frame that was built.
 */
void Game_FrameBuilt(Display *display, Frame *frame) {
    Hud_FrameClose();
    g_gameFrameCounter++;
    if (s_loopCounts) {
        g_gameLoopFrameCount++;
    }
    g_lightingBufferIndex = 1 - g_lightingBufferIndex;
    ((display->current) = (&display->frames[g_gameFrameCounter % g_renderFrameBufferCount]));
    Cache_SendCompletionMessage(0, (s32)frame->resourceSlot);
}

/**
 * Drops the recording of a frame build that had nothing to draw.
 */
void Game_FrameSkipped(void) {
    Hud_FrameDiscard();
}
