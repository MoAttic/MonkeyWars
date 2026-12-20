/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A match round starts with one camera pool slot per player the menus seated. SetN64_StartRound writes the player cap
 * into g_gameSettings.mode1E and must hand that same value to the session pool reset. The session record carries its own
 * copy of that byte, which a native 64 bit build does not keep in step with g_gameSettings, so a count read from the
 * session starts a Create Match with 2 players on one full screen view. The real SetN64_StartRound runs here and the pool
 * reset is the seam that records the count it was given. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/GAME_SESSION.H"
#include "COMMON/SHARED_GAMESLOT.H"

extern void SetN64_StartRound(GameSession *session);

Shared_Game g_gameSettings;
Shared_World g_world;
s32 g_gameLoopFrameCount;
f32 g_skyRotorSpinScale, g_roundTimerStep, g_particleSimulationTimeScale;
f32 g_roundTransitionTimerUsRev1, g_roundTransitionTimerDe;
s32 g_roundExtraStateUsRev1;

static int pool_resets;
static s32 pool_count;

void SetN64_ResetSessionPlayerPools(void *session, s32 count, s32 force_active)
{
    (void)session;
    (void)force_active;
    ++pool_resets;
    pool_count = count;
}

void SetN64_HandleSessionTransitionInput(GameSession *session, s32 cancelTarget, s32 target)
{
    (void)session;
    (void)cancelTarget;
    (void)target;
}
void SetN64_DrawSessionWithAttractTimeout(void *session) { (void)session; }
void Scene_ResetTransitionViewport(void) {}
void SetN64_ResetPlayerItems(s32 session, s32 key) { (void)session; (void)key; }
void SetN64_CommitSessionInputs(void *unused) { (void)unused; }
void CCollision_Initialize(void) {}
void Scene_SetSelection(void *state, s32 selection, s32 mode) { (void)state; (void)selection; (void)mode; }
void Scene_InitPreview(void *world, s32 resource) { (void)world; (void)resource; }
s32 Control_IsSnapshotActive(void) { return 0; }
s32 Control_GetSnapshotActorId(void) { return 0; }
void Control_RestoreActorSnapshot(void) {}
void TextLoad_ResetArtsendTextureState(void) {}

static GameSession session;

int main(void)
{
    /* The session's own copy of the byte is stale at 1 while the menus seated two players and the round cap is 8. */
    memset(&session, 0, sizeof session);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    session.arena = 1;
    g_gameSettings.mode1E = 4;

    SetN64_StartRound(&session);

    assert(pool_resets == 1);
    assert(g_gameSettings.mode1E == 8);
    assert(pool_count == 8);
    puts("test_start_round_players: ok");
    return 0;
}
