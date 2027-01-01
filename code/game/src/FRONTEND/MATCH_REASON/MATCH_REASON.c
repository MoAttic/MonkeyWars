#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include <stddef.h>
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "COMMON/PLAYER_CALLS.H"
#include "PORT/ACHIEVEMENTS.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/ARENA_ROTATION.H"
#include "PORT/MATCH_ROLES.H"
#include "PORT/MATCH_SCORE.H"
#include "PORT/PLAYER_STORE.H"
#include "PORT/SCREEN_SWITCH.H"
#include "PORT/MENU_SEAM.H"
#include "include_asm.h"
#include "COMMON/LEVEL_GOAL.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/SHARED_WORLDFUNC.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/WORLD.H"
#include "COMMON/SETTINGSRECAT24.H"
#include "COMMON/ACTIVE.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/MENULISTSCREEN.H"
#include "ACHIEVE/ACHIEVE.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "client/cl_quick_match.h"
#include "COMMON/GAME_SESSION.H"
#include "../RESULTS/RESULTS_ACTION.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pause_ids.h"
#include "qcommon/com_seat.h"
#include "ui/screens/results_screens.h"

extern int Menu_IsQuickmatchMatch(void);
extern void Frontend_StartNextQuickmatch(void);






extern void Stage_StartConfiguredMatch(void);

/* Reports why a match ended: time running out on a timed match, the goal of its match type, or otherwise whether the
   last-player-standing check reached its end. */

/* For each of the 8 occupied slots without the pending-remove flag, runs its two release callbacks. */









extern void Frontend_AwardMatchAchievements(s32 player, s32 *awarded);

extern void Pools_ResetActorPools(void *, s32);

extern void Player_InitializePlayerPool(void *, s32, s32);

extern void Scene_LoadLevelResources(void *, s32, s32);


/**
 * Records the finished match, then a two player trial, saves the players and sweeps to the match results screen. The match comes
 * first because the trial writes each profile to its store. A Quickmatch saves nothing. The screen names a refused save.
 */
void Frontend_InitMatchResultsMenu(void) {
    G_ResultsRecordMatch();
    (void)Achieve_RecordTrialResult();
    if (g_gameSettings.controllerMode == 0 && !Menu_IsQuickmatchMatch()) {
        (void)Achieve_SavePlayers();
    }
    Awards_MatchEnd();
    G_ResultsOpen(RESULTS_OWNER_RESULTS);
}

void Frontend_ReplayMatch(void) {
    G_RolesEnd();
    G_PauseHoldBlack(); /* the veil takes the black of the sweep over before the results close under it */
    Stage_StartConfiguredMatch();
}

void Frontend_StartNextMatch(void) {
    if (Menu_IsQuickmatchMatch()) {
        G_RolesEnd();
        Frontend_StartNextQuickmatch();
        return;
    }
    if (!Rotation_Next()) {
        /* invariant: the results show NEXT MATCH only while the rotation has an arena */
        G_Fatal("the results led on to a match the rotation does not have");
    }
    Frontend_ReplayMatch();
}

void Frontend_OpenControllerModeResults(void) {
    G_RolesEnd();
    G_ScreenSwitch(15);
}

s32 Frontend_GetMatchEndReason(void) {
    if (g_gameSettings.laps > 0 && g_gameSettings.counters.timeLimit == 0.0f) {
        return MATCH_END_TIME_UP;
    }
    if (Playerai_ZeroLimitWins(&g_gameSession.menu[0])) {
        return MATCH_END_SCORE_LIMIT;
    }
    if (G_MatchEndedAtGoal()) {
        return G_ResultsGoalReason();
    }
    return g_gameSettings.counters.enabled == 1;
}

/**
 * Gives each human whose record the finished match counts for the medals it earned and the weapon levels that follow.
 * @param awarded Receives the first two new medals of each human by player, -1 for none. Other players are left as they are.
 */
void Frontend_AwardResultAchievements(s32 awarded[][2]) {
    for (s32 player = 0; player < COM_SEAT_LOCAL_MAX; player++) {
        const Shared_PlayerSettingsRecord *settings = &g_gameSettings.playerSettings[player];
        if (settings->enabled != 1 || settings->locked != 0 || !PlayerStore_KeepsRecord(player)) {
            continue;
        }
        Frontend_AwardMatchAchievements(player, awarded[player]);
        Achieve_UpdateUnlockTiers(player);
    }
}
