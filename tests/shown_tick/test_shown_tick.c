/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A match whose players are drawn on the shown tick alone reaches the World_SnapshotDigest of one drawn on every tick,
 * after each tick, with one view and with four, at one, three and eight ticks a picture. The player pool, the step of the
 * players, the rules of the modes and the draw of the players in a view are the game's own, in the arena of soak_arena.h. The
 * arena leaves out the pose and model draw of an actor, so the effects and sprites of Camera_DrawActiveViews are not covered.
 */
#include "AI/PLAYER/PLAYERAI_FINDTRANSIENTPLAYER.H"
#include "AI/PLAYER/PLAYER_BUILDPLAYERVIEWTRANSFORM.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/PLAYER_CALLS.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "MENU/ITEMS/POOLS/POOLS.H"
#include "OVLGAME/OVLGAME_INITIALIZEPLAYERPOOL.H"
#include "PORT/GAMEMODE_BRIDGE.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/WORLD_SNAPSHOT.H"
#include "modes/modes.h"
#include "qcommon/com_rng.h"
#include "soak_arena.h"
#include "test_check.h"

#include <string.h>

extern float g_frameElapsedTime;
extern void Player_InitializePlayerPool(CPlayerPool *pool, s32 count, s32 force_active);

enum { SEATS = COM_SEAT_MAX, FRAMES = 120 };

static uint64_t s_every[FRAMES];

static void start_match(int kind, int people) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Com_RngReseed((uint64_t)kind + 1u);
    Game_AuthoredClockReset();
    g_gameSession.mode = SOAK_MATCH_MODE;
    g_gameSettings.local = 1;
    g_gameSettings.counters.transitionActive = 1;
    g_gameSettings.counters.m_FragTagSelectionType = 3;
    g_gameSettings.counters.mask = 2560;
    g_gameSettings.counters.teams = kind == MODES_KIND_TEAM_BLOOD_LUST || kind == MODES_KIND_CAPTURE_THE_FLAG;
    g_currentResultMode.kind = kind;
    for (int seat = 0; seat < SEATS; ++seat) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[seat];
        record->enabled = 1;
        record->locked = seat >= people;
        record->slot = (u8)seat;
        record->character = (s8)(seat % SOAK_SLOTS);
        record->variant = (u8)(seat % 3);
        record->rank = (u8)(seat % 2);
        record->yawSensitivity = record->sensitivity = 128;
    }
    Pools_ResetActorPools(g_gameSession.players, people);
    G_GameModeStart(kind);
    Player_InitializePlayerPool(g_gameSession.menu, SEATS, 0);
    Soak_ArenaStand(g_gameSession.menu);
    Test_Check(g_gameSession.players->active.count == people, "each seat of a person has a view");
}

static void draw(void) {
    for (GameplayCamera *view = g_gameSession.players->active.head; view != nullptr; view = view->next) {
        Playerai_DrawPlayersForView(g_gameSession.menu, view);
    }
}

/** Plays one match that draws the last tick of each picture, and checks or records the digest of each tick. */
static void play(int kind, int people, int ticks) {
    start_match(kind, people);
    for (int tick = 0; tick < FRAMES; ++tick) {
        g_frameElapsedTime = GAME_AUTHORED_STEP;
        Game_AuthoredFrameNote(true);
        Com_RngSharedAdvance();
        Player_UpdateWorldPlayers(g_gameSession.menu);
        if ((tick + 1) % ticks == 0) {
            draw();
        }
        const uint64_t digest = World_SnapshotDigest();
        if (ticks == 1) {
            s_every[tick] = digest;
        } else {
            Test_Check(digest == s_every[tick], "a tick no picture shows leaves the world as a drawn one does");
        }
    }
}

int main(void) {
    static const int views[] = {1, 4};
    static const int cadences[] = {3, 8};
    MoTechEngine *engine = Soak_ArenaOpen();
    for (size_t v = 0; v < sizeof views / sizeof views[0]; ++v) {
        for (int kind = 0; kind < MODES_KIND_FIRST; ++kind) {
            play(kind, views[v], 1);
            Test_Check(s_every[0] != s_every[FRAMES - 1], "the match moves, so equal digests say something");
            static uint64_t first[FRAMES];
            memcpy(first, s_every, sizeof first);
            play(kind, views[v], 1);
            Test_Check(memcmp(first, s_every, sizeof first) == 0, "a match plays alike twice");
            for (size_t c = 0; c < sizeof cadences / sizeof cadences[0]; ++c) {
                play(kind, views[v], cadences[c]);
            }
        }
    }
    Soak_ArenaClose(engine);
    (void)puts("shown_tick: ok");
    return 0;
}
