/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Random join rewards spend the budget of their level and seat count. The real functions run over the real tables, so a
 * sanitizer build reports a read past a row of the budget table. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "FRONTEND/JOIN_GETJOINREQUESTRANK.H"
#include "FRONTEND/JOIN_RANDOMIZEJOINREQUESTENTRIES.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "test_check.h"

#include <string.h>

/* The display lists beside the shipped constants point at this light. Nothing here draws them. */
Shared_ParticleLighting g_playerModelLighting[1];

enum { LEVELS = 5, SEATS = 3, TIER_ROWS = 17, ROUNDS = 64, STUCK_DRAWS = 10001 };

extern void Join_ResetJoinRequestEntries(void);
extern s32 Join_GetJoinRankThreshold(s32 column, s32 row);

_Static_assert(sizeof g_rewardScoreBudgets == sizeof(s32[LEVELS][5]), "five levels of five budgets");

struct PlayerJoinRequestEntry g_joinRequestEntries[JOIN_REQUESTS];
Shared_Game g_gameSettings;

static const s32 budgets[LEVELS][5] = {
    {5, 10, 15, 20, 25}, {5, 15, 20, 30, 35}, {10, 20, 30, 40, 50}, {10, 30, 45, 60, 75}, {20, 40, 60, 80, 100},
};

static u32 random_state = 1;
static int draws;

s32 Graphu64_NextRandom(void)
{
    ++draws;
    random_state = random_state * 1103515245u + 12345u;
    return (s32)(random_state / 65536u % 32768u);
}

static void check_table(void)
{
    for (s32 level = 0; level < LEVELS; ++level) {
        Test_Check(Join_GetJoinRankThreshold(0, level) == 0, "no seat has no threshold");
        for (s32 seats = 1; seats <= 5; ++seats) {
            Test_Check(g_rewardScoreBudgets[level][seats - 1] == budgets[level][seats - 1],
                       "every budget has its original value");
            Test_Check(Join_GetJoinRankThreshold(seats, level) == budgets[level][seats - 1],
                       "a threshold is the budget of its level and seat count");
        }
    }
}

static void check_seat(s32 seat)
{
    const struct PlayerJoinRequestEntry *entry = &g_joinRequestEntries[seat];

    Test_Check(entry->variant >= 0 && entry->variant <= 2, "a seat has one tier");
    Test_Check(entry->variantC >= 0 && entry->variantC <= 2, "and one skin, whatever the tier is");
    Test_Check(entry->word8 == 4, "a seat has the random mode");
    const s32 row = Join_FindJoinModelIndex(entry->variant, entry->id);
    const RewardTierRow *reward = &g_rewardItemTiers[entry->variant * TIER_ROWS + row];
    Test_Check(entry->id >= 0 && reward->id == entry->id, "a seat has a character of its tier");
    Test_Check(strcmp(entry->name, g_rewardItemTiers[entry->variantC * TIER_ROWS + row].text[0]) == 0,
               "a seat has the name of its character in that skin");
}

/* The first level whose budget covers the score, which is the rank the join screen shows. */
static s32 rank_of(s32 score, s32 seats)
{
    for (s32 level = 0; level < LEVELS; ++level) {
        if (budgets[level][seats - 1] >= score) {
            return level;
        }
    }
    return LEVELS - 1;
}

static void check_rewards(s32 level, s32 seats)
{
    const s32 budget = budgets[level][seats - 1];
    /* Three seats of ten leave five of the 45 points, which no seat can spend. */
    const bool can_stick = budget == 45;

    Join_ResetJoinRequestEntries();
    draws = 0;
    Join_RandomizeJoinRequestEntries(seats, level);
    const s32 score = Join_ScoreJoinRequestEntries();
    Test_Check(score == budget || (can_stick && score == 40), "the rewards spend the budget of the level");
    Test_Check(can_stick || draws < STUCK_DRAWS, "the draw ends when the budget is spent");
    Test_Check(Join_CountUsedSlots() == seats, "every asked seat is filled");
    Test_Check(Join_GetJoinRequestRank() == rank_of(score, seats), "the rank follows from the score");
    for (s32 seat = 0; seat < SEATS; ++seat) {
        if (seat < seats) {
            check_seat(seat);
        } else {
            Test_Check(g_joinRequestEntries[seat].id == -1, "a seat past the count stays empty");
        }
    }
}

/* More bots than the table has columns: the last column counts again for each five of them. */
static void check_many(s32 level, s32 seats)
{
    const s32 budget = (seats - 1) / 5 * budgets[level][4] + budgets[level][(seats - 1) % 5];

    Test_Check(Join_Budget(level, seats) == budget, "the budget of many bots");
    Join_ResetJoinRequestEntries();
    draws = 0;
    Join_RandomizeJoinRequestEntries(seats, level);
    Test_Check(Join_CountUsedSlots() == seats, "every asked seat is filled");
    Test_Check(Join_ScoreJoinRequestEntries() <= budget && Join_GetJoinRequestRank() <= level, "inside the budget of the level");
    for (s32 seat = 0; seat < seats; ++seat) {
        check_seat(seat);
    }
}

/* An even deal: every three bots in a row hold each tier once. */
static void check_spread(s32 seats)
{
    Join_ResetJoinRequestEntries();
    Join_SpreadJoinRequestEntries(seats);
    Test_Check(Join_CountUsedSlots() == seats, "every asked seat is filled");
    for (s32 first = 0; first + 3 <= seats; first += 3) {
        u32 tiers = 0;
        for (s32 seat = first; seat < first + 3; ++seat) {
            tiers |= 1u << (u32)g_joinRequestEntries[seat].variant;
        }
        Test_Check(tiers == 7u, "each tier once");
    }
}

int main(void)
{
    for (s32 seats = 1; seats <= JOIN_REQUESTS; ++seats) {
        for (int round = 0; round < ROUNDS; ++round) {
            for (s32 level = 0; level < LEVELS; ++level) {
                check_many(level, seats);
            }
            check_spread(seats);
        }
    }
    draws = 0;
    check_table();

    Join_ResetJoinRequestEntries();
    Join_RandomizeJoinRequestEntries(0, 0);
    Test_Check(draws == 0 && Join_CountUsedSlots() == 0, "no seat draws no reward");
    Test_Check(Join_GetJoinRequestRank() == 0, "no seat has the lowest rank");

    /* A seat count or a level one step past either end of the table deals nothing. */
    static const s32 outside[][2] = {{-1, 0}, {JOIN_REQUESTS + 1, 0}, {1, -1}, {1, LEVELS}};
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; ++i) {
        Join_RandomizeJoinRequestEntries(outside[i][0], outside[i][1]);
        Test_Check(draws == 0 && Join_CountUsedSlots() == 0, "a request outside the table draws no reward");
    }

    for (s32 level = 0; level < LEVELS; ++level) {
        for (s32 seats = 1; seats <= SEATS; ++seats) {
            for (int round = 0; round < ROUNDS; ++round) {
                check_rewards(level, seats);
            }
        }
    }
    return 0;
}
