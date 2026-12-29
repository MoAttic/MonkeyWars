extern void Scene_InitPreview(void *, int);
#include "RENDER/TIMED_SESSION_TRANSITIONS.H"
#include "include_asm.h"
#include "COMMON/OBJRECAT26DD8.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "TYPES.H"
#include "RENDER/STARTROUND.H"
#include "RENDER/CONTROL_CYCLEACTORSNAPSHOTMODE.H"
#include "COMMON/ROUND_STATE_VARIANTS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAME_SESSION.H"
#include "PORT/FIGHTER_SOUND.H"
#include "PORT/FRAGTAG_CALL.H"
#include "PORT/GAME_OPTIONS.H"
#include "TRIALS/BOSS_MATCH.H"

extern void HandleSessionTransitionInput(GameSession *session, s32 cancelTarget, s32 target);


/* Resets the menu viewport and selects the row identified by the owner's current index. */


extern void CommitSessionInputs(void *unused);

extern void CCollision_Initialize(void);


extern void Scene_SetSelection(void *state, s32 selection, s32 mode);


extern s32 g_gameLoopFrameCount;

extern void ResetSessionPlayerPools(void *session, s32 count, s32 force_active);

void Session_HandleMode11Input(struct GameSession *session) {
    HandleSessionTransitionInput(((GameSession *)(session)), 12, 12);
#line 37
}

void Session_DrawMode11Session(struct GameSession *session) { DrawSessionWithAttractTimeout(session); }

void Session_ResetMode10Items(struct GameSession *sessionAddress) {
    Scene_ResetTransitionViewport();
    ResetPlayerItems(sessionAddress, 111);
}

void Session_HandleMode10Input(struct GameSession *session) {
    HandleSessionTransitionInput(((GameSession *)(session)), 13, 8);
#line 48
}

void Session_DrawMode10Session(struct GameSession *session) { DrawSessionWithAttractTimeout(session); }

/** Starts the clocks of the world over for a match, so what it shows never counts the menu or an earlier match. */
static void restartMatchClocks(void) {
    /* The scene registers its resources while the count is 0. */
    g_gameLoopFrameCount = 0;
    /* The pickups turn and bob by this one. It stands still from the scene selection until the level has loaded. */
    g_world.elapsed = 0.0f;
}

/* The intro: the camera tour of a pack arena, or the camera track of a cartridge level. */
#include "PORT/LEVEL_TOUR.H"

void Session_ResetMode12Items(struct GameSession *sessionAddress) {
    Scene_ResetTransitionViewport();
    if (!G_LevelTourReset(sessionAddress)) {
        ResetPlayerItems(sessionAddress, ((GameSession *)sessionAddress)->selector + 601);
    }
}

void Session_HandleMode12Input(struct GameSession *session) {
    if (!G_LevelTourInput(session)) {
        HandleSessionTransitionInput(((GameSession *)(session)), 13, 13);
    }
#line 59
}

void Session_DrawMode12Session(struct GameSession *session) {
    G_LevelTourFrame();
    DrawSessionWithAttractTimeout(session);
}

void Session_ResumeSelectedSession(GameSession *unused) {
    void *dst;
    s32 field;
    f32 f;

    g_gameSettings.counters.first = 0;
    restartMatchClocks();
    FragTag_CallsReset();
    Fighter_SoundReset();
    CommitSessionInputs(unused);
    CCollision_Initialize();
#if defined(VERSION_US_REV1)
    TextLoad_ResetArtsendTextureState();
#endif
    dst = &g_world;
#if defined(VERSION_US_REV1)
    f = (1.0f);
#else
    f = (1.0f);
#endif
    field = unused->selector;
#if defined(VERSION_US_REV1)
    g_roundExtraStateUsRev1 = 0;
#endif
    g_skyRotorSpinScale = f;
    g_roundTimerStep = f;
    g_particleSimulationTimeScale = f;
    Scene_SetSelection(dst, field, 0);
    unused->mode = 13;
    g_initialMatchStartPending = 0;
}

/* Prepares a session for a new round: clears the round flag, resets the round state, records the round seed when Control_IsSnapshotActive_Camera allows, resets the scoreboard and player slot, restarts the arena with the session's arena setting, resets the camera timers and reloads the session's sound bank and music. */
void Session_StartRound(GameSession *session) {
    CGameStatus *counters;
    Shared_Game *game;

    Com_RngResume();
    restartMatchClocks();
    FragTag_CallsReset();
    Fighter_SoundReset();
    CommitSessionInputs(session);
    if (Control_IsSnapshotActive() != 0) {
        session->selector = Control_GetSnapshotActorId();
    }
    counters = &g_gameSettings.counters;
    counters->state = 0;
    counters->m_FragTagSelectionType = 3;
    game = &g_gameSettings;
    game->local = 1;
    game->mode1E = COM_SEAT_MAX;
    /* The saved blood choices reach the match here. The options rows only carry a change made while it runs. */
    const int color = G_OptionInt("g_bloodColor");
    const int level = G_OptionInt("g_blood");
    if (!Shared_BloodTake(game, color, level)) {
        G_Fatal("the option cvars g_bloodColor and g_blood hold %d and %d, which name no blood", color, level);
    }
    BossMatch_RoundStart();
    ResetSessionPlayerPools(session, game->mode1E, 0);
    if (Control_IsSnapshotActive() != 0) {
        Control_RestoreActorSnapshot();
    }
    CCollision_Initialize();
    resetRoundExtra();
    clearRoundExtra();
    g_skyRotorSpinScale = roundTimerConstant();
    g_roundTimerStep = roundTimerConstant();
    g_particleSimulationTimeScale = roundTimerConstant();
    Scene_InitPreview(&g_world, session->resource);
    Scene_SetSelection(&g_world, session->selector, 0);
}

#if !(defined(VERSION_US_REV1))
const unsigned int g_GameFlowStartroundWords1[1] = {
    0x3F800000,
};
#endif
