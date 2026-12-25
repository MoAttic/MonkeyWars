/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The order of the results table: ties of every width, zero and extreme scores, bots among humans,
 * the ranking each end of a match picks and the order of teams. */
#include <stdint.h>

#include "results_fixture.h"

/** Seats four humans and four bots in slot order, all of one score. */
static void eight(int frags) {
    Fixture_Human(0, "ANA", frags);
    Fixture_Human(1, "BEN", frags);
    Fixture_Human(2, "CAL", frags);
    Fixture_Human(3, "DEE", frags);
    Fixture_Bot(4, "EVE", frags);
    Fixture_Bot(5, "FOX", frags);
    Fixture_Bot(6, "GUS", frags);
    Fixture_Bot(7, "HAL", frags);
}

/** Players of one score keep their slots, also with no kill at all, and the extremes of a stored
 * score do not wrap. */
void Case_SoloOrder(void) {
    static const char *const by_slot[] = {"ANA", "BEN", "CAL", "DEE",  "EVE",
                                          "FOX", "GUS", "HAL", nullptr};
    static const int scores[] = {0, 7, -3, INT16_MAX, INT16_MIN};
    for (size_t i = 0; i < sizeof scores / sizeof scores[0]; i++) {
        Fixture_Match(RESULTS_GOAL_DEATHMATCH, 0xA5);
        eight(scores[i]);
        Fixture_Order(by_slot);
    }

    for (int width = 2; width <= 4; width++) {
        static const char *const names[] = {"ANA", "BEN", "CAL", "DEE"};
        const char *expected[HUMANS + 2] = {"ACE"};
        Fixture_Match(RESULTS_GOAL_DEATHMATCH, 0x5A);
        for (int slot = 0; slot < width; slot++) {
            Fixture_Human(slot, names[slot], 5);
            expected[slot + 1] = names[slot];
        }
        Fixture_Bot(7, "ACE", 6);
        Fixture_Order(expected);
    }

    Fixture_Match(RESULTS_GOAL_DEATHMATCH, 0xA5);
    Fixture_Human(0, "LOW", INT16_MIN);
    Fixture_Human(1, "ZERO", 0);
    Fixture_Bot(4, "HIGH", INT16_MAX);
    Fixture_Bot(5, "BELOW", -1);
    Fixture_Order((const char *const[]){"HIGH", "ZERO", "BELOW", "LOW", nullptr});
    ResultsView view;
    G_ResultsSnapshot(&view);
    Test_Check(view.seat[0].frags == INT16_MAX && view.seat[3].frags == INT16_MIN,
               "the extremes show as stored");

    /* Deaths are the sum of two stored halves and do not wrap, and no shot gives no hit rate. */
    Fixture_Match(RESULTS_GOAL_DEATHMATCH, 0x5A);
    Shared_PlayerSettingsRecord *record = Fixture_Human(0, "ANA", 0);
    record->unknown02 = INT16_MAX;
    record->total = INT16_MAX;
    g_playerCountedShots[0] = 0;
    g_playerHitCounts[0] = 9;
    G_ResultsSnapshot(&view);
    Test_Check(view.seat[0].deaths == 2 * INT16_MAX && view.seat[0].hit_percent == 0,
               "deaths add up and no shot is 0 percent");
}

/** Tags or captured flags rank before frags when they ended the match or the clock did, and frags
 * break their ties. */
void Case_ObjectiveOrder(void) {
    Fixture_Match(RESULTS_GOAL_FRAG_TAG, 0xA5);
    Fixture_Human(0, "ANA", 9)->resultScore = 2;
    Fixture_Human(1, "BEN", 1)->resultScore = 4;
    Fixture_Bot(6, "CUB", 3)->resultScore = 2;
    Fixture_Bot(7, "DOT", 9)->resultScore = 2;
    static const char *const by_tags[] = {"BEN", "ANA", "DOT", "CUB", nullptr};
    static const char *const by_frags[] = {"ANA", "DOT", "CUB", "BEN", nullptr};
    Fixture_Order(by_tags);
    g_log.reason = MATCH_END_TAG_LIMIT;
    Fixture_Order(by_tags);
    g_log.reason = MATCH_END_SCORE_LIMIT;
    Fixture_Order(by_frags);

    /* Deathmatch ranks by frags whatever the tag and flag fields hold. */
    g_currentResultMode.kind = RESULTS_GOAL_DEATHMATCH;
    g_log.reason = MATCH_END_TIME_UP;
    Fixture_Order(by_frags);
    ResultsView view;
    G_ResultsSnapshot(&view);
    Test_Check(view.seat[0].objective == 0 && view.seat[3].objective == 0,
               "a deathmatch shows no tags");

    Fixture_Match(RESULTS_GOAL_FRAG_TAG, 0x5A);
    Fixture_Human(0, "LOW", 0)->resultScore = INT16_MIN;
    Fixture_Human(1, "HIGH", 0)->resultScore = INT16_MAX;
    Fixture_Order((const char *const[]){"HIGH", "LOW", nullptr});
}

/** Teams stand by total, a total may be negative or large, and teams of one total stay in slot
 * order. */
void Case_TeamOrder(void) {
    static const ResultsGoal goals[] = {RESULTS_GOAL_TEAM_FRAGS, RESULTS_GOAL_FLAGS};
    for (size_t g = 0; g < sizeof goals / sizeof goals[0]; g++) {
        Fixture_Match(goals[g], 0xA5);
        Fixture_Human(0, "ANA", 1)->rank = 0;
        Fixture_Human(1, "BEN", 8)->rank = 1;
        Fixture_Human(2, "CAL", 2)->rank = 2;
        Fixture_Human(3, "DEE", 9)->rank = 3;
        Fixture_Bot(4, "EVE", 5)->rank = 0;
        Fixture_Bot(5, "FOX", 4)->rank = 1;
        s32 *totals = goals[g] == RESULTS_GOAL_FLAGS ? g_gameSettings.counters.counts
                                                     : g_gameSettings.counters.scores;
        /* Far apart, and still within what a subtraction of two totals holds. */
        totals[0] = -1000000000;
        totals[1] = 1000000000;
        totals[2] = -3;
        totals[3] = 0;
        Fixture_Order((const char *const[]){"BEN", "FOX", "DEE", "CAL", "EVE", "ANA", nullptr});

        /* Every team at one total: slot order, and only neighbours of one team change places. */
        for (int team = 0; team < RESULTS_TEAM_COUNT; team++) {
            totals[team] = 3;
        }
        Fixture_Order((const char *const[]){"ANA", "BEN", "CAL", "DEE", "EVE", "FOX", nullptr});
        g_gameSettings.playerSettings[1].rank = 0;
        Fixture_Order((const char *const[]){"BEN", "ANA", "CAL", "DEE", "EVE", "FOX", nullptr});
    }
}
