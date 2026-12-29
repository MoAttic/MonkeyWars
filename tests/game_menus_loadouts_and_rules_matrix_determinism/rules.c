/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file rules.c
 * @brief The match rules matrix: every match type with every limit, the wrap at both ends of a
 * limit, kill friend, refused rows and the rules that stay for the next visit of the options.
 */
#include <string.h>

#include "harness.h"

/** The match types of the result mode, and the arena category that sets each. */
enum { TYPE_FLAG, TYPE_TAG, TYPE_BLOOD, TYPE_TEAM_BLOOD, TYPES };
static const int k_category_of_type[TYPES] = {3, 2, 0, 1};

static s8 *setting_of(int limit) {
    s8 *const settings[MATCH_LIMIT_COUNT] = {&g_gameSettings.players, &g_gameSettings.laps,
                                             &g_gameSettings.trialScore,
                                             &g_gameSettings.trialOther};
    return settings[limit];
}

static int turn(int row, int delta) {
    return Harness_Match(MATCH_SCREEN_OPTIONS, MWUI_ACT_ADJUST, row, delta);
}

/** A limit of a match type wraps between none and the most, steps by one, and leaves every other
 * limit alone. */
static void check_limit(int limit, bool used) {
    const MatchOptions *options = &Match_StateGet()->options;
    s8 before[MATCH_LIMIT_COUNT];
    for (int i = 0; i < MATCH_LIMIT_COUNT; i++) {
        before[i] = *setting_of(i);
    }
    Test_Check(options->limit_off[limit] == !used,
               "the options show which limits the match type uses");
    if (!used) {
        Test_Check(turn(MATCH_ROW_LIMIT + limit, 1) == MOTECH_ERR_INVALID &&
                       turn(MATCH_ROW_LIMIT + limit, -1) == MOTECH_ERR_INVALID &&
                       *setting_of(limit) == before[limit],
                   "a limit the match type does not use is refused");
        return;
    }
    static const struct {
        int from, delta, to;
    } steps[] = {{0, -1, MATCH_LIMIT_MAX},
                 {MATCH_LIMIT_MAX, 1, 0},
                 {0, 1, 1},
                 {MATCH_LIMIT_MAX - 1, 1, MATCH_LIMIT_MAX},
                 {1, -1, 0},
                 {50, 0, 51},
                 {50, INT32_MIN, 49},
                 {50, INT32_MAX, 51}};
    for (size_t i = 0; i < sizeof steps / sizeof steps[0]; i++) {
        *setting_of(limit) = (s8)steps[i].from;
        Test_Check(turn(MATCH_ROW_LIMIT + limit, steps[i].delta) == MOTECH_OK &&
                       *setting_of(limit) == steps[i].to && options->limit[limit] == steps[i].to,
                   "a limit turns by one inside its bounds");
    }
    for (int i = 0; i < MATCH_LIMIT_COUNT; i++) {
        Test_Check(i == limit || *setting_of(i) == before[i], "a limit turns alone");
    }
}

static void check_type(int type, int humans) {
    const MatchOptions *options = &Match_StateGet()->options;
    Harness_Fresh(POISON_A, 7);
    Harness_SeatHumans(humans);
    Harness_OpenOptions(k_category_of_type[type], 1);
    Test_Check(g_currentResultMode.kind == type, "the arena category sets the match type");

    check_limit(MATCH_LIMIT_FRAG, type == TYPE_BLOOD || type == TYPE_TEAM_BLOOD);
    check_limit(MATCH_LIMIT_TIME, true);
    check_limit(MATCH_LIMIT_TAG, type == TYPE_TAG);
    check_limit(MATCH_LIMIT_FLAG, type == TYPE_FLAG);

    const bool sides = type == TYPE_TEAM_BLOOD || type == TYPE_FLAG;
    for (int press = 1; press <= 2; press++) {
        Test_Check(Harness_Match(MATCH_SCREEN_OPTIONS, MWUI_ACT_ACTIVATE, MATCH_ROW_KILL_FRIEND, 0) ==
                           (sides ? MOTECH_OK : MOTECH_ERR_INVALID) &&
                       options->friend_off == !sides && options->kill_friend == (!sides || press == 2) &&
                       g_gameSettings.multiplayerRuleBytes[0] == (!sides || press == 2),
                   "friendly fire turns off and on where teams play");
    }

    static const int bad_rows[] = {
        0, -1, MATCH_ROW_CONFIRM, MATCH_ROW_LIMIT - 1, MATCH_ROW_MODE + 1, INT32_MAX};
    s8 limits[MATCH_LIMIT_COUNT];
    for (int i = 0; i < MATCH_LIMIT_COUNT; i++) {
        limits[i] = *setting_of(i);
    }
    const int bots = options->bots;
    for (size_t i = 0; i < sizeof bad_rows / sizeof bad_rows[0]; i++) {
        Test_Check(turn(bad_rows[i], 1) == MOTECH_ERR_NOT_FOUND,
                   "a row that is no rule is refused");
    }
    for (int i = 0; i < MATCH_LIMIT_COUNT; i++) {
        Test_Check(*setting_of(i) == limits[i] && options->bots == bots,
                   "a refused row changes nothing");
    }

    /* The record of the settings keeps the rules for the next visit of the page. */
    *setting_of(MATCH_LIMIT_TIME) = 33;
    g_gameSettings.multiplayerRuleBytes[0] = 0;
    Test_Check(Harness_Match(MATCH_SCREEN_OPTIONS, MWUI_ACT_BACK, 0, 0) == MOTECH_OK &&
                   UI_ScreenTop(UI_LAYER_MENU) == UI_SELECT_OWNER_EQUIPMENT,
               "back leaves the options for the racks");
    Equip_EndSelection();
    memset(&Match_StateGet()->options, POISON_B, sizeof(MatchOptions));
    Test_Check(UI_ScreenClose(UI_SELECT_OWNER_EQUIPMENT) == MOTECH_OK && G_MenuOpenMatchOptions() == MOTECH_OK &&
                   options->limit[MATCH_LIMIT_TIME] == 33 && options->kill_friend == 0,
               "the options come back with the rules of the record");
}

void Rules_Run(void) {
    for (int type = 0; type < TYPES; type++) {
        for (int humans = 1; humans <= HUMANS_MAX; humans++) {
            check_type(type, humans);
        }
    }
    Harness_Fresh(POISON_B, 1);
    Test_Check(G_MenuMatchAction(MATCH_SCREEN_OPTIONS, nullptr) == MOTECH_ERR_INVALID,
               "no action is refused");
    Test_Check(Harness_Match(-1, MWUI_ACT_ACTIVATE, MATCH_ROW_START, 0) == MOTECH_ERR_NOT_FOUND &&
                   g_seen.starts == 0,
               "a screen of another slice is refused");
}
