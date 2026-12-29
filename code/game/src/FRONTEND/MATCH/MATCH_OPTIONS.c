/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Limits and kill friend of the match options screen (screen 21), and the deal and the seats of the bots.
 *
 * The game settings hold the rules and the join requests hold the bots. The screen shows a copy of the rules in the shared match
 * state, taken when it opens and after every change.
 */
#include <stddef.h>

#include "MATCH_INTERNAL.h"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "PORT/RUNNER_MATCH.H"
#include "PORT/TEAM_ASSIGN.H"
#include "TYPES.H"
#include "modes/modes.h"
#include "motech/gamemode.h"
#include "motech/status.h"
#include "ui/screens/mode_words.h"
#include "ui/ui_screen.h"

extern LevelGoal g_currentResultMode;
extern int ScenarioSetup_CategoryToList(int category);
extern s32 Join_GetJoinRequestRank(void);
extern void Join_ResetJoinRequestEntries(void);
extern void Join_RandomizeJoinRequestEntries(s32 count, s32 level);

/** The match types, as the result mode numbers them. */
enum { MATCH_TYPE_CAPTURE_THE_FLAG = 0, MATCH_TYPE_FRAG_TAG = 1, MATCH_TYPE_BLOOD_LUST = 2, MATCH_TYPE_TEAM_BLOOD_LUST = 3 };

/**
 * Finds the head of the map page that stands for a match type.
 * @param type The match type.
 * @return Its category, or -1 for a mode past the four.
 */
static int type_head(int type) {
    for (int category = 0; category < MATCH_CATEGORY_COUNT; category++) {
        if (ScenarioSetup_CategoryToList(category) == type) {
            return category;
        }
    }
    return -1;
}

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
    const int type = g_currentResultMode.kind;
    const MoTechGameModeDef *mode = Modes_OfKind(type);

    static_assert(MOTECH_GAME_RULES_MAX <= (int)MATCH_LIMIT_COUNT, "each rule of a mode has a slot");
    for (int i = 0; i < MATCH_LIMIT_COUNT; i++) {
        const bool ruled = mode && (uint32_t)i < mode->rule_count;
        options->limit[i] = ruled ? Modes_Values(type)[i] : (int)*limit_setting(i);
        options->limit_off[i] = mode ? !ruled : !limit_used(type, i);
        options->rule[i] = ruled ? mode->rules[i].label : nullptr;
        options->rule_kind[i] = ruled ? mode->rules[i].kind : 0;
    }
    const bool sides = Match_HasSides(Match_StateGet());
    options->mode = mode ? mode->title : ModeTypeTitle(type);
    options->teamed = mode && sides;
    options->head = type_head(type);
    options->one_holds_all = sides && G_TeamsOneHoldsAll();
    options->friend_off = !sides;
    options->kill_friend = g_gameSettings.multiplayerRuleBytes[0] != 0;
}

/**
 * Deals the bots of the match. The deal in hand stays when it already has that many bots.
 * @param options Their count and their skill.
 */
static void deal_bots(const MatchOptions *options) {
    if (options->bots > 0 && Join_CountUsedSlots() == options->bots) {
        return;
    }
    Join_ResetJoinRequestEntries();
    if (options->bots > 0) {
        Join_RandomizeJoinRequestEntries(options->bots, options->skill);
    }
}

void MatchOptions_DealBots(int bots) {
    MatchOptions *options = &Match_StateGet()->options;

    options->bots = bots;
    options->skill = Join_GetJoinRequestRank();
    deal_bots(options);
}

int MatchOptions_Open(void) {
    MatchOptions *options = &Match_StateGet()->options;

    /* two fighters make a match */
    const int bots = Join_CountUsedSlots(), least = Join_LeastBots(Join_CountOpenPlayerSlots());
    options->bots = bots < least ? least : bots;
    options->skill = Join_GetJoinRequestRank();
    deal_bots(options);
    read_rules(options);
    return UI_ScreenOpen(MATCH_SCREEN_OPTIONS);
}

int MatchOptions_Step(int row, int delta) {
    MatchOptions *options = &Match_StateGet()->options;

    if (row >= MATCH_ROW_LIMIT && row < MATCH_ROW_LIMIT + MATCH_LIMIT_COUNT) {
        const int limit = row - MATCH_ROW_LIMIT;
        if (options->limit_off[limit]) {
            return MOTECH_ERR_INVALID;
        }
        if (options->rule[limit]) {
            const int stepped = Modes_StepValue(g_currentResultMode.kind, (uint32_t)limit, delta);
            if (stepped != MOTECH_OK) {
                return stepped;
            }
        } else {
            s8 *setting = limit_setting(limit);
            *setting = (s8)step_wrapped(*setting, delta, 0, MATCH_LIMIT_MAX);
        }
    } else if (row == MATCH_ROW_KILL_FRIEND) {
        if (options->friend_off) {
            return MOTECH_ERR_INVALID;
        }
        g_gameSettings.multiplayerRuleBytes[0] = !g_gameSettings.multiplayerRuleBytes[0];
    } else {
        return MOTECH_ERR_NOT_FOUND;
    }
    read_rules(options);
    return UI_ScreenRefresh(MATCH_SCREEN_OPTIONS);
}

/** Gives a match of bots alone the view of its first bot. */
static void watch_first_bot(void) {
    if (Join_CountOpenPlayerSlots() < RUNNER_SLOTS) {
        return; /* the people have the views */
    }
    for (int order = 0; order < RUNNER_SLOTS; order++) {
        Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[Runner_JoinSlot(order)];
        if (seat->enabled == 1) {
            seat->watched = 1;
            return;
        }
    }
}

void MatchOptions_SeatBots(void) {
    for (size_t i = 0; i < sizeof g_gameSettings.playerSettings / sizeof g_gameSettings.playerSettings[0]; i++) {
        Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[i];
        if (seat->locked) { /* only a bot is locked */
            seat->enabled = 0;
            seat->locked = 0;
            seat->watched = 0;
        }
    }
    deal_bots(&Match_StateGet()->options);
    Join_SeatJoinRequests();
    watch_first_bot();
}
