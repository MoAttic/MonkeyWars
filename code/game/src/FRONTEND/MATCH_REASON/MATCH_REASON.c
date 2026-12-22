#include "PORT/STORAGE_VIEW.H"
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

extern int Menu_IsQuickmatchMatch(void);
extern int Menu_ResolveMatchExitScreen(int screen);
extern void Frontend_StartNextQuickmatch(void);

extern void *g_matchResultBadgeScreen;
extern unsigned char g_playerSettings[];
#define g_playerSettings STORAGE_VIEW(g_playerSettings, Shared_Rec3 [8])

/* Clears the words at offsets 0x78 and 0x54 of g_matchRoundCounters, then calls G_ScreenSwitch with 0x14
   unless ScenarioSetup_IsCupSelected_MatchReason and ScenarioSetup_StartRandomCupStage both report something, in which case it calls
   Stage_StartConfiguredMatch. */




extern s32 ScenarioSetup_StartRandomCupStage(void);

extern void Stage_StartConfiguredMatch(void);

/* Reports why a match ended: time running out on a timed match, the score limit (Player_CheckScoreLimit),
   the rule set's own target (Player_CheckTeamPointWin_PlayerUpdatefragtagselection for rule set 0, the Frag Tag limit Player_CheckTotalScoreWin_MatchReason for
   rule set 1), or otherwise whether the last-player-standing check reached its end. */

#undef g_matchEndingTeamWheelClose
extern void * g_matchEndingTeamWheelClose;
#define g_matchEndingTeamWheelClose STORAGE_VIEW(g_matchEndingTeamWheelClose, MatchResultsGameSettingsView)



extern s32 Player_CheckScoreLimit(World *world);

extern s32 Player_CheckTotalScoreWin(World *world);

extern s32 Player_CheckTeamPointWin(World *world);

/* For each of the 8 occupied slots without the pending-remove flag, runs its two release callbacks. */









extern void Frontend_AwardMatchAchievements(s32 player, s32 *awarded);


/* Refreshes each of 8 configured participants: for each slot, reads the participant id at offset
   0xF0 + slot*4 of g_matchResultBadgeScreen; when it is not -1 and the id's 150-byte record in g_playerSettings_Achieve has
   its byte at 0x91 clear, stores Achieve_AwardMilestoneCompletion(id) at offset 0x32C of g_matchResultBadgeScreen, calls
   Achieve_AwardAllMilestoneAchievement(id, &g_matchResultBadgeScreen[0x110 + id*8]), and calls Achieve_UpdateUnlockTiers(id). */





/* When the object g_matchResultBadgeScreen points to has a target at 0x32C and its word at 0x328 set, runs
   Preview_DrawMenuModelItem on offset 0x20 of it with g_menuModelFillEnabled set and g_menuModelFillAlpha raised to g_resultBadgeDrawParameters[1],
   then clears g_menuModelFillEnabled and sets g_menuModelFillAlpha to g_resultBadgeDefaultAlpha. */







extern void Preview_DrawMenuModelItem(void *);

/* Draws player p's badge on the screen g_matchResultBadgeScreen: looks up the group item the third argument
   names in the screen window, picks its child 0x26C, 0x26B or 0x26A for kinds 1 to 3 and 0x26D
   otherwise, shows it with alpha 0x96, and sets its frame at 0x2C from the rank byte at 0x92 of
   the player's 150-byte record in g_playerSettings_Achieve, the cartridge's jump table jtbl_Frontend_ShowResultRankBadge sending
   ranks 0 to 4 to frame 0x63, 0x62, 0x61 or 0x5F or to hiding it again with frame 0x60, which any
   higher rank also gets. */


/* Hides the four child items of a selected menu panel. */



                            /* extern */


#if defined(VERSION_DE)
enum { ITEM0 = 616, ITEM1 = 615, ITEM2 = 614, ITEM3 = 613 };
#elif defined(VERSION_EU_X)
enum { ITEM0 = 625, ITEM1 = 624, ITEM2 = 623, ITEM3 = 622 };
#else
enum { ITEM0 = 621, ITEM1 = 620, ITEM2 = 619, ITEM3 = 618 };
#endif

/* Releases the object g_matchResultBadgeScreen holds through Cache_FreeMemory, clears g_matchResultBadgeScreen and returns zero. */



extern void Pools_ResetActorPools(void *, s32);

extern void Player_InitializePlayerPool(void *, s32, s32);

extern void Scene_LoadLevelResources(void *, s32, s32);

extern struct Shared_MenuReply g_selectionMessageReply;
#define g_selectionMessageReply STORAGE_VIEW(g_selectionMessageReply, s32 [])

/** Opens the match results screen over the menu layer. */
void Frontend_InitMatchResultsMenu(void) {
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
        G_ScreenSwitch(Menu_ResolveMatchExitScreen(20));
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
    MatchTimeSettingView *settings;
    settings = &g_matchEndingTeamWheelClose.settings;
    if (settings->timeSetting > 0 && g_matchEndingTeamWheelClose.rules.timeLeft == 0.0f) {
        return MATCH_END_TIME_UP;
    }
    if (Player_CheckScoreLimit((World *)&g_playerViewRenderContext) != 0) {
        return MATCH_END_SCORE_LIMIT;
    }
    switch (g_currentResultMode.kind) {
    case 0:
        if (Player_CheckTeamPointWin((World *)&g_playerViewRenderContext) != 0) {
            return MATCH_END_POINT_TARGET;
        }
        break;
    case 1:
        if (Player_CheckTotalScoreWin((World *)&g_playerViewRenderContext) != 0) {
            return MATCH_END_TAG_LIMIT;
        }
        break;
    }
    return g_matchEndingTeamWheelClose.rules.lastStanding == 1;
}

void Frontend_AwardResultAchievements(void)
{
  s32 i;
  MatchScoreScreen *obj;
  int absentPlayer;
  Shared_Rec3 *recs;
  for (i = 0; i < 8; i++)
  {
    s32 val;
    absentPlayer = -1;
    obj = ((MatchScoreScreen *)(g_matchResultBadgeScreen));
    recs = g_playerSettings;
    val = obj->players[i];
    if (val == absentPlayer)
    {
      continue;
    }
    if ((recs + val)->flag != 0)
    {
      continue;
    }
    Frontend_AwardMatchAchievements(val, obj->icons[val]);
    recs = g_playerSettings;
    Achieve_UpdateUnlockTiers(val);
  }

}

void Frontend_AwardResultMilestones(void) {
    s32 id;
    s32 i;
    Shared_Rec3 *record;

    for (i = 0; i < 8; i += 1) {
        id = ((MatchScoreScreen *)(g_matchResultBadgeScreen))->players[i];
        if (id == -1) {
            continue;
        }
        record = &g_playerSettings[id];
        if (record->flag != 0) {
            continue;
        }
        ((MatchScoreScreen *)(g_matchResultBadgeScreen))->selection = Achieve_AwardMilestoneCompletion(id);
        Achieve_AwardAllMilestoneAchievement(id, ((MatchScoreScreen *)(g_matchResultBadgeScreen))->icons[id]);
        Achieve_UpdateUnlockTiers(id);
    }
}



#if defined(VERSION_US)
unsigned int k_MatchReasonEncodedWords[1] = {
    0x10000B00,
};
#endif

#if defined(VERSION_EU)
unsigned int k_MatchReasonEncodedWordsBlock2[1] = {
    0x00CC00CD,
};
#endif

#if defined(VERSION_DE)
#if defined(VERSION_DE)
unsigned int k_MatchReasonEncodedWordsBlock1[1] = {
    (unsigned int)&g_lastResumedPoolSoundHandle + 0x4,
};
#endif
#endif
