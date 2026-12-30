/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Rosters and teams: one to four humans with bots filling the match, every number of bots at the match options,
 * the dealt team colors, the joining player path with random teams and characters, and the demo
 * seating. */
#include "support.h"

#include "FRONTEND/JOIN_PLAYER_NAMES.H"
#include "PORT/RUNNER_MATCH.H"
#include "motech/status.h"

enum { ROUNDS = 64 };

static void check_quickmatch(void) {
    for (int humans = 1; humans <= PLAYERS; ++humans) {
        for (uint64_t seed = 1; seed <= ROUNDS; ++seed) {
            Fixture_Poison(0xA5);
            Com_RngReseed(seed);
            CL_QuickMatchSetup setup = Fixture_Draw(seed, (int)(seed % 5));
            Fixture_Seat(humans, &setup);
            Fixture_CheckMatch(humans);
            for (int i = 0; i < humans; ++i) {
                Test_Check(g_gameSettings.playerSettings[i].character == setup.characters[i],
                           "humans take the first drawn characters");
            }
            for (int i = humans; i < PLAYERS; ++i) {
                const int slot = SEATS - 1 - (i - humans);
                Test_Check(g_gameSettings.playerSettings[slot].character == setup.characters[i],
                           "bots take the other drawn characters in order");
            }
        }
    }
}

static void seat_humans(int humans) {
    for (int i = 0; i < humans; ++i) {
        g_gameSettings.playerSettings[i].enabled = 1;
    }
}

/* The options keep the bots that character select left, and give one local player a bot at least. */
static void check_bot_range(void) {
    for (int humans = 1; humans <= PLAYERS; ++humans) {
        const int open = COM_SEAT_MAX - humans;
        const int least = humans == 1 ? 1 : 0;
        for (int dealt = 0; dealt <= open; ++dealt) {
            Fixture_Poison(0x5A);
            Com_RngReseed((uint64_t)humans);
            seat_humans(humans);
            g_currentResultMode.kind = 2;
            Join_RandomizeJoinRequestEntries(dealt, 2);
            Match_StateGet()->extra = (MatchKind){0}; /* the map page sets both before the options open */
            Match_StateGet()->category = 0;
            Test_Check(MatchOptions_Open() == MOTECH_OK, "the options screen opens");
            const MatchOptions *options = &Match_StateGet()->options;
            Test_Check(options->bots == (dealt < least ? least : dealt), "the bots dealt stay");
            MatchOptions_SeatBots();
            int bots = 0;
            for (int i = 0; i < COM_SEAT_MAX; ++i) {
                const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
                bots += seat->enabled == 1 && seat->locked;
                Test_Check(i >= humans || (seat->enabled == 1 && !seat->locked), "a human stays");
            }
            Test_Check(bots == options->bots, "and all of them are seated");
        }
    }
}

static void check_team_colors(void) {
    Fixture_Poison(0xA5);
    Com_RngReseed(11);
    Join_RandomizeJoinRequestEntries(REQUESTS, 2);
    for (int row = 0; row < REQUESTS; ++row) {
        Test_Check(g_joinRequestEntries[row].word8 == 4, "a dealt bot has no color yet");
        g_joinRequestEntries[row].word8 = row % 5;
    }
    Join_SeatJoinRequests();
    for (int row = 0; row < REQUESTS; ++row) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[Runner_JoinSlot(row)];
        Test_Check(seat->rank == row % 5, "a bot is seated in its team color");
    }
}

/* Kind 20 draws a random character and team 3 a random team. A team above 3 is clamped to the last.
 */
static void check_joining_players(void) {
    for (uint64_t seed = 1; seed <= ROUNDS; ++seed) {
        Fixture_Poison(0x5A);
        Com_RngReseed(seed);
        int uniques[2] = {0, 0};
        for (int i = 0; i < COM_SEAT_MAX; ++i) {
            u8 request[3] = {20, 3, (u8)(i % 4)};
            const int slot = Random_AddStageOpponent(request);
            Test_Check(slot == (i < SEATS ? SEATS - 1 - i : i) && slot == Runner_JoinSlot(i),
                       "players fill the cartridge's slots from the last down, then the new ones up");
            const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[slot];
            Test_Check(seat->team < TIERS && seat->variant == seat->team, "a dealt team");
            Test_Check(seat->rank == i % 4, "the requested color");
            Test_Check(seat->character >= 0 && seat->character <= 10, "a random character");
            uniques[0] += seat->character == 0;
            uniques[1] += seat->character == 5;
            Test_Check(
                strcmp((const char *)seat->name,
                       g_rewardItemTiers[seat->team * COLUMNS + Key_FindKeyIndex(seat->character)]
                           .text[0]) == 0,
                "the name of the team and character");
        }
        Test_Check(uniques[0] <= 1 && uniques[1] <= 1, "characters 0 and 5 appear once");
        u8 extra[3] = {20, 3, 0};
        Test_Check(Random_AddStageOpponent(extra) == -1, "a full table seats nobody");
    }

    static const u8 bad_teams[] = {4, 5, 127, 255};
    for (size_t i = 0; i < sizeof bad_teams; ++i) {
        Fixture_Poison(0xA5);
        Com_RngReseed(1);
        u8 request[3] = {4, bad_teams[i], 0};
        const int slot = Random_AddStageOpponent(request);
        Test_Check(g_gameSettings.playerSettings[slot].team == TIERS - 1, "a team is clamped");
    }
}

/* The shipped name table holds 50 rows: it lacks row 50, team 2 of character 18, which the seating
 * would read past its end (RANDOM_SETUPRANDOMTEAMS.c). Every other row is checked against the
 * reward tier names and row 50 is left unread. */
static void check_name_table(void) {
    for (int row = 0; row < TIERS * COLUMNS - 1; ++row) {
        Test_Check(strcmp((const char *)joinTeamName(row), g_rewardItemTiers[row].text[0]) == 0,
                   "the join name table agrees with the tier table");
    }
    Test_Check(Key_FindKeyIndex(18) == COLUMNS - 1, "character 18 is the last column");
}

static void check_demo(void) {
    u32 counts = 0;
    for (uint64_t seed = 1; seed <= ROUNDS; ++seed) {
        Fixture_Poison(0xA5);
        Com_RngReseed(seed);
        Random_SetupRandomTeams();
        u32 characters = 0;
        int seated = 0, watched = 0;
        for (int i = 0; i < SEATS; ++i) {
            const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
            if (seat->enabled != 1) {
                continue;
            }
            Test_Check(i >= PLAYERS && i == PLAYERS + seated, "the demo seats from slot 4 up");
            Test_Check((characters & (1u << (u32)seat->character)) == 0, "no character twice");
            characters |= 1u << (u32)seat->character;
            Test_Check(seat->team == TIERS - 1 && seat->variant < TIERS, "hard bots, any costume");
            Test_Check(seat->locked == 1, "every seat of the demo is a bot, though a person may sit in its slot in another match");
            watched += seat->watched;
            ++seated;
        }
        Test_Check(watched >= 1 && watched <= 4 && watched != 3, "the first ones have the views");
        Test_Check(seated >= 2 && seated <= PLAYERS, "two to four demo players");
        counts |= 1u << (u32)seated;
    }
    Test_Check(counts == ((1u << 2u) | (1u << 3u) | (1u << 4u)), "every demo size is drawn");
}

int main(void) {
    check_quickmatch();
    check_bot_range();
    check_team_colors();
    check_joining_players();
    check_name_table();
    check_demo();
    return 0;
}
