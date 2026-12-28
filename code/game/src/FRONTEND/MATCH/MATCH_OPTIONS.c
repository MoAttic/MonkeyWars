/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Mode, limits, teams, kill friend and bots of the match options screen (screen 21).
 *
 * The game settings hold the rules and the join requests hold the bots. The screen shows a copy of both in the shared match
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
#include "ui/screens/team_select.h"
#include "ui/ui_screen.h"

extern LevelGoal g_currentResultMode;
extern s32 Join_GetJoinRequestRank(void);
extern void Join_ResetJoinRequestEntries(void);
extern void Join_RandomizeJoinRequestEntries(s32 count, s32 level);

/** The match types, as the result mode numbers them. */
enum { MATCH_TYPE_CAPTURE_THE_FLAG = 0, MATCH_TYPE_FRAG_TAG = 1, MATCH_TYPE_BLOOD_LUST = 2, MATCH_TYPE_TEAM_BLOOD_LUST = 3 };

/** The match type of the arena, which its column on Arena Select sets. */
static int s_arena_type;

/**
 * Lists the match types the chosen arena can play. A Gauntlet draws its arenas from one column, so it keeps the type of that.
 * An arena of the cartridge plays both kinds of Blood Lust, its own type and every mode that needs nothing but places to start
 * from. A pack arena plays the modes of its mode page.
 * @param types Receives the types in the order of the row.
 * @return How many there are.
 */
static int arena_types(int types[MATCH_KINDS_MAX]) {
    const MatchState *match = Match_StateGet();
    const MoTechGameModes *modes = Modes_All();
    int count = 0;

    if (match->selection == 0) {
        types[0] = s_arena_type;
        return 1;
    }
    if (match->category == MATCH_CATEGORY_PACK) {
        for (; count < match->kind_count; count++) {
            types[count] = match->kind[count].type;
        }
        return count;
    }
    types[count++] = MATCH_TYPE_BLOOD_LUST;
    types[count++] = MATCH_TYPE_TEAM_BLOOD_LUST;
    if (s_arena_type == MATCH_TYPE_FRAG_TAG || s_arena_type == MATCH_TYPE_CAPTURE_THE_FLAG) {
        types[count++] = s_arena_type;
    }
    for (uint32_t i = 0; i < modes->count; i++) {
        if (Modes_PlaysAnywhere(modes->defs[i])) {
            types[count++] = MODES_KIND_FIRST + (int)i;
        }
    }
    return count;
}

/**
 * Turns the match type to the next one the arena can play, around both ends.
 * @param delta Below zero turns back, any other value turns forward.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for an arena with one type.
 */
static int turn_type(int delta) {
    int types[MATCH_KINDS_MAX];
    const int count = arena_types(types);
    int at = 0;

    if (count < 2) {
        return MOTECH_ERR_INVALID;
    }
    while (at < count - 1 && types[at] != g_currentResultMode.kind) {
        at++;
    }
    g_currentResultMode.kind = types[delta < 0 ? (at + count - 1) % count : (at + 1) % count];
    return MOTECH_OK;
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

/** Copies the rules into the state the screen shows. The choice of teams takes the people and bots there are now. */
static void read_rules(MatchOptions *options) {
    const int type = g_currentResultMode.kind;
    const MoTechGameModeDef *mode = Modes_OfKind(type);
    int types[MATCH_KINDS_MAX];

    static_assert(MOTECH_GAME_RULES_MAX <= (int)MATCH_LIMIT_COUNT, "each rule of a mode has a slot");
    for (int i = 0; i < MATCH_LIMIT_COUNT; i++) {
        const bool ruled = mode && (uint32_t)i < mode->rule_count;
        options->limit[i] = ruled ? Modes_Values(type)[i] : (int)*limit_setting(i);
        options->limit_off[i] = mode ? !ruled : !limit_used(type, i);
        options->rule[i] = ruled ? mode->rules[i].label : nullptr;
        options->rule_kind[i] = ruled ? mode->rules[i].kind : 0;
    }
    G_TeamsFollow();
    options->mode = mode ? mode->title : ModeTypeTitle(type);
    options->modes = arena_types(types);
    options->team_row = mode && (mode->traits & MOTECH_GAME_TRAIT_TEAMS) != 0;
    options->teams = options->team_row ? G_TeamsCount() : 0;
    options->one_holds_all = options->team_row && TeamAssign_OneHoldsAll(G_Teams());
    options->friend_off = mode && options->teams == 0;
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

/**
 * Shows the screen as the state is now, with the swatches of the teams it names.
 * @param show UI_ScreenOpen or UI_ScreenRefresh.
 * @return MOTECH_OK or the refusal of a picture or of the screen.
 */
static int show_options(int (*show)(int owner)) {
    const int held = TeamSelect_HoldOptions(Match_StateGet()->options.teams);
    return held != MOTECH_OK ? held : show(MATCH_SCREEN_OPTIONS);
}

void MatchOptions_DealBots(int bots) {
    MatchOptions *options = &Match_StateGet()->options;

    options->bots = bots;
    options->skill = Join_GetJoinRequestRank();
    deal_bots(options, false);
}

int MatchOptions_Open(void) {
    MatchOptions *options = &Match_StateGet()->options;
    int bots = Join_CountUsedSlots();

    s_arena_type = g_currentResultMode.kind;
    options->bots_max = Join_CountOpenPlayerSlots();
    options->bots_min = Join_LeastBots(options->bots_max);
    bots = bots > options->bots_max ? options->bots_max : bots;
    options->bots = bots < options->bots_min ? options->bots_min : bots;
    options->skill = Join_GetJoinRequestRank();
    deal_bots(options, false);
    read_rules(options);
    return show_options(UI_ScreenOpen);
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
    } else if (row == MATCH_ROW_MODE) {
        const int turned = turn_type(delta);
        if (turned != MOTECH_OK) {
            return turned;
        }
    } else if (row == MATCH_ROW_TEAMS) {
        if (!options->team_row) {
            return MOTECH_ERR_INVALID;
        }
        TeamAssign_TurnTeams(G_Teams(), delta);
    } else if (row == MATCH_ROW_KILL_FRIEND) {
        if (options->friend_off) {
            return MOTECH_ERR_INVALID;
        }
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
    return show_options(UI_ScreenRefresh);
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
    deal_bots(&Match_StateGet()->options, false);
    Join_SeatJoinRequests();
    watch_first_bot();
}
