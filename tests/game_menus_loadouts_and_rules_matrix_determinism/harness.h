/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file harness.h
 * @brief The fakes the matrix tests share, the poisoned fresh start and the steps of Create Match
 * over the real units.
 */
#ifndef GAME_MENUS_MATRIX_HARNESS_H
#define GAME_MENUS_MATRIX_HARNESS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/CONTROL.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT91.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/EQUIP_ACTIVATEEQUIPMENTPANEL.H"
#include "FRONTEND/EQUIP_LOADEQUIPMENTSELECTIONS.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "FRONTEND/RESULTS_MARKLINKEDTRIALSAVAILABLE.H"
#include "FRONTEND/SCREEN.H"
#include "MENU/MENU_MODELS.H"
#include "PORT/MENU_SEAM.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/select_state.h"
#include "ui/screens/title_state.h"
#include "ui/ui_screen.h"

enum {
    HUMANS_MAX = 4,
    SEATS = 8,
    BOT_REQUESTS = JOIN_REQUESTS,
    WEAPONS = 22,
    MENU_MODE = 8,
    TRANSITION_MODE = 20
};
/** The two memory patterns a fresh start is poisoned with. */
enum { POISON_A = 0xA5, POISON_B = 0x5A };

/** What the fakes counted since the last fresh start. */
typedef struct Seen {
    int stack_depth;
    int starts;
    int blocks;
    int cues;
} Seen;

extern Seen g_seen;

/** Poisons every record the units under test write, then gives them the state a new player starts
 * from. */
void Harness_Fresh(int fill, uint32_t seed);
/** Makes the random stream count 0, 1, 2 and so on. */
void Harness_CountingDraws(void);
/** Sends one action to the match setup pages. */
int Harness_Match(int owner, MwuiActionKind kind, int id, int delta);
/** Seats a number of humans with the characters 0, 1, 2 and 3. */
void Harness_SeatHumans(int humans);
/** Confirms an arena entry, which opens the match options. */
void Harness_OpenOptions(int category, int entry);
/** Opens the loadout page of a match whose map is set. */
void Harness_OpenRacks(void);
/** Turns the bot row until it shows a count, then the skill row until it shows a skill. */
void Harness_ChooseBots(int bots, int skill);
/** Counts the seats a bot holds. */
int Harness_BotSeats(void);

void Rules_Run(void);
void Loadouts_Run(void);
void Bots_Run(void);
void Determinism_Run(void);

extern void Join_ResetJoinRequestEntries(void);
extern void Join_RandomizeJoinRequestEntries(s32 count, s32 level);
extern s32 Join_CountUsedSlots(void);
extern s32 Join_GetJoinRequestRank(void);
extern s32 Join_GetJoinRankThreshold(s32 column, s32 row);
extern s32 Join_ScoreJoinRequestEntries(void);
extern s32 Random_AddStageOpponent(u8 *request);
extern s32 ScenarioSetup_IsCupSelected(void);
extern s32 ScenarioSetup_IsCupComplete(void);
extern s32 ScenarioSetup_StartRandomCupStage(void);
extern int ScenarioSetup_GetCategoryEntryCount(int index);
extern int ScenarioSetup_CategoryToList(int category);
extern int Setup_Confirm(void);
extern s32 Defs_TestBit(void *bits, s32 index);
extern void Defs_SetBitValue(u8 *bits, s32 index, s32 value);
extern void Player_InitializeProfiles(void);
extern void Player_SetAchievementFlag7(Profile *record, s32 index);
extern s32 Player_TestAchievementFlag7(Profile *record, s32 index);
extern s32 Achieve_AwardCharacterCompletionUnlock(s32 player);
extern int Results_SelectSuggestedTrial(void);
extern MatchState *Match_StateGet(void);
extern void MatchOptions_SeatBots(void);

#endif
