/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Limits, kill friend and bots of the match options screen (screen 21).
 *
 * The game settings hold the rules and the join requests hold the bots. The screen shows a copy of both in the shared match
 * state, taken when it opens and after every change.
 */
#include <stddef.h>

#include "MATCH_INTERNAL.h"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "TYPES.H"
#include "motech/status.h"
#include "ui/ui_screen.h"

extern LevelGoal g_currentResultMode;
extern s32 Join_CountOpenPlayerSlots(void);
extern s32 Join_CountUsedSlots(void);
extern s32 Join_GetJoinRequestRank(void);
extern void Join_ResetJoinRequestEntries(void);
extern void Join_RandomizeJoinRequestEntries(s32 count, s32 level);
extern void Join_SeatJoinRequests(void);

/** The match types, as the result mode numbers them. */
enum { MATCH_TYPE_CAPTURE_THE_FLAG = 0, MATCH_TYPE_FRAG_TAG = 1, MATCH_TYPE_BLOOD_LUST = 2, MATCH_TYPE_TEAM_BLOOD_LUST = 3 };

/** The open seats of a match with one local player. Such a match keeps at least one bot. */
static constexpr int MATCH_SOLO_OPEN_SEATS = 3;

/**
 * Finds the game setting a limit is kept in.
 * @param limit The limit.
 * @return The setting, or nullptr for a value that is no limit.
 */
static s8 *limit_setting(int limit) {
    switch (limit) {
    case MATCH_LIMIT_FRAG:
        return &g_gameSettings.players;
    case MATCH_LIMIT_TIME:
        return &g_gameSettings.laps;
    case MATCH_LIMIT_TAG:
        return &g_gameSettings.trialScore;
    case MATCH_LIMIT_FLAG:
        return &g_gameSettings.trialOther;
    default:
        return nullptr;
    }
}

/**
 * Tells whether a match type plays to a limit. The time limit counts in every type.
 * @param type The match type.
 * @param limit The limit.
 * @return True when it does.
 */
static bool limit_used(int type, int limit) {
    switch (limit) {
    case MATCH_LIMIT_TIME:
        return true;
    case MATCH_LIMIT_FRAG:
        return type == MATCH_TYPE_BLOOD_LUST || type == MATCH_TYPE_TEAM_BLOOD_LUST;
    case MATCH_LIMIT_TAG:
        return type == MATCH_TYPE_FRAG_TAG;
    case MATCH_LIMIT_FLAG:
        return type == MATCH_TYPE_CAPTURE_THE_FLAG;
    default:
        return false;
    }
}

/**
 * Steps a value by one and wraps it at both ends, as the cartridge turns its numbers.
 * @param value The value.
 * @param delta Below zero steps down, any other step up.
 * @param low The least value.
 * @param high The most value.
 * @return The next value.
 */
static int step_wrapped(int value, int delta, int low, int high) {
    if (delta < 0) {
        return value <= low ? high : value - 1;
    }
    return value >= high ? low : value + 1;
}

/** Copies the rules into the state the screen shows. */
static void read_rules(MatchOptions *options) {
    for (int i = 0; i < MATCH_LIMIT_COUNT; i++) {
        options->limit[i] = (int)*limit_setting(i);
        options->limit_off[i] = !limit_used(g_currentResultMode.kind, i);
    }
    options->kill_friend = g_gameSettings.multiplayerRuleBytes[0] != 0;
}

/**
 * Deals the bots the screen shows. The deal in hand stays when it already has that many bots.
 * @param again True to deal new bots for the same count, as a change of the skill does.
 */
static void deal_bots(const MatchOptions *options, bool again) {
    if (options->bots > 0 && !again && Join_CountUsedSlots() == options->bots) {
        return;
    }
    Join_ResetJoinRequestEntries();
    if (options->bots > 0) {
        Join_RandomizeJoinRequestEntries(options->bots, options->skill);
    }
}

int MatchOptions_Open(void) {
    MatchOptions *options = &Match_StateGet()->options;
    int bots = Join_CountUsedSlots();

    options->bots_max = Join_CountOpenPlayerSlots();
    options->bots_min = options->bots_max == MATCH_SOLO_OPEN_SEATS ? 1 : 0;
    bots = bots > options->bots_max ? options->bots_max : bots;
    options->bots = bots < options->bots_min ? options->bots_min : bots;
    options->skill = Join_GetJoinRequestRank();
    read_rules(options);
    deal_bots(options, false);
    return UI_ScreenOpen(MATCH_SCREEN_OPTIONS);
}

int MatchOptions_Step(int row, int delta) {
    MatchOptions *options = &Match_StateGet()->options;

    if (row >= MATCH_ROW_LIMIT && row < MATCH_ROW_LIMIT + MATCH_LIMIT_COUNT) {
        const int limit = row - MATCH_ROW_LIMIT;
        if (options->limit_off[limit]) {
            return MOTECH_ERR_INVALID;
        }
        s8 *setting = limit_setting(limit);
        *setting = (s8)step_wrapped(*setting, delta, 0, MATCH_LIMIT_MAX);
    } else if (row == MATCH_ROW_KILL_FRIEND) {
        g_gameSettings.multiplayerRuleBytes[0] = !g_gameSettings.multiplayerRuleBytes[0];
    } else if (row == MATCH_ROW_BOTS) {
        options->bots = step_wrapped(options->bots, delta, options->bots_min, options->bots_max);
        deal_bots(options, true);
    } else if (row == MATCH_ROW_BOT_SKILL) {
        options->skill = step_wrapped(options->skill, delta, 0, MATCH_SKILL_COUNT - 1);
        deal_bots(options, true);
    } else {
        return MOTECH_ERR_NOT_FOUND;
    }
    read_rules(options);
    const int status = Match_CuePlay(MATCH_CUE_OPTION_STEP);
    return status != MOTECH_OK ? status : UI_ScreenRefresh(MATCH_SCREEN_OPTIONS);
}

void MatchOptions_SeatBots(void) {
    for (size_t i = 0; i < sizeof g_gameSettings.playerSettings / sizeof g_gameSettings.playerSettings[0]; i++) {
        Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        if (seat->locked) { /* only a bot is locked */
            seat->enabled = 0;
            seat->locked = 0;
        }
    }
    deal_bots(&Match_StateGet()->options, false);
    Join_SeatJoinRequests();
}
