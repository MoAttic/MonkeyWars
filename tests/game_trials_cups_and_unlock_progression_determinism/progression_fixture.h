/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The world the progression tests run in. The trial, cup, rank, award, unlock and
 * Controller Pak units are the real game library. The level pack, the screen stack, the sound and
 * the start of a match are stand ins (progression_fixture.c).
 */
#ifndef PROGRESSION_FIXTURE_H
#define PROGRESSION_FIXTURE_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ACHIEVE/ACHIEVE.H"
#include "PORT/ARENA_ROTATION.H"
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "COMMON/CONTROL.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "PORT/MENU_SEAM.H"
#include "input/in_pak.h"
#include "input/in_pakfmt.h"
#include "motech/status.h"
#include "test_check.h"
#include "ui/screens/pak_card.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

extern void Player_InitializeProfiles(void);
extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Defs_SetBitValue(u8 *bitArray, s32 index, s32 value);
extern s32 Player_HasProfileUnlockFlag(u8 *profile, s32 index);
extern char *Match_UpdateRankText(s32 index);
extern void Frontend_AwardMatchAchievements(s32 player, s32 *awarded);
extern void Frontend_AwardResultAchievements(s32 awarded[][2]);
extern void Frontend_StartNextMatch(void);
extern void Achieve_ApplyProfileWeaponUnlocks(SharedPlayer *player);
extern void Menu_OpenCharacters(bool open[]);
extern s32 Menu_CountCostumes(s32 player, s32 key);
extern int Menu_TrialLoadout(int player, int *weapons_out, int max_weapons);
extern void Menu_DrawCharacterPreviews(bool fighters);
extern void Achieve_SelectPostResultScreen(void);
extern void Achieve_AwardAllMilestoneAchievement(s32 player, s32 *award);

extern int ScenarioSetup_GetCategoryEntryCount(int index);
extern s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection);

extern int Cheat_IsOn(int cheat);
extern void Cheat_Set(int cheat, int on);
extern int Cheat_Need(int cheat);
extern int Cheat_Total(void);
extern int Cheat_Locked(int cheat);
extern int Cheat_Enter(unsigned buttons);
extern void Cheat_Reset(void);

/** Counts the fixture shares. */
enum { TRIALS = 36, CUPS = 4, PROFILES = 4, ACHIEVEMENTS = 50, ROSTER = 17 };

/** The play modes of the trial kinds. */
enum {
    MODE_MATCH = 0,
    MODE_ONE_PLAYER = 1,
    MODE_TWO_PLAYER = 2,
    MODE_TIMED = 3,
    MODE_CAMPAIGN = 4
};

/** The arenas of Mystic and of Wicked Dance, whose goals count the tags and the team frags of the preset. */
enum { MYSTIC = 15, WICKED_DANCE = 20 };

/** Seconds a timed trial preset allows. A preset holds them in one byte. */
enum { TIMED_PRESET_SECONDS = 200 };

/** The table header of an engine record, with the ABI version built from unsigned parts. */
#define FIXTURE_TABLE_HEADER(type)                                                                 \
    {(uint32_t)sizeof(type), ((uint32_t)MOTECH_ABI_MAJOR << 16U) | (uint32_t)MOTECH_ABI_MINOR}

/** Whether two records hold the same bytes, padding included. */
static inline bool Fixture_SameBytes(const void *first, const void *second, size_t size) {
    return memcmp(first, second, size) == 0;
}

/** The reward code each trial preset carries, one of every kind across the ladder. */
extern const uint8_t k_reward_codes[TRIALS];

/** The fighter a level record names for its trial. */
static inline int Fixture_LevelFighter(int trial) {
    return (trial % 5) + 1;
}

/** Creates the engine, registers the two option cvars, the card slots and the trial screens. Call
 * once. */
void Fixture_Start(void);

/**
 * Gives the game what a boot gives it: no match, no seats, four new profiles. Every byte the game
 * is expected to write itself is filled with the poison first.
 */
void Fixture_Boot(uint8_t poison);

/**
 * Writes the one player presets as a pack with a tree per character holds them: each stage of a tree counts its goal and leads
 * to the next one, and a stage outside it is blank. Only one tree holds Mystic and Wicked Dance.
 * @param holder Roster id of the character with that tree.
 */
void Fixture_SideStages(int holder);

/** Sets the two option switches the units read. */
void Fixture_Options(bool all_unlocks, bool all_cheats);

/**
 * Turns one option.
 * @param name Its cvar.
 * @param on The new state.
 */
void Fixture_Option(const char *name, bool on);

/** Seats a human on a seat with a character, its profile belonging to no card. */
void Fixture_Seat(int seat, int character);

/** Starts a trial as the trial map does and returns the preset the match plays. */
void Fixture_PrepareTrial(int mode, int trial);

/** Plays a trial: prepare, set the winner and record. Returns what Achieve_RecordTrialResult
 * returns. */
int Fixture_PlayTrial(int mode, int trial, bool won);

/** Owner of the screen on top, or -1. */
int Fixture_TopScreen(void);

/** Takes down every screen and forgets the calls seen. */
void Fixture_ClearScreens(void);

/** The registered screen of an owner, or nullptr. */
const UI_ScreenDef *Fixture_Screen(int owner);

/** Matches the cup flow started since the last clear. */
int Fixture_MatchStarts(void);

/** Writes a card holding the players ALPHA and BRAVO into the memory card file of port one. */
void Fixture_InsertCard(void);

/** Number of bits set in a bit array of the given length. */
int Fixture_CountBits(const u8 *bits, int length);

/** Adds bytes to an FNV-1a digest. */
uint64_t Fixture_Hash(uint64_t hash, const void *data, size_t size);

/** Adds every field the game writes of a profile to a digest. Padding and spare bytes are left out.
 */
uint64_t Fixture_HashProfile(uint64_t hash, const Profile *profile);

/** The first value of an FNV-1a digest. */
#define FIXTURE_HASH_START UINT64_C(1469598103934665603)

void Test_Progression(void);
void Test_Unlocks(void);
void Test_Persistence(void);
void Test_Determinism(void);
void Test_HiddenModes(void);

#endif
