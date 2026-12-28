/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The shared fixture of the bot setup tests: the game globals the real units read, the engine
 * fakes, and the checks of a seated match. */
#ifndef GAME_BOT_SUPPORT_H
#define GAME_BOT_SUPPORT_H

#include <stdint.h>
#include <string.h>

#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "TYPES.H"
#include "client/cl_quick_match.h"
#include "qcommon/com_rng.h"
#include "test_check.h"
#include "ui/screens/match_ids.h"

enum {
    SEATS = 8,
    PLAYERS = 4,
    REQUESTS = JOIN_REQUESTS,
    TIERS = 3,
    COLUMNS = 17,
    WEAPONS = 22,
    FIRST_WEAPON_MODEL = 1219,
    CHARACTERS = 19,
    ARENAS = 9
};

extern void Join_ResetJoinRequestEntries(void);
extern void Join_RandomizeJoinRequestEntries(s32 count, s32 level);
extern void Join_SpreadJoinRequestEntries(s32 count);
extern void Join_SeatJoinRequests(void);
extern s32 Join_CountOpenPlayerSlots(void);
extern s32 Join_CountUsedSlots(void);
extern s32 Join_CycleJoinRequestRank(s32 unused0, s32 unused1, u32 eventData, s32 eventValue);
extern s32 Key_FindKeyIndex(s32 key);
extern s32 Random_AddStageOpponent(u8 *request);
extern void Random_SetupRandomTeams(void);
extern void Frontend_StartQuickmatchSetup(int humans, CL_QuickMatchSetup *setup, int level);
extern void Frontend_StartNextQuickmatch(void);
extern int Frontend_ShuffleQuickmatch(void);
extern void G_MenuTitleEnter(void);
extern int MatchOptions_Open(void);
extern int MatchOptions_Step(int row, int delta);
extern void MatchOptions_SeatBots(void);

/* The row of the bot being edited on the join screen, which Join_CycleJoinRequestRank reads. */
void Fixture_SelectRequest(int row);

/* Fills every game global the units read with one byte, then applies only the state a fresh main
 * menu holds: the first language, no seat taken and no profile in use. */
void Fixture_Poison(int fill);

/* The arena list size the draw is given. */
int Fixture_ArenaCount(int kind);

/* The weapon model id the fake character model holds in a slot, 0 for an empty slot. */
s32 Fixture_ModelSlot(int character, int slot);

/* Draws a Quickmatch setup from its own stream, so no state of an earlier draw reaches it. */
CL_QuickMatchSetup Fixture_Draw(uint64_t seed, int skill);

/* Seats the match of a drawn setup for a number of humans, with bots up to four fighters. */
void Fixture_Seat(int humans, CL_QuickMatchSetup *setup);

/* Checks every seat of a Quickmatch match: humans first and unlocked, bots from slot 7 down, no
 * other seat taken, four different characters, a bot tier in range with the name of its tier, and
 * the human loadout: a full rack, or the weapons of the model for a character with a fixed one. */
void Fixture_CheckMatch(int humans);

uint64_t Fixture_Hash(uint64_t digest, const void *bytes, size_t size);
uint64_t Fixture_HashSeats(uint64_t digest);

#endif
