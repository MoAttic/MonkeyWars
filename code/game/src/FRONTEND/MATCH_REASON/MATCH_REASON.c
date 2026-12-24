#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include <stddef.h>
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "PORT/SCREEN_SWITCH.H"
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
#include "ui/screens/results_screens.h"

extern int Menu_IsQuickmatchMatch(void);
extern int Menu_ResolveMatchExitScreen(int screen);
extern void Frontend_StartNextQuickmatch(void);

/** Players of a match that can be human, each with a local profile. */
enum { MATCH_HUMANS = 4 };

/* Clears the words at offsets 0x78 and 0x54 of g_matchRoundCounters, then calls G_ScreenSwitch with 0x14
   unless ScenarioSetup_IsCupSelected_MatchReason and ScenarioSetup_StartRandomCupStage both report something, in which case it calls
   Stage_StartConfiguredMatch. */




extern s32 ScenarioSetup_StartRandomCupStage(void);

extern void Stage_StartConfiguredMatch(void);

/* Reports why a match ended: time running out on a timed match, the score limit (Player_CheckScoreLimit),
   the rule set's own target (Player_CheckTeamPointWin_PlayerUpdatefragtagselection for rule set 0, the Frag Tag limit Player_CheckTotalScoreWin_MatchReason for
   rule set 1), or otherwise whether the last-player-standing check reached its end. */




extern s32 Player_CheckScoreLimit(GameSession *session);

extern s32 Player_CheckTotalScoreWin(GameSession *session);

extern s32 Player_CheckTeamPointWin(GameSession *session);

/* For each of the 8 occupied slots without the pending-remove flag, runs its two release callbacks. */









extern void Frontend_AwardMatchAchievements(s32 player, s32 *awarded);

extern void Pools_ResetActorPools(void *, s32);

extern void Player_InitializePlayerPool(void *, s32, s32);

extern void Scene_LoadLevelResources(void *, s32, s32);


/**
 * Records the finished match, then a won two player trial, and opens the match results screen over the menu layer. The match
 * comes first because the trial writes each profile back to its card.
 */
void Frontend_InitMatchResultsMenu(void) {
    G_ResultsRecordMatch();
    (void)Achieve_RecordTrialResult();
    ResultsSweep_Start();
    G_ScreenSwitch(17);
}

void Frontend_ContinueCupOrOpenResults(void) {
    CGameStatus *state = &g_gameSettings.counters;

    state->m_bCTFOn = 0;
    state->m_bFragTagOn = 0;
    if (Menu_IsQuickmatchMatch()) {
        Frontend_StartNextQuickmatch();
        return;
    }
    if (ScenarioSetup_IsCupSelected() == 0 || ScenarioSetup_StartRandomCupStage() == 0) {
        const int screen = Menu_ResolveMatchExitScreen(20);
        if (screen == MATCH_SCREEN_SCENARIO) {
            ResultsView view;
            G_ResultsSnapshot(&view);
            Match_ResultsOverlayBegin(view.winner, view.winner >= 0 ? view.seat[view.winner].name : nullptr);
        }
        G_ScreenSwitch(screen);
    } else {
        Stage_StartConfiguredMatch();
    }
}

void Frontend_OpenControllerModeResults(void) {
    CGameStatus *state = &g_gameSettings.counters;

    state->m_bCTFOn = 0;
    state->m_bFragTagOn = 0;
    G_ScreenSwitch(15);
}

s32 Frontend_GetMatchEndReason(void) {
    if (g_gameSettings.laps > 0 && g_gameSettings.counters.timeLimit == 0.0f) {
        return MATCH_END_TIME_UP;
    }
    if (Player_CheckScoreLimit(&g_gameSession) != 0) {
        return MATCH_END_SCORE_LIMIT;
    }
    switch (g_currentResultMode.kind) {
    case 0:
        if (Player_CheckTeamPointWin(&g_gameSession) != 0) {
            return MATCH_END_POINT_TARGET;
        }
        break;
    case 1:
        if (Player_CheckTotalScoreWin(&g_gameSession) != 0) {
            return MATCH_END_TAG_LIMIT;
        }
        break;
    }
    return g_gameSettings.counters.enabled == 1;
}

/**
 * Gives each human of the finished match the medals it earned and the weapon levels that follow from them.
 * @param awarded Receives the first two new medals of each human by player, -1 for none. Other players are left as they are.
 */
void Frontend_AwardResultAchievements(s32 awarded[][2]) {
    for (s32 player = 0; player < MATCH_HUMANS; player++) {
        const Shared_PlayerSettingsRecord *settings = &g_gameSettings.playerSettings[player];
        if (settings->enabled != 1 || settings->locked != 0) {
            continue;
        }
        Frontend_AwardMatchAchievements(player, awarded[player]);
        Achieve_UpdateUnlockTiers(player);
    }
}
