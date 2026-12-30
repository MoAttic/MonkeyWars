#include "COMMON/LEVEL_TRACK.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/WORLD.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/PAKQUEUESTATE.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "TYPES.H"
#include "ENGINE/GAMEFLOW/DRAWCOLORRECTANGLE.H"


void Pools_ResetActorPools(void *owner, s32 count);

void Player_InitializePlayerPool(void *pool, s32 count, s32 force_active);

#include "ONSCRN/HUD_DRAW.H"

void DrawColorRectangle(void *unused, u8 *color, s32 left, s32 top, s32 right, s32 bottom) {
    (void)unused;
    Hud_Fill((f32)left, (f32)top, (f32)right, (f32)bottom, color[0], color[1], color[2], color[3]);
}

/** Thin wrapper around Control_CommitControllerInputs. */
void CommitSessionInputs(void *unused) {
    (void)unused;
    Control_CommitControllerInputs();
}

void SelectSpawnAndStartSession(GameSession *gameSession, s32 target) {
    Shared_Placed spawn;
    s32 selectionValues;

    selectionValues = target;
    if (Scene_FindPlacedObjectsByKey(&g_world, -1, selectionValues, &spawn, 1) == 0) {
        selectionValues = 0;
    }
    g_gameSettings.counters.m_GameTimeFifteenth = 0;
    g_gameSettings.counters.m_GameTimeSeconds = 0;
    g_gameSettings.counters.m_GameTimeMinutes = 0;
    g_gameSettings.counters.m_GameTimeHours = 0;
    g_gameSettings.counters.first = 0;
    gameSession->phase = 2;
    gameSession->selector = selectionValues;
    gameSession->selectionActive = 1;
    gameSession->target = 13;
}

void ResetSessionPlayerPools(void *owner, s32 count, s32 force_active) {
    GameSession *session = owner;
    Pools_ResetActorPools(session->players, count);
    Player_InitializePlayerPool(session->menu, count, force_active);
}
