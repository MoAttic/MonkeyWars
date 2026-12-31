/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Awards and trial progression on the real library: the medals of a match at their thresholds, the
 * rank titles, the record of a won trial in every trial mode, the trials it opens, and a profile
 * made anew over old memory. The card and the level data are stand ins. */
#include <math.h>
#include <string.h>

#include "ACHIEVE/ACHIEVE.H"
#include "ACHIEVE/ACHIEVE_RECORDTRIAL.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/STATERECAT91.H"
#include "PORT/HONORS_ROSTER.H"
#include "FRONTEND/RESULTSOPTIONSSCREEN.H"
#include "FRONTEND/RESULTS_MARKLINKEDTRIALSAVAILABLE.H"
#include "TYPES.H"
#include "determinism.h"
#include "input/in_pakfmt.h"
#include "motech/status.h"
#include "ui/screens/pak_card.h"
#include "ui/screens/trials_screens.h"

extern void Player_InitializeProfiles(void);
extern void Frontend_AwardMatchAchievements(s32 player, s32 *awarded);
extern void Defs_SetBitValue(u8 *bitArray, s32 index, s32 value);
extern s32 Defs_TestBit(void *bitArray, s32 index);
extern int Results_SelectSuggestedTrial(void);
extern s32 g_playerCountedShots[];
extern s32 Achieve_CountEarnedAchievements(s32 index);

enum {
    HUMANS = 4,
    MEDALS = 50,
    PRESET_HEADER = 22,
    PRESET_ROWS = 4,
    PRESET_COLUMNS = 20,
    TRIALS = 36
};

static _Alignas(
    8) u8 s_table[PRESET_HEADER + (size_t)PRESET_ROWS * PRESET_COLUMNS * sizeof(Preset)];
static int s_saves;
static uint8_t s_saved[IN_PAKFMT_PROFILE_BYTES];

void *Scene_GetBlLevelData(void *table, s32 key) {
    (void)table;
    (void)key;
    return s_table;
}

int Pak_PlayerSave(int slot, int profile, const uint8_t record[IN_PAKFMT_PROFILE_BYTES]) {
    (void)slot;
    (void)profile;
    s_saves++;
    memcpy(s_saved, record, sizeof s_saved);
    return MOTECH_OK;
}

/** Seats two humans who fired enough shots for a match to count. */
static void seat_duel(s8 minutes, s8 frags) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Player_InitializeProfiles();
    g_gameSettings.laps = minutes;
    g_gameSettings.players = frags;
    for (int i = 0; i < 2; i++) {
        g_gameSettings.playerSettings[i].enabled = 1;
        g_playerCountedShots[i] = 76;
    }
}

/** Awards the medals of one player into poisoned memory and adds them with the profile. */
static void award(Digest *digest, s32 player, s32 first, s32 second, const char *what) {
    s32 awarded[2];
    Poison_Buffer(awarded, sizeof awarded);
    Poison_Stack();
    Frontend_AwardMatchAchievements(player, awarded);
    Test_Check(awarded[0] == first && awarded[1] == second, what);
    DIGEST_ADD(digest, awarded);
    DIGEST_ADD(digest, g_localPlayerProfiles);
}

static void check_medals(Digest *digest) {
    seat_duel(5, 20);
    g_gameSettings.playerSettings[0].score = 14;
    award(digest, 0, -1, -1, "fourteen frags earn no medal");
    g_gameSettings.playerSettings[0].score = 15;
    award(digest, 0, 36, -1, "fifteen frags in a short match earn the quick medal");
    award(digest, 0, -1, -1, "a medal is given once");
    seat_duel(5, 20);
    g_playerCountedShots[1] = 75;
    g_gameSettings.playerSettings[0].score = 15;
    award(digest, 0, -1, -1, "a match with one shooting human gives nothing");
    seat_duel(0, 0);
    award(digest, 0, -1, -1, "a match with no limit gives nothing");
    seat_duel(-1, -1);
    award(digest, 0, -1, -1, "negative limits give nothing");
    award(digest, -1, -1, -1, "no seat before the first");
    award(digest, HUMANS, -1, -1, "no seat past the humans");

    static const struct {
        float left;
        s32 first, second;
    } clocks[] = {
        {13500.0f, 36, 44}, {12600.0f, 44, -1}, {NAN, 44, -1},
        {INFINITY, 44, -1}, {-1.0f, 44, -1},    {1.0e9f, 44, -1},
    };
    for (size_t i = 0; i < sizeof clocks / sizeof clocks[0]; i++) {
        seat_duel(20, 20);
        g_gameSettings.playerSettings[0].score = 15;
        g_gameSettings.counters.timeLimit = clocks[i].left;
        award(digest, 0, clocks[i].first, clocks[i].second,
              "the quick medal reads only a real clock");
    }

    seat_duel(20, 20);
    g_localPlayerProfiles[0].plays[3] = 2;
    g_localPlayerProfiles[0].plays[4] = 1;
    award(digest, 0, 3, 38, "the first two new medals are listed");
    Test_Check(Defs_TestBit(g_localPlayerProfiles[0].achievementFlags, 44) &&
                   !Defs_TestBit(g_localPlayerProfiles[0].achievementFlags, 4),
               "and the others are still given");
}

extern char *Match_UpdateRankText(s32 index);

/** Ranks and unlock tiers follow the medal count, and both outlive a wipe of the match settings. */
static void check_ranks(Digest *digest) {
    static const struct {
        int medals, rank;
    } ranks[] = {{0, 0}, {1, 0}, {2, 1}, {21, 10}, {22, 11}, {45, 18}, {MEDALS, 19}};
    for (size_t i = 0; i < sizeof ranks / sizeof ranks[0]; i++) {
        seat_duel(5, 5);
        for (int bit = 0; bit < ranks[i].medals; bit++) {
            Defs_SetBitValue(g_localPlayerProfiles[0].achievementFlags, bit, 1);
        }
        Achieve_UpdateUnlockTiers(0);
        BadgesPlayer badges;
        Poison_Buffer(&badges, sizeof badges);
        HonorsRoster_Clear();
        Test_Check(HonorsRoster_Add("TEST", (const uint8_t *)&g_localPlayerProfiles[0]) == MOTECH_OK &&
                       G_BadgesPlayer(0, &badges) == MOTECH_OK && strcmp(badges.rank, Match_UpdateRankText(0)) == 0 &&
                       g_localPlayerProfiles[0].rank == ranks[i].rank,
                   "the rank follows the medals");
        memset(&g_gameSettings, 0, sizeof g_gameSettings);
        Test_Check(Achieve_CountEarnedAchievements(0) == ranks[i].medals,
                   "the medals outlive the wipe");
        Digest_Add(digest, badges.name, sizeof badges.name);
        Digest_Add(digest, badges.rank, strlen(badges.rank));
        DIGEST_ADD(digest, badges.medal);
        DIGEST_ADD(digest, g_localPlayerProfiles);
    }
}

void Scenario_Awards(Digest *digest) {
    check_medals(digest);
    check_ranks(digest);
}

/** Puts one preset in the table: its reward code, the trials it opens and its time. */
static void preset_put(int row, int column, const Preset *preset) {
    memcpy(s_table + PRESET_HEADER + (size_t)(row * PRESET_COLUMNS + column) * sizeof *preset,
           preset, sizeof *preset);
}

/** A won trial of one mode and level, by the player of a card in the first seat. */
static void win(int mode, int level) {
    g_gameSettings.controllerMode = (u8)mode;
    g_gameSettings.counters.humanWon = 1;
    g_gameSettings.playerSettings[0].enabled = 1;
    g_selectedLevelId = level;
}

static void check_modes(Digest *digest) {
    static Preset stage;
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    Player_InitializeProfiles();
    g_localPlayerProfiles[0].player = 1;
    stage.recorded = 53;
    g_currentStagePreset = &stage;
    s_saves = 0;
    for (int mode = 1; mode <= 4; mode++) {
        preset_put(3, 0, &(Preset){.header = {0, 0, 0xFF}, .time = 100});
        for (int level = 0; level < TRIALS; level += 5) {
            win(mode, level);
            g_gameSettings.counters.timeLimit = 750.0f;
            Poison_Stack();
            Test_Check(Achieve_RecordTrialResult() == MOTECH_OK, "a won trial is recorded");
            if (mode != 1 || level < 35) {
                Test_Check(Defs_TestBit(g_localPlayerProfiles[0].levelFlags[mode - 1], level),
                           "in the bank of its mode");
            }
            DIGEST_ADD(digest, g_localPlayerProfiles);
            Digest_Add(digest, s_saved, sizeof s_saved);
            Digest_Add(digest, Achieve_SaveText(), strlen(Achieve_SaveText()));
        }
    }
    Test_Check(s_saves == 4 * 8, "every won trial saves the player of a card");

    /* The timed trial keeps the shortest time needed. */
    g_localPlayerProfiles[0].times[2] = 0;
    static const struct {
        float left;
        s32 best;
    } runs[] = {{750.0f, 50}, {600.0f, 50}, {900.0f, 40}, {0.0f, 40}};
    for (size_t i = 0; i < sizeof runs / sizeof runs[0]; i++) {
        win(3, 2);
        g_gameSettings.counters.timeLimit = runs[i].left;
        Test_Check(Achieve_RecordTrialResult() == MOTECH_OK &&
                       g_localPlayerProfiles[0].times[2] == runs[i].best,
                   "only a faster run replaces the time");
    }
    static const s32 outside[] = {-1, TRIALS, INT32_MAX, INT32_MIN};
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; i++) {
        static Profile before[HUMANS];
        memcpy(before, g_localPlayerProfiles, sizeof before);
        win(3, outside[i]);
        Test_Check(
            Achieve_RecordTrialResult() == MOTECH_ERR_NOT_FOUND &&
                memcmp((const u8 *)before, (const u8 *)g_localPlayerProfiles, sizeof before) == 0,
            "a timed level past the records changes nothing");
    }
    g_gameSettings.counters.humanWon = 0;
    Test_Check(Achieve_RecordTrialResult() == MOTECH_OK && Achieve_SaveText()[0] == '\0',
               "a lost trial saves nothing");
    DIGEST_ADD(digest, g_localPlayerProfiles);
}

/** A finished trial opens the trials its preset names, in the preset of its play mode. */
static void check_links(Digest *digest) {
    static const int rows[] = {-1, 0, 1, 3, 2};
    for (int mode = 1; mode <= 4; mode++) {
        memset(&g_gameSettings, 0, sizeof g_gameSettings);
        memset(&g_trialCatalogue, 0, sizeof g_trialCatalogue);
        memset(s_table, 0, sizeof s_table);
        g_gameSettings.controllerMode = (u8)mode;
        preset_put(rows[mode], 0, &(Preset){.header = {8, 36, 0xFF}});
        Test_Check(Results_MarkLinkedTrialsAvailable(6) == MOTECH_OK &&
                       Defs_TestBit(g_trialCatalogue.pending, 7) &&
                       Defs_TestBit(g_trialCatalogue.pending, 35),
                   "both linked trials open, and the empty and unused links open none");
        Defs_SetBitValue(g_trialCatalogue.owned, 6, 1);
        Defs_SetBitValue(g_trialCatalogue.owned, 7, 1);
        g_selectedLevelId = 6;
        Test_Check(Results_SelectSuggestedTrial() == MOTECH_OK && g_trialCatalogue.selection == 6,
                   "a lost trial keeps the cursor");
        g_gameSettings.counters.humanWon = 1;
        Test_Check(Results_SelectSuggestedTrial() == MOTECH_OK && g_trialCatalogue.selection == 7,
                   "a won trial moves to the first it leads to");
        DIGEST_ADD(digest, g_trialCatalogue);
    }
    g_gameSettings.controllerMode = 0;
    Test_Check(Results_MarkLinkedTrialsAvailable(6) == MOTECH_ERR_NOT_FOUND,
               "a match that is no trial opens none");
}

/**
 * A profile made over old memory holds nothing of it, but for one byte past the character kinds and
 * four of padding, none of which the game reads.
 */
static void check_fresh_profiles(Digest *digest) {
    memset(g_localPlayerProfiles, Poison_Fill(), sizeof g_localPlayerProfiles);
    Player_InitializeProfiles();
    u8 *bytes = (u8 *)&g_localPlayerProfiles[0];
    static Profile poisoned;
    memcpy(&poisoned, bytes, sizeof poisoned);
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    Player_InitializeProfiles();
    const size_t unused_kind = offsetof(Profile, kindFlags) + sizeof poisoned.kindFlags - 1;
    const size_t before_times = offsetof(Profile, levelFlags) + sizeof poisoned.levelFlags;
    const size_t tail = offsetof(Profile, setting) + sizeof poisoned.setting;
    for (size_t i = 0; i < sizeof poisoned; i++) {
        const bool kept =
            i == unused_kind || (i >= before_times && i < offsetof(Profile, times)) || i >= tail;
        Test_Check(((const u8 *)&poisoned)[i] == (kept ? Poison_Fill() : bytes[i]),
                   "a new profile writes every byte the game reads");
    }
    DIGEST_ADD(digest, g_localPlayerProfiles);
}

void Scenario_Trials(Digest *digest) {
    check_modes(digest);
    check_links(digest);
    check_fresh_profiles(digest);
}
