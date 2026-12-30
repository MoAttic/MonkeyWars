/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A profile earns one of twenty titles with its achievements. The test walks every number of achievements, so it reads
 * every title from the table the game ships, and a sanitizer build reports a table that is too short. */
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/PROFILE_RANK_TITLES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "test_check.h"

#include <string.h>

enum { SEATS = IN_PLAYERS, ACHIEVEMENTS = 50, FLAG_BITS = 80 };

_Static_assert(sizeof g_profileRankTitles == 20 * sizeof(char *), "the title table has twenty entries");

struct Profile g_localPlayerProfiles[SEATS];

char *Match_UpdateRankText(s32 index);

/** A rank title of the game and the fewest achievements that earn it. */
typedef struct {
    const char *title;
    int achievements;
} RankStep;

static const RankStep steps[PROFILE_RANK_COUNT] = {
    {"NOVICE", 0},    {"NEWCOMER", 2}, {"GRUNT", 4},     {"SCOUT", 6},      {"BRAVE", 8},
    {"TRACKER", 10},  {"HUNTER", 12},  {"WARRIOR", 14},  {"DARKLING", 16},  {"SEEKER", 18},
    {"ASSASSIN", 20}, {"BANE", 22},    {"WARLORD", 25},  {"DEATHWIND", 28}, {"CONQUEROR", 31},
    {"MASTER", 34},   {"TYRANT", 37},  {"WARSLAVE", 40}, {"GODHAND", 45},   {"CHIEFTAIN", 50},
};

static void set_flag(struct Profile *profile, unsigned bit)
{
    profile->achievementFlags[bit / 8U] |= (u8)(1U << (bit % 8U));
}

static void check_table(void)
{
    for (int rank = 0; rank < PROFILE_RANK_COUNT; ++rank) {
        Test_Check(strcmp(g_profileRankTitles[rank], steps[rank].title) == 0, "every entry has its original title");
    }
}

/* Gives each seat every number of achievements in turn and compares the title and the stored rank. */
static void check_ranks(void)
{
    for (int seat = 0; seat < SEATS; ++seat) {
        int rank = 0;

        memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
        for (int count = 0; count <= ACHIEVEMENTS; ++count) {
            if (count > 0) {
                set_flag(&g_localPlayerProfiles[seat], (unsigned)(ACHIEVEMENTS - count));
            }
            if (rank + 1 < PROFILE_RANK_COUNT && count == steps[rank + 1].achievements) {
                ++rank;
            }
            Test_Check(strcmp(Match_UpdateRankText(seat), steps[rank].title) == 0, "the count earns its title");
            Test_Check(g_localPlayerProfiles[seat].rank == rank, "the profile keeps the rank of its title");
        }
        Test_Check(rank == PROFILE_RANK_COUNT - 1, "every rank was reached");
        for (int other = 0; other < SEATS; ++other) {
            Test_Check(other == seat || g_localPlayerProfiles[other].rank == 0, "the other seats keep their rank");
        }
    }
}

static void check_edges(void)
{
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    for (unsigned bit = ACHIEVEMENTS; bit < FLAG_BITS; ++bit) {
        set_flag(&g_localPlayerProfiles[0], bit);
    }
    Test_Check(strcmp(Match_UpdateRankText(0), "NOVICE") == 0, "a flag past the fiftieth earns nothing");
    Test_Check(strcmp(Match_UpdateRankText(SEATS), "NOVICE") == 0, "a seat without a profile has the first title");
    Test_Check(strcmp(Match_UpdateRankText(-1), "NOVICE") == 0 && strcmp(Match_UpdateRankText(INT32_MIN), "NOVICE") == 0 &&
                   strcmp(Match_UpdateRankText(INT32_MAX), "NOVICE") == 0,
               "a hostile seat has the first title");
    Test_Check(g_localPlayerProfiles[0].rank == 0, "and changes no profile");
}

int main(void)
{
    check_table();
    check_ranks();
    check_edges();
    puts("rank_titles: ok");
    return 0;
}
