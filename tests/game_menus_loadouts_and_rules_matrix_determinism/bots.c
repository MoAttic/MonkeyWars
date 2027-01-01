/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file bots.c
 * @brief Bots from none to the most at every skill, the teams of stage opponents, and the match
 * start wipe with the next visit of the setup after it.
 */
#include <string.h>

#include "../test_menu_steps.h"
#include "PORT/RUNNER_MATCH.H"
#include "harness.h"
#include <math.h>


/** The skills bots are dealt at. */
enum { BOT_SKILLS = 5 };

/** Tells whether a seat takes one of the first bots that join beside the humans. */
static bool bot_joins(int seat, int humans, int bots) {
    for (int order = 0; bots > 0; order++) {
        const int slot = Runner_JoinSlot(order);
        if (slot == seat) {
            return slot >= humans;
        }
        bots -= slot >= humans;
    }
    return false;
}

/** Seats the bots of the options and checks each against the humans and the join requests. */
static void check_seated(int humans, int bots) {
    Test_Check(Harness_BotSeats() == bots && Join_CountUsedSlots() == bots,
               "the match seats the bots of the options");
    for (int i = 0; i < COM_SEAT_MAX; i++) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        const bool human = i < humans;
        const bool bot = bot_joins(i, humans, bots);
        Test_Check(seat->enabled == (human || bot),
                   "humans keep the first seats and bots join in their order");
        if (bot) {
            Test_Check(seat->locked == 1 && seat->slot == i && seat->character >= 0 &&
                           seat->rank == 4 && seat->team <= 2 &&
                           memchr(seat->name, '\0', sizeof seat->name) != nullptr &&
                           seat->name[0] != '\0',
                       "a bot has a character, a tier and a name");
        }
    }
}

static void check_bot_matrix(void) {
    const MatchOptions *options = &Match_StateGet()->options;
    for (int humans = 1; humans <= HUMANS_MAX; humans++) {
        const int most = COM_SEAT_MAX - humans;
        const int least = humans == 1;
        for (int bots = least; bots <= most; bots++) {
            for (int skill = 0; skill < BOT_SKILLS; skill++) {
                Harness_Fresh(POISON_A, 100u + (uint32_t)(humans * 40 + bots * 8 + skill));
                Harness_SeatHumans(humans);
                Harness_OpenOptions(MODES_KIND_BLOOD_LUST, MATCH_ENTRY_ARENA);
                Test_Check(options->bots == least, "one local player has a bot at least");
                Harness_ChooseBots(bots, skill);
                if (bots > 0) {
                    Test_Check(Join_ScoreJoinRequestEntries() <=
                                       Join_GetJoinRankThreshold(bots, skill) &&
                                   Join_GetJoinRequestRank() <= skill,
                               "the dealt bots stay inside the budget of the skill");
                }
                MatchOptions_SeatBots();
                check_seated(humans, bots);
                MatchOptions_SeatBots();
                check_seated(humans, bots);
            }
        }
    }
}

static void check_opponent_teams(void) {
    u8 request[4] = {1, 3, 2, 0};
    int teams[3] = {0};

    Harness_Fresh(POISON_A, 0);
    Harness_SeatHumans(2);
    Harness_CountingDraws();
    for (int i = 0; i < SEATS - 2; i++) {
        request[0] = (u8)(i + 1);
        const s32 seat = Random_AddStageOpponent(request);
        Test_Check(seat == SEATS - 1 - i, "opponents fill the free seats from the last");
        const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[seat];
        Test_Check(record->character == i && record->team < 3 && record->variant == record->team &&
                       record->rank == 2,
                   "an opponent takes the request");
        teams[record->team]++;
    }
    Test_Check(teams[0] == 2 && teams[1] == 2 && teams[2] == 2,
               "drawn teams come out even over an even stream");
    Test_Check(Harness_BotSeats() == SEATS - 2, "the seats of the cartridge are full");
    for (int seat = SEATS; seat < COM_SEAT_MAX; seat++) {
        Test_Check(Random_AddStageOpponent(request) == seat, "the seats past them fill upward");
    }
    Test_Check(Random_AddStageOpponent(request) == -1, "a full table takes no more");

    static const u8 asked[] = {0, 1, 2, 4, 255};
    static const u8 given[] = {0, 1, 2, 2, 2};
    for (size_t i = 0; i < sizeof asked; i++) {
        g_gameSettings.playerSettings[SEATS - 1].enabled = 0;
        request[0] = 1;
        request[1] = asked[i];
        Test_Check(Random_AddStageOpponent(request) == SEATS - 1 &&
                       g_gameSettings.playerSettings[SEATS - 1].team == given[i],
                   "a team outside the three is the last one");
    }
}

/** Accepts the start notice and ticks until the match starts. A press during the wipe does nothing.
 */
static void wipe_to_start(void) {
    const MwuiAction accept = {.kind = MWUI_ACT_ACTIVATE, .id = PAUSE_ROW_NOTICE_START};
    const MwuiAction back = {.kind = MWUI_ACT_BACK};
    const int starts = g_seen.starts;

    Test_Check(Harness_Match(MATCH_SCREEN_OPTIONS, MWUI_ACT_ACTIVATE, MATCH_ROW_START, 0) ==
                       MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_START,
               "START GAME opens the notice");
    Test_Check(G_PauseStartAction(&accept) == MOTECH_OK && menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_RUNS &&
                   g_seen.starts == starts,
               "the accept starts the wipe and not the match");
    for (int tick = 1; tick < SWEEP_STEPS(MENU_SWEEP_MATCH); tick++) {
        G_PauseStartTick(MENU_STEP);
        Test_Check(G_PauseStartAction(&accept) == MOTECH_OK &&
                       G_PauseStartAction(&back) == MOTECH_OK && menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_RUNS &&
                       g_seen.starts == starts && !G_PauseStartBlack(),
                   "the wipe runs for its time");
    }
    G_PauseStartTick(MENU_STEP);
    Test_Check(g_seen.starts == starts + 1 && menu_sweep_stage(MENU_COVER_MATCH) == MENU_SWEEP_IDLE && G_PauseStartBlack() &&
                   UI_ScreenTop(UI_LAYER_MENU) == MATCH_SCREEN_OPTIONS,
               "the match starts once behind a black screen");
    g_gameSession.mode = TRANSITION_MODE;
    G_PauseStartTick(MENU_STEP);
    Test_Check(!G_PauseStartBlack(), "the black screen ends with the menu");
    g_gameSession.mode = MENU_MODE;
}

/** Starts a Quickmatch from the page on top, which opens no notice, and ticks until the match starts. */
static void sweep_to_quickmatch(void) {
    const int starts = g_seen.starts, page = UI_ScreenTop(UI_LAYER_MENU);
    Test_Check(G_PauseStartQuickmatch() == MOTECH_OK && g_seen.starts == starts && UI_ScreenTop(UI_LAYER_MENU) == page,
               "a Quickmatch sweeps from the page that stands");
    for (int tick = 0; tick < SWEEP_STEPS(MENU_SWEEP_MATCH); tick++) {
        G_PauseStartTick(MENU_STEP);
    }
    Test_Check(g_seen.starts == starts + 1 && G_PauseStartBlack(), "and starts once behind a black screen");
    g_gameSession.mode = TRANSITION_MODE;
    G_PauseStartTick(MENU_STEP);
    g_gameSession.mode = MENU_MODE;
}

/** A second match set up after a full one carries the rules of the record and nothing of the bots
 * before. */
static void check_wipe_and_re_entry(void) {
    Harness_Fresh(POISON_A, 21);
    Harness_SeatHumans(1);
    Harness_OpenOptions(MODES_KIND_BLOOD_LUST, MATCH_ENTRY_ARENA);
    Harness_ChooseBots(3, 4);
    g_gameSettings.players = 25;
    wipe_to_start();
    check_seated(1, 3);
    Test_Check(!Menu_IsQuickmatchMatch() && Match_StateGet()->mode_count == 0,
               "the wipe releases the setup");

    for (int humans = 2; humans <= HUMANS_MAX; humans++) {
        g_seen.stack_depth = 0;
        Join_ResetJoinRequestEntries();
        Harness_SeatHumans(humans);
        Harness_OpenOptions(MODES_KIND_BLOOD_LUST, MATCH_ENTRY_ARENA);
        Test_Check(Match_StateGet()->options.bots == 0 &&
                       Match_StateGet()->options.limit[MATCH_LIMIT_FRAG] == 25,
                   "the next setup keeps the rules and deals no bot of the match before");
        wipe_to_start();
        check_seated(humans, 0);
    }

    static const int origins[] = {1, 0, 1};
    for (size_t i = 0; i < sizeof origins / sizeof origins[0]; i++) {
        g_seen.stack_depth = 0;
        Join_ResetJoinRequestEntries();
        Harness_SeatHumans(2);
        Harness_OpenOptions(MODES_KIND_BLOOD_LUST, MATCH_ENTRY_ARENA);
        if (origins[i]) {
            sweep_to_quickmatch();
        } else {
            wipe_to_start();
        }
        Test_Check(Menu_IsQuickmatchMatch() == origins[i], "each start takes its own origin");
    }
    Test_Check(Menu_ResolveMatchExitScreen(PAUSE_EXIT_MULTIPLAYER_SETUP) == PAUSE_EXIT_MAIN_MENU &&
                   !Menu_IsQuickmatchMatch() &&
                   Menu_ResolveMatchExitScreen(PAUSE_EXIT_MULTIPLAYER_SETUP) ==
                       PAUSE_EXIT_MULTIPLAYER_SETUP,
               "a Quickmatch leaves to the main menu once");
}

void Bots_Run(void) {
    check_bot_matrix();
    check_opponent_teams();
    check_wipe_and_re_entry();
}
