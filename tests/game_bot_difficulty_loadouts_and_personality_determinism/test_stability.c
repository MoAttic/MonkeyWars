/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Many matches in one process: seat, wipe and seat again with a changing number of humans,
 * reshuffle from the pause menu, and change the bot count on the options screen. No seat, request,
 * color or weapon of an earlier match may remain. */
#include "support.h"

#include "motech/status.h"

enum { MATCHES = 128, ALL_TEAMS = 0x7 };

/* Leaves in every seat what a finished match could: all taken, locked, colored and armed. */
static void dirty_seats(void) {
    for (int i = 0; i < SEATS; ++i) {
        Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        seat->enabled = 1;
        seat->locked = 1;
        seat->rank = 1;
        seat->team = 255;
        memset(seat->weapons, 1, sizeof seat->weapons);
        memset(seat->loadout, 7, sizeof seat->loadout);
    }
}

static void check_wipe(void) {
    G_MenuTitleEnter();
    for (int i = 0; i < SEATS; ++i) {
        Test_Check(g_gameSettings.playerSettings[i].enabled == 0 &&
                       g_gameSettings.playerSettings[i].locked == 0,
                   "the main menu frees every seat");
    }
}

static void check_rematches(void) {
    Fixture_Poison(0xA5);
    Com_RngReseed(3);
    u32 tiers = 0;
    for (int match = 0; match < MATCHES; ++match) {
        const int humans = match * 3 % (PLAYERS + 1);
        if (match % 2 == 0) {
            check_wipe();
        } else {
            dirty_seats();
        }
        CL_QuickMatchSetup setup = Fixture_Draw((uint64_t)match, match % 5);
        Fixture_Seat(humans, &setup);
        Fixture_CheckMatch(humans);
        for (int i = SEATS - (PLAYERS - humans); i < SEATS; ++i) {
            tiers |= 1u << g_gameSettings.playerSettings[i].team;
        }
    }
    Test_Check(tiers == ALL_TEAMS, "the matches deal every tier");
}

static void check_shuffles(void) {
    for (int humans = 0; humans <= PLAYERS; ++humans) {
        Fixture_Poison(0x5A);
        Com_RngReseed((uint64_t)humans);
        CL_QuickMatchSetup first;
        Test_Check(CL_QuickMatch_Roll(&first, Fixture_ArenaCount), "a Quickmatch is drawn");
        CL_QuickMatch_NoteFighters(humans, PLAYERS - humans);
        for (int match = 0; match < MATCHES / PLAYERS; ++match) {
            dirty_seats();
            Test_Check(Frontend_ShuffleQuickmatch(), "the match reshuffles");
            Fixture_CheckMatch(humans);
        }
    }
}

/* After the results the next match has as many humans and bots. */
static void check_next_matches(void) {
    for (int humans = 0; humans <= PLAYERS; ++humans) {
        Fixture_Poison(0x5A);
        Com_RngReseed((uint64_t)humans);
        CL_QuickMatchSetup setup = Fixture_Draw((uint64_t)humans, 2);
        Fixture_Seat(humans, &setup);
        dirty_seats();
        Frontend_StartNextQuickmatch();
        Fixture_CheckMatch(humans);
    }
}

static int locked_seats(void) {
    int bots = 0;
    for (int i = 0; i < COM_SEAT_MAX; ++i) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        bots += seat->enabled == 1 && seat->locked;
    }
    return bots;
}

static void check_options_rematches(void) {
    Fixture_Poison(0xA5);
    Com_RngReseed(9);
    g_gameSettings.playerSettings[0].enabled = 1;
    g_gameSettings.playerSettings[1].enabled = 1;
    g_currentResultMode.kind = 3;
    /* the mode page sets it before the options open */
    Match_StateGet()->mode = (MatchMode){.type = 3, .title = "mode_blood_lust", .goal = "mode_team_blood_lust", .model = 1, .sides = true};
    Test_Check(MatchOptions_Open() == MOTECH_OK, "the options screen opens");
    const MatchOptions *options = &Match_StateGet()->options;
    for (int match = 0; match < MATCHES; ++match) {
        /* another set of bots from character select, then the options again */
        Join_ResetJoinRequestEntries();
        Join_RandomizeJoinRequestEntries(match % (COM_SEAT_MAX - 1), match % 5);
        Test_Check(MatchOptions_Open() == MOTECH_OK && options->bots == match % (COM_SEAT_MAX - 1), "the options keep the bots");
        MatchOptions_SeatBots();
        Test_Check(locked_seats() == options->bots, "no bot of an earlier match stays seated");
        for (int i = 2; i < COM_SEAT_MAX; ++i) {
            const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
            Test_Check(seat->locked || seat->enabled != 1, "an unused seat is free");
        }
    }
}

int main(void) {
    check_rematches();
    check_shuffles();
    check_next_matches();
    check_options_rematches();
    return 0;
}
