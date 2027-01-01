/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Ranks, medals, costumes, characters, weapon sets and cheats as trials and matches unlock them. */
#include <string.h>

#include "progression_fixture.h"

extern s32 Achieve_AwardCharacterCompletionUnlock(s32 player);
extern int g_playerCountedShots[];

static void set_achievements(int seat, int count) {
    u8 *flags = g_localPlayerProfiles[seat].achievementFlags;
    for (int i = 0; i < ACHIEVEMENTS; i++) {
        Defs_SetBitValue(flags, i, i < count);
    }
}

/* The rank goes up at these achievement counts, up to the top rank at all fifty. */
static void check_ranks(void) {
    static const int thresholds[] = {0,  2,  4,  6,  8,  10, 12, 14, 16, 18,
                                     20, 22, 25, 28, 31, 34, 37, 40, 45, 50};
    Fixture_Boot(0);
    const char *previous = nullptr;
    int rank = -1;
    for (int count = 0; count <= ACHIEVEMENTS; count++) {
        set_achievements(0, count);
        const char *title = Match_UpdateRankText(0);
        const bool up = rank + 1 < (int)(sizeof thresholds / sizeof thresholds[0]) &&
                        count == thresholds[rank + 1];
        rank += up;
        Test_Check(title != nullptr && title[0] != '\0', "every rank has a title");
        Test_Check(g_localPlayerProfiles[0].rank == rank, "the rank of the achievement count");
        Test_Check(previous == nullptr || (strcmp(previous, title) != 0) == up,
                   "the title changes only when the rank does");
        previous = title;
    }
    Test_Check(rank == 19, "all fifty achievements give the top rank");
}

static void check_costumes(void) {
    Fixture_Boot(0);
    int previous = 0;
    for (int count = 0; count <= ACHIEVEMENTS; count++) {
        set_achievements(0, count);
        Achieve_UpdateUnlockTiers(0);
        int extra = 0;
        for (int row = 0; row < ROSTER; row++) {
            extra += Menu_CountCostumes(0, g_frontendKeyEntries[row].characterIndex) - 1;
        }
        Test_Check(extra >= previous, "a costume once unlocked stays");
        previous = extra;
        for (int row = 0; row < ROSTER; row++) {
            Test_Check(Menu_CountCostumes(1, g_frontendKeyEntries[row].characterIndex) == 1,
                       "another profile earns nothing");
        }
    }
    Test_Check(previous > 0, "all achievements unlock costumes");
}

enum { STARTERS = 4 };

static int count_open(void) {
    bool open[ROSTER];
    Menu_OpenCharacters(open);
    int count = 0;
    for (int row = 0; row < ROSTER; row++) {
        count += open[row];
    }
    return count;
}

static bool character_open(int character) {
    bool open[ROSTER];
    Menu_OpenCharacters(open);
    for (int row = 0; row < ROSTER; row++) {
        if (g_frontendKeyEntries[row].characterIndex == character) {
            return open[row];
        }
    }
    Test_Check(false, "the roster names the character");
    return false;
}

/** The starters are open to a new profile and to an empty seat in every play mode, and nobody else
 * is. */
static void check_starters(void) {
    static const int starters[] = {0, 1, 5, 7};
    static const u8 modes[] = {MODE_MATCH, MODE_ONE_PLAYER, MODE_TWO_PLAYER};
    Fixture_Boot(0);
    for (int seated = 0; seated < 2; seated++) {
        if (seated) {
            Fixture_Seat(0, 0);
        }
        for (size_t m = 0; m < sizeof modes / sizeof modes[0]; m++) {
            g_gameSettings.controllerMode = modes[m];
            for (size_t i = 0; i < sizeof starters / sizeof starters[0]; i++) {
                Test_Check(character_open(starters[i]), "a starter is open in every play mode");
            }
            Test_Check(count_open() == STARTERS, "and every other character is earned");
        }
    }
    for (int seat = 0; seat < STARTERS; seat++) {
        Test_Check(character_open(Menu_FirstFighter(seat)),
                   "a seat opens on a character it may choose");
    }
}

static void check_characters(void) {
    /* The characters a finished ladder sets a flag for, and the flag. */
    static const struct {
        int character, flag;
    } ladders[] = {{0, 17}, {1, 6}, {2, 3}, {3, 4},  {4, 14}, {5, 1},
                   {6, 18}, {7, 8}, {8, 9}, {9, 10}, {17, 2}};
    Fixture_Boot(0);
    Fixture_Seat(0, 0);
    g_gameSettings.controllerMode = MODE_ONE_PLAYER;
    const int start = count_open();
    Test_Check(start > 0, "a new profile can pick some character");

    int previous = start;
    for (size_t i = 0; i < sizeof ladders / sizeof ladders[0]; i++) {
        g_gameSettings.playerSettings[0].character = (s8)ladders[i].character;
        Test_Check(Fixture_PlayTrial(MODE_ONE_PLAYER, TRIALS - 1, true) == MOTECH_OK, "a ladder");
        const u8 *flags = &g_localPlayerProfiles[0].achievementFlags[7];
        Test_Check(Defs_TestBit((void *)flags, ladders[i].flag) == 1, "the ladder sets its flag");
        g_gameSettings.controllerMode = MODE_ONE_PLAYER;
        const int now = count_open();
        Test_Check(now >= previous, "a character once unlocked stays");
        previous = now;
    }
    Test_Check(previous > start, "finishing ladders opens characters");
    const u8 *flags = &g_localPlayerProfiles[0].achievementFlags[7];
    for (int group = 11; group <= 13; group++) {
        Test_Check(Defs_TestBit((void *)flags, group) == 1, "every group of three opens");
    }

    /* A profile with no player counts for nobody. */
    g_localPlayerProfiles[0].player = -1;
    Test_Check(count_open() == STARTERS, "an empty seat unlocks no character beside the starters");
    Fixture_Option("g_unlockAllWeapons", true);
    Fixture_Option("g_unlockAllTrials", true);
    Test_Check(count_open() == STARTERS,
               "the switches of the weapons and the trials unlock no character");
    Fixture_Options(false, false);
    Fixture_Option("g_unlockAllCharacters", true);
    Test_Check(count_open() == ROSTER - 4,
               "the switch opens all but the four of no one player trial");
    g_gameSettings.controllerMode = MODE_MATCH;
    Test_Check(count_open() == ROSTER, "a match opens the whole roster with the switch");
    Fixture_Options(false, false);
    Test_Check(count_open() == STARTERS, "a match offers the starters");
    g_gameSettings.flags = 0x8000000u;
    Test_Check(count_open() == ROSTER, "the all characters cheat opens the roster");
    g_gameSettings.controllerMode = MODE_ONE_PLAYER;
    Test_Check(count_open() == STARTERS, "the cheat does not open a one player trial");
}

static void check_weapon_sets(void) {
    Fixture_Boot(0);
    Fixture_Seat(0, 0);
    g_gameSettings.controllerMode = MODE_ONE_PLAYER;
    int icons[8];
    const int fresh = Menu_TrialLoadout(0, icons, 8);
    Test_Check(fresh == 3, "a new profile carries the three of its eight weapons it has");
    Fixture_Option("g_unlockAllCharacters", true);
    Test_Check(Menu_TrialLoadout(0, icons, 8) == fresh, "the switch of the characters unlocks no weapon");
    Fixture_Options(false, false);
    Fixture_Option("g_unlockAllWeapons", true);
    Test_Check(Menu_TrialLoadout(0, icons, 8) > fresh, "the switch of the weapons carries the others too");
    Fixture_Options(false, false);
    Test_Check(Menu_TrialLoadout(0, icons, 8) == fresh, "and they are locked again once it is off");

    for (int trial = 0; trial < 12; trial++) {
        const int before = Menu_TrialLoadout(0, icons, 8);
        Test_Check(Fixture_PlayTrial(MODE_ONE_PLAYER, trial, true) == MOTECH_OK, "a trial");
        Test_Check(Menu_TrialLoadout(0, icons, 8) >= before, "a weapon once unlocked stays");
    }
    const int later = Menu_TrialLoadout(0, icons, 8);
    Test_Check(later > fresh, "trials unlock weapons");

    static SharedPlayer player;
    static struct Model model;
    memset(&player, 0, sizeof player);
    for (int i = 0; i < 8; i++) {
        model.slots[i] = 1219 + 1 + i;
    }
    player.actor.definition = &model;
    player.record = &g_gameSettings.playerSettings[0];
    Achieve_ApplyProfileWeaponUnlocks(&player);
    for (int weapon = 1; weapon <= 8; weapon++) {
        Test_Check(player.slots[weapon].kind ==
                       Player_HasProfileUnlockFlag((u8 *)&g_localPlayerProfiles[0], weapon),
                   "the match gives the weapons the profile unlocked");
    }
    memset(player.slots, 0, sizeof player.slots);
    Fixture_Option("g_unlockAllWeapons", true);
    Achieve_ApplyProfileWeaponUnlocks(&player);
    for (int weapon = 1; weapon <= 8; weapon++) {
        Test_Check(player.slots[weapon].kind == 1, "the match gives every weapon of the character with the switch on");
    }
    Fixture_Options(false, false);
}

/* One finished match between two humans, with every medal threshold met or missed by one. */
static void stand_match(int seat_score) {
    Fixture_Boot(0);
    for (int seat = 0; seat < 2; seat++) {
        Fixture_Seat(seat, seat);
        g_playerCountedShots[seat] = 76;
    }
    g_playerCountedShots[2] = 0;
    g_playerCountedShots[3] = 0;
    g_gameSettings.laps = 10;
    g_gameSettings.players = 20;
    g_gameSettings.counters.timeLimit = 0.0f;
    g_gameSettings.playerSettings[0].score = (s16)seat_score;
    g_gameSettings.playerSettings[1].score = (s16)(seat_score + 10);
    g_gameSettings.playerSettings[1].unknown02 = 1;
}

static bool medal(int index) {
    return Defs_TestBit(g_localPlayerProfiles[0].achievementFlags, index) == 1;
}

static void check_medals(void) {
    s32 awarded[2];

    stand_match(0);
    Frontend_AwardMatchAchievements(0, awarded);
    Test_Check(medal(38) && medal(44) && !medal(36) && !medal(39) && !medal(40),
               "no score in a long match earns the clean medals");
    Test_Check(awarded[0] == 38 && awarded[1] == 44, "the new medals are listed");
    Frontend_AwardMatchAchievements(0, awarded);
    Test_Check(awarded[0] == -1 && awarded[1] == -1, "a medal is given once");

    stand_match(0);
    for (int seat = 2; seat < PROFILES; seat++) {
        Fixture_Seat(seat, seat);
        g_gameSettings.playerSettings[seat].score = 10;
    }
    Frontend_AwardMatchAchievements(0, awarded);
    Test_Check(medal(40) && medal(44) && awarded[0] == 38 && awarded[1] == 40,
               "three humans ten ahead earn a medal, and only the first two are listed");

    stand_match(15);
    g_gameSettings.playerSettings[0].total = 5;
    g_gameSettings.playerSettings[0].rewardStatistic = 10;
    g_localPlayerProfiles[0].wins = 1001;
    g_localPlayerProfiles[0].deaths = 1001;
    g_localPlayerProfiles[0].plays[3] = 2;
    g_localPlayerProfiles[0].plays[4] = 1;
    Frontend_AwardMatchAchievements(0, awarded);
    Test_Check(medal(3) && !medal(4), "a character badge needs two plays");
    Test_Check(!medal(36) && !medal(37) && medal(39) && medal(41) && medal(42) && medal(43),
               "a score in ten minutes is no quick score");

    stand_match(25);
    g_gameSettings.laps = 5;
    Frontend_AwardMatchAchievements(0, awarded);
    Test_Check(medal(36) && medal(37), "a fast score earns both quick medals");
    stand_match(14);
    g_gameSettings.laps = 5;
    Frontend_AwardMatchAchievements(0, awarded);
    Test_Check(!medal(36), "one point short earns no quick medal");

    stand_match(0);
    g_playerCountedShots[1] = 75;
    Frontend_AwardMatchAchievements(0, awarded);
    Test_Check(awarded[0] == -1 && !medal(38), "a match with one real player awards nothing");

    stand_match(0);
    s32 listed[PROFILES][2];
    memset(listed, 0x5A, sizeof listed);
    Frontend_AwardResultAchievements(listed);
    Test_Check(listed[0][0] == 38 && listed[2][0] == 0x5A5A5A5A, "only the humans are listed");
    Test_Check(g_localPlayerProfiles[0].kindFlags[3] == 2,
               "two medals raise the first weapon level");
}

static void check_cheats(void) {
    Fixture_Boot(0);
    Fixture_Seat(0, 0);
    static const int need[] = {6, 10, 12, 14};
    for (int count = 0; count <= 15; count++) {
        set_achievements(0, count);
        Test_Check(Cheat_Total() == count,
                   "the cheats count the achievements of the seated players");
        for (int cheat = 0; cheat < 4; cheat++) {
            Test_Check(Cheat_Need(cheat) == need[cheat] &&
                           Cheat_Locked(cheat) == (count < need[cheat]),
                       "a cheat unlocks at its count");
            Cheat_Set(cheat, 1);
            Test_Check(Cheat_IsOn(cheat) == (count >= need[cheat]), "a locked cheat stays off");
            Cheat_Set(cheat, 0);
        }
    }
    Fixture_Seat(1, 1);
    set_achievements(0, 3);
    set_achievements(1, 3);
    Test_Check(Cheat_Total() == 6, "seated players add their achievements");
    g_localPlayerProfiles[1].player = -1;
    Test_Check(Cheat_Total() == 3, "an empty seat adds none");

    Test_Check(Cheat_Enter(0x432) == 0 && Cheat_Total() == 3, "a wrong code unlocks nothing");
    Test_Check(Cheat_Enter(0x433) == 1 && Cheat_Total() == 40 && !Cheat_Locked(3), "the code");
    Cheat_Reset();
    Test_Check(Cheat_Total() == 3, "the code is forgotten on reset");
    Fixture_Options(false, true);
    Test_Check(Cheat_Total() == 40, "the switch unlocks the cheats");
    Test_Check(Cheat_Locked(-1) && Cheat_Locked(4) && !Cheat_IsOn(-1) && !Cheat_IsOn(4),
               "a cheat that does not exist stays locked");
}

void Test_Unlocks(void) {
    check_ranks();
    check_costumes();
    check_starters();
    check_characters();
    check_weapon_sets();
    check_medals();
    check_cheats();
}
