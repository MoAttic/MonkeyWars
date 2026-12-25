/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The medals a finished match gives, each at the last value that misses it and the first that earns
 * it, the matches and players that earn none, and the win the first row of the table takes. */
#include <math.h>
#include <string.h>

#include "motech/status.h"
#include "results_fixture.h"
#include "ui/screens/trials_screens.h"

extern void Frontend_AwardMatchAchievements(s32 player, s32 *awarded);
extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Defs_SetBitValue(u8 *bitArray, s32 index, s32 value);

/** The arena medals come first. */
enum { ARENA_MEDALS = 36 };

/** The medals of one match, after those of the arenas. */
enum { QUICK_15 = 36, QUICK_25, NO_KILL, SUICIDES, OUTCLASSED, KILLS, DEATHS, REWARD, NO_DEATH };

/** Ticks of the match clock in a minute. */
enum { MINUTE = 900, COUNT_CAP = 99999 };

/** Seats two humans with enough shots, so the match qualifies, the second with 3 frags and a death.
 */
static Shared_PlayerSettingsRecord *duel(int frags) {
    Fixture_Match(RESULTS_GOAL_DEATHMATCH, 0xA5);
    Shared_PlayerSettingsRecord *me = Fixture_Human(0, "ANA", frags);
    Fixture_Human(1, "BEN", 3)->unknown02 = 1;
    me->unknown02 = 1;
    return me;
}

/** Gives player 0 its medals and tells whether one of them is this one. */
static bool earns(int medal) {
    s32 awarded[2];
    Frontend_AwardMatchAchievements(0, awarded);
    return Defs_TestBit(g_localPlayerProfiles[0].achievementFlags, medal) != 0;
}

/** Each medal at the edge of its rule. */
void Case_MedalBoundaries(void) {
    duel(14);
    g_gameSettings.laps = 5;
    Test_Check(!earns(QUICK_15), "14 frags are too few");
    duel(15);
    g_gameSettings.laps = 5;
    Test_Check(earns(QUICK_15), "15 frags in a match of five minutes");

    /* A longer match counts the minutes played: its length less the whole minutes left on the
     * clock. */
    duel(15);
    g_gameSettings.counters.timeLimit = 4.0f * MINUTE + 1.0f;
    Test_Check(!earns(QUICK_15), "15 frags in six minutes are too slow");
    duel(15);
    g_gameSettings.counters.timeLimit = 5.0f * MINUTE + 1.0f;
    Test_Check(earns(QUICK_15), "15 frags in five minutes");
    static const float unreal[] = {-1.0f, 1.0e9f, INFINITY, NAN};
    for (size_t i = 0; i < sizeof unreal / sizeof unreal[0]; i++) {
        duel(15);
        g_gameSettings.counters.timeLimit = unreal[i];
        Test_Check(!earns(QUICK_15), "an unreal clock earns no timed medal");
    }

    duel(24);
    Test_Check(!earns(QUICK_25), "24 frags are too few");
    duel(25);
    Test_Check(earns(QUICK_25), "25 frags in a match of ten minutes");
    duel(25);
    g_gameSettings.laps = 11;
    Test_Check(!earns(QUICK_25), "eleven minutes played are too slow");

    duel(0);
    Test_Check(earns(NO_KILL), "no frag in a long match");
    duel(0);
    g_gameSettings.players = 19;
    Test_Check(!earns(NO_KILL), "a frag limit of 19 is no long match");
    duel(0);
    g_gameSettings.laps = 9;
    Test_Check(!earns(NO_KILL), "nine minutes are no long match");
    duel(1);
    Test_Check(!earns(NO_KILL), "one frag is one too many");

    duel(1)->total = 4;
    Test_Check(!earns(SUICIDES), "four suicides are too few");
    duel(1)->total = 5;
    Test_Check(earns(SUICIDES), "five suicides");

    duel(1)->rewardStatistic = 9;
    Test_Check(!earns(REWARD), "nine are too few");
    duel(1)->rewardStatistic = 10;
    Test_Check(earns(REWARD), "ten in a long match");

    duel(1);
    Test_Check(!earns(NO_DEATH), "one death is one too many");
    duel(1)->unknown02 = 0;
    Test_Check(earns(NO_DEATH), "no death in a long match");

    for (int lead = 9; lead <= 10; lead++) {
        duel(2);
        Fixture_Human(1, "BEN", 2 + lead);
        Fixture_Human(2, "CAL", 2 + lead);
        Fixture_Human(3, "DEE", 2 + lead);
        Test_Check(earns(OUTCLASSED) == (lead == 10), "every other human ten ahead");
    }
    duel(2);
    Fixture_Human(1, "BEN", 20);
    Fixture_Human(2, "CAL", 20);
    Fixture_Bot(3, "DOT", 20);
    Test_Check(!earns(OUTCLASSED), "a bot does not count as one of the others");

    /* The profile holds its frags at .wins and its deaths at .deaths. */
    duel(1);
    g_localPlayerProfiles[0].wins = 1000;
    g_localPlayerProfiles[0].deaths = 1000;
    Test_Check(!earns(KILLS) && !earns(DEATHS), "a thousand is not past a thousand");
    duel(1);
    g_localPlayerProfiles[0].wins = 1001;
    g_localPlayerProfiles[0].deaths = 1001;
    Test_Check(earns(KILLS) && earns(DEATHS), "past a thousand kills and deaths");

    for (int arena = 0; arena < ARENA_MEDALS; arena++) {
        duel(1);
        g_localPlayerProfiles[0].plays[arena] = 1;
        Test_Check(!earns(arena), "one win in an arena is too few");
        duel(1);
        g_localPlayerProfiles[0].plays[arena] = 2;
        Test_Check(earns(arena), "two wins in an arena");
    }

    /* More than two new medals: all are kept, the first two are listed, and none is given twice. */
    duel(0)->total = 5;
    g_gameSettings.playerSettings[0].unknown02 = 0;
    s32 awarded[2];
    Frontend_AwardMatchAchievements(0, awarded);
    Test_Check(awarded[0] == NO_KILL && awarded[1] == SUICIDES,
               "the first two new medals in the order of the rules");
    Test_Check(Defs_TestBit(g_localPlayerProfiles[0].achievementFlags, NO_DEATH) != 0,
               "the third medal is kept unlisted");
    Frontend_AwardMatchAchievements(0, awarded);
    Test_Check(awarded[0] == -1 && awarded[1] == -1, "a held medal is not new again");
}

/** Tells whether every byte of the profiles is as it was copied. */
static bool untouched(const void *before) {
    return memcmp(before, (const void *)g_localPlayerProfiles, sizeof g_localPlayerProfiles) == 0;
}

/** Matches and players that earn nothing, and leave every profile as it was. */
void Case_MedalRefusals(void) {
    unsigned char before[sizeof g_localPlayerProfiles];
    s32 awarded[2] = {7, 7};

    duel(0);
    g_playerCountedShots[1] = 75;
    memcpy(before, g_localPlayerProfiles, sizeof before);
    Frontend_AwardMatchAchievements(0, awarded);
    Test_Check(awarded[0] == -1 && awarded[1] == -1, "one player with 76 shots is no match");
    Test_Check(untouched(before), "and changes no profile");

    duel(0);
    g_gameSettings.laps = 0;
    g_gameSettings.players = 0;
    memcpy(before, g_localPlayerProfiles, sizeof before);
    Frontend_AwardMatchAchievements(0, awarded);
    Test_Check(awarded[0] == -1 && untouched(before), "a match with no limit gives no medal");

    static const s32 nobody[] = {-1, HUMANS, SLOTS, 2};
    for (size_t i = 0; i < sizeof nobody / sizeof nobody[0]; i++) {
        duel(0);
        memcpy(before, g_localPlayerProfiles, sizeof before);
        awarded[0] = awarded[1] = 7;
        Frontend_AwardMatchAchievements(nobody[i], awarded);
        Test_Check(awarded[0] == -1 && awarded[1] == -1 && untouched(before),
                   "a slot with no human of a profile earns nothing");
    }
    duel(0)->locked = 1;
    Fixture_Human(2, "CAL", 4); /* two humans stay, so the match still qualifies */
    memcpy(before, g_localPlayerProfiles, sizeof before);
    Frontend_AwardMatchAchievements(0, awarded);
    Test_Check(awarded[0] == -1 && untouched(before), "a bot earns nothing");
    Frontend_AwardMatchAchievements(0, nullptr);
}

/** A count of the player stats page. */
static int stat_of(int player, int stat) {
    int value = -1;
    Test_Check(G_BadgesStat(player, stat, &value) == MOTECH_OK, "the count reads");
    return value;
}

/** The first row takes the win and the arena, each up to its cap, and only a human in it. */
void Case_WinRecord(void) {
    for (int winner = 0; winner < HUMANS; winner++) {
        Fixture_Match(RESULTS_GOAL_DEATHMATCH, 0x5A);
        for (int slot = 0; slot < HUMANS; slot++) {
            Fixture_Human(slot, "P", slot == winner ? 9 : 2);
        }
        G_ResultsRecordMatch();
        for (int slot = 0; slot < HUMANS; slot++) {
            Test_Check(stat_of(slot, BADGES_STAT_WINS) == (slot == winner),
                       "only the first row wins");
            Test_Check(g_localPlayerProfiles[slot].plays[ARENA] == (slot == winner),
                       "and only it counts the arena");
        }
    }

    Fixture_Match(RESULTS_GOAL_DEATHMATCH, 0xA5);
    Fixture_Human(0, "ANA", 9);
    Fixture_Human(1, "BEN", 1);
    for (int match = 0; match < 8; match++) {
        G_ResultsRecordMatch();
    }
    Test_Check(stat_of(0, BADGES_STAT_WINS) == 8 && g_localPlayerProfiles[0].plays[ARENA] == 5,
               "an arena counts to five");

    Fixture_Match(RESULTS_GOAL_DEATHMATCH, 0x5A);
    Fixture_Human(0, "ANA", 9);
    Fixture_Human(1, "BEN", 1);
    g_localPlayerProfiles[0].kills = COUNT_CAP;
    G_ResultsRecordMatch();
    Test_Check(stat_of(0, BADGES_STAT_WINS) == COUNT_CAP, "the wins stop at their cap");

    /* A short match with a low frag limit counts a win and no arena. */
    Fixture_Match(RESULTS_GOAL_DEATHMATCH, 0xA5);
    Fixture_Human(0, "ANA", 9);
    Fixture_Human(1, "BEN", 1);
    g_gameSettings.laps = 9;
    g_gameSettings.players = 9;
    G_ResultsRecordMatch();
    Test_Check(stat_of(0, BADGES_STAT_WINS) == 1 && g_localPlayerProfiles[0].plays[ARENA] == 0,
               "no arena for a short match");
    g_selectedLevelId = (s32)sizeof g_localPlayerProfiles[0].plays;
    g_gameSettings.laps = 10;
    Profile before = g_localPlayerProfiles[0];
    G_ResultsRecordMatch();
    Test_Check(memcmp(before.plays, g_localPlayerProfiles[0].plays, sizeof before.plays) == 0,
               "a level past the arenas counts in none");
}
