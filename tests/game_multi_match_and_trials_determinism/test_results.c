/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The real results table and match record on the real library: the order of the table in every
 * goal, its ties, the totals that accumulate, the wipe between matches and the reason a match
 * ended. */
#include <limits.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "../test_text.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/PLAYER_POOL_AND_INODE_CACHE_VIEWS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "TYPES.H"
#include "determinism.h"
#include "motech/status.h"
#include "ui/screens/results_screens.h"
#include "ui/screens/trials_screens.h"

extern void Player_InitializeProfiles(void);
extern void G_ResultsRecordMatch(void);
extern s32 Frontend_GetMatchEndReason(void);
extern s32 Player_CheckScoreLimit(CPlayerPool *pool);
extern int g_playerHitCounts[COM_SEAT_MAX];
extern int g_playerCountedShots[];

enum { SEATS = 8, HUMANS = 4, TOTAL_CAP = 99999 };

/** Seats a match of a goal: humans in the first slots, bots after them. */
static void seat_table(ResultsGoal goal, int players) {
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(g_playerHitCounts, 0, sizeof g_playerHitCounts);
    memset(g_playerCountedShots, 0, sizeof g_playerCountedShots[0] * SEATS);
    g_currentResultMode.kind = goal;
    for (int i = 0; i < players; i++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[i];
        record->enabled = 1;
        record->locked = i >= HUMANS;
        record->character = (s8)i;
        record->rank = (u8)(i % 2);
        record->team = (u8)(i % 3);
        Test_Text((char *)record->name, sizeof record->name, "bot%d", i);
        if (i < HUMANS) {
            /* A card player, whose totals accumulate. */
            Test_Text((char *)g_localPlayerProfiles[i].name, sizeof g_localPlayerProfiles[i].name,
                      "P%d", i);
            g_localPlayerProfiles[i].player = 0;
        }
        /* Pairs of one score, so every table has ties. */
        record->score = (s16)(10 - i / 2);
        record->resultScore = (s16)(i / 2);
        record->resultAlternate = (s16)(i % 4);
        g_playerCountedShots[i] = i * 40;
        g_playerHitCounts[i] = i * 10;
    }
}

/** Requires the rows of a table to show these slots, best first, each with the numbers of its slot.
 */
static void check_rows(const ResultsView *view, const int *slots, int seats, const char *what) {
    Test_Check(view->seats == seats, what);
    for (int i = 0; i < seats; i++) {
        const int slot = slots[i];
        const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[slot];
        char name[RESULTS_NAME_CAPACITY];
        Test_Text(name, sizeof name, slot < HUMANS ? "P%d" : "BOT%d", slot);
        const int objective = view->goal == RESULTS_GOAL_FLAGS      ? record->resultAlternate
                              : view->goal == RESULTS_GOAL_FRAG_TAG ? record->resultScore
                                                                    : 0;
        Test_Check(strcmp(view->seat[i].name, name) == 0 && view->seat[i].frags == record->score &&
                       view->seat[i].hit_percent == (slot == 0 ? 0 : 25) &&
                       view->seat[i].objective == objective,
                   what);
    }
}

/** Copies the table into poisoned memory and adds every byte of it. */
static void snapshot(Digest *digest, ResultsView *view) {
    Poison_Buffer(view, sizeof *view);
    Poison_Stack();
    G_ResultsSnapshot(view);
    Digest_Add(digest, view, sizeof *view);
}

void Scenario_Scoreboard(Digest *digest) {
    static ResultsView view;
    static const int players[] = {0, 1, 2, SEATS};

    Player_InitializeProfiles();
    for (int goal = 0; goal < RESULTS_GOAL_COUNT; goal++) {
        for (size_t p = 0; p < sizeof players / sizeof players[0]; p++) {
            seat_table((ResultsGoal)goal, players[p]);
            g_gameSettings.counters.scores[0] = g_gameSettings.counters.counts[0] = 7;
            g_gameSettings.counters.scores[1] = g_gameSettings.counters.counts[1] = 7;
            snapshot(digest, &view);
            Test_Check(view.seats == players[p], "the table holds every seated player");
        }
    }
    /* Deathmatch: the score orders, ties keep their slots. */
    seat_table(RESULTS_GOAL_DEATHMATCH, SEATS);
    snapshot(digest, &view);
    check_rows(&view, (const int[]){0, 1, 2, 3, 4, 5, 6, 7}, SEATS,
               "deathmatch ties stand in slot order");
    /* Frag Tag on time: the tags order, then the score. */
    seat_table(RESULTS_GOAL_FRAG_TAG, SEATS);
    snapshot(digest, &view);
    check_rows(&view, (const int[]){6, 7, 4, 5, 2, 3, 0, 1}, SEATS, "frag tag ranks by tags");
    /* Teams: the better team first, its players by score. */
    seat_table(RESULTS_GOAL_TEAM_FRAGS, SEATS);
    g_gameSettings.counters.scores[0] = INT_MAX - 1;
    g_gameSettings.counters.scores[1] = INT_MAX;
    snapshot(digest, &view);
    check_rows(&view, (const int[]){1, 3, 5, 7, 0, 2, 4, 6}, SEATS,
               "the team with one more point stands first");
    seat_table(RESULTS_GOAL_FLAGS, SEATS);
    g_gameSettings.counters.counts[0] = 2;
    g_gameSettings.counters.counts[1] = 1;
    snapshot(digest, &view);
    check_rows(&view, (const int[]){2, 6, 0, 4, 3, 7, 1, 5}, SEATS,
               "captures order the teams, then the players");

    /* A recorded match adds to the totals, caps them and gives the win to the first row. */
    Player_InitializeProfiles();
    seat_table(RESULTS_GOAL_DEATHMATCH, SEATS);
    g_gameSettings.playerSettings[0].unknown02 = 3;
    for (int match = 1; match <= 3; match++) {
        Poison_Stack();
        G_ResultsRecordMatch();
        int kills = 0, deaths = 0, wins = 0;
        Test_Check(G_BadgesStat(0, BADGES_STAT_KILLS, &kills) == MOTECH_OK && kills == 10 * match &&
                       G_BadgesStat(0, BADGES_STAT_DEATHS, &deaths) == MOTECH_OK &&
                       deaths == 3 * match &&
                       G_BadgesStat(0, BADGES_STAT_WINS, &wins) == MOTECH_OK && wins == match,
                   "kills, deaths and wins accumulate across matches");
        snapshot(digest, &view);
        DIGEST_ADD(digest, g_localPlayerProfiles);
    }
    /* A match of no player records nothing, and the totals outlive the wipe of the match. */
    static Profile kept[HUMANS];
    memcpy(kept, g_localPlayerProfiles, sizeof kept);
    seat_table(RESULTS_GOAL_DEATHMATCH, 0);
    G_ResultsRecordMatch();
    Test_Check(memcmp((const u8 *)kept, (const u8 *)g_localPlayerProfiles, sizeof kept) == 0,
               "an empty match leaves the profiles alone");
    DIGEST_ADD(digest, g_localPlayerProfiles);

    static const int stats[] = {BADGES_STAT_KILLS, BADGES_STAT_DEATHS};
    for (size_t s = 0; s < sizeof stats / sizeof stats[0]; s++) {
        Player_InitializeProfiles();
        seat_table(RESULTS_GOAL_DEATHMATCH, 1);
        g_gameSettings.playerSettings[0].score = INT16_MAX;
        g_gameSettings.playerSettings[0].unknown02 = INT16_MAX;
        for (int match = 0; match < 5; match++) {
            G_ResultsRecordMatch();
        }
        int total = 0;
        Test_Check(G_BadgesStat(0, stats[s], &total) == MOTECH_OK && total == TOTAL_CAP,
                   "a total stops at its cap");
        DIGEST_ADD(digest, g_localPlayerProfiles);
    }
}

/**
 * Frontend_GetMatchEndReason hands the frag limit check the session where it takes the player pool,
 * so it reads the pool of the match only when the two happen to start at one address. This pins
 * where it reads, not where it should.
 */
void Scenario_EndReason(Digest *digest) {
    static SharedPlayer player;
    static Shared_PlayerSettingsRecord record;
    CPlayerPool *pool = &g_gameSession.menu[0];

    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_currentResultMode.kind = RESULTS_GOAL_DEATHMATCH;
    g_gameSettings.counters.mode = 5;
    record.enabled = 1;
    record.score = 5;
    player.record = &record;
    pool->m_Players = &player;
    pool->m_ActiveList.head = &player;
    pool->m_ActiveList.count = 1;
    Test_Check(Player_CheckScoreLimit(pool) == 1,
               "the pool of the match holds a player at the frag limit");
    const s32 from_pool = Frontend_GetMatchEndReason();

    ((CPlayerPool *)&g_gameSession)->m_ActiveList.head = &player;
    const s32 from_session = Frontend_GetMatchEndReason();
    Test_Check(from_session == MATCH_END_SCORE_LIMIT,
               "the reason is read from the list at the start of the session");
    (void)printf("end_reason: pool at session offset %zu, reason %d with the winner in the pool, "
                 "%d with the winner at "
                 "offset 0 (score limit is %d)\n",
                 offsetof(GameSession, menu), (int)from_pool, (int)from_session,
                 (int)MATCH_END_SCORE_LIMIT);
    DIGEST_ADD(digest, from_pool);
    DIGEST_ADD(digest, from_session);
}
