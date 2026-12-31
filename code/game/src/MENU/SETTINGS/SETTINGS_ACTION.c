/**
 * @module The game side of the options mirror, the match menu and the rule toggles.
 *
 * Each action reads the id of a row from a solved MwuiAction, changes the game settings at once and refreshes the screen,
 * so the screen never holds a value of its own. G_PauseSnapshot copies the settings the trees show.
 */
#include <ctype.h>
#include <string.h>

#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/REQUESTRECAT10.H"
#include "TYPES.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/SCREEN.H"
#include "COMMON/MENULISTSCREEN.H"
#include "FRONTEND/JOIN_GETJOINREQUESTRANK.H"
#include "FRONTEND/JOIN_RANDOMIZEJOINREQUESTENTRIES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/LEVEL_GOAL.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/WORLD.H"
#include "MENU/PAUSELOADOUT.H"
#include "PORT/CHEATS.H"
#include "modes/modes.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "qcommon/com_seat.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

extern void Join_ResetJoinRequestEntries(void);
extern void Scene_CopyLevelName(Shared_World *world, s32 level, void *name, s32 capacity);

static_assert(PAUSE_PLACE_BYTES >= (int)MATCH_ARENA_NAME_CAPACITY, "the match entry screen holds the name of every arena");

/** The match menu's own values: the player count and the seating order, valid from the first read until the menu closes. */
static int s_match_valid;
static int s_match_count;
/** The last seating order the join requests hold. The menu keeps the order the join state gave and never edits it. */
enum { MATCH_RANK_MAX = 4 };
static int s_match_rank;

/**
 * Copies the cvar of one options row into the game setting that mirrors it.
 * @param row The row, whose cvar is set.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when a blood cvar holds no label.
 */
static int row_mirror(const OptRow *row) {
    if (strcmp(row->cvar, "g_bloodColor") == 0 || strcmp(row->cvar, "g_blood") == 0) {
        const OptRow *color = Options_RowFind("g_bloodColor");
        const OptRow *level = Options_RowFind("g_blood");
        const bool taken = color && level && Shared_BloodTake(&g_gameSettings, Options_RowIndex(color), Options_RowIndex(level));
        return taken ? MOTECH_OK : MOTECH_ERR_INVALID;
    }
    if (strcmp(row->cvar, "r_brightness") == 0) {
        g_gameSettings.lightingGamma = (u32)(Options_RowLevel(row) * 255.0f + 0.5f);
    }
    return MOTECH_OK;
}

int G_OptionRowMirror(const OptRow *row) {
    int status = MOTECH_OK;
    for (const OptPresetValue *at = row->preset; at && at->cvar && status == MOTECH_OK; at++) {
        const OptRow *turned = Options_RowFind(at->cvar);
        status = turned ? row_mirror(turned) : MOTECH_OK;
    }
    return row->cvar ? row_mirror(row) : status;
}

/**
 * Clamps a value to a range.
 * @param value The value.
 * @param low The least.
 * @param high The most.
 * @return The value inside the range.
 */
static int pause_clamp(int value, int low, int high) {
    if (value < low)
        return low;
    return value > high ? high : value;
}

/**
 * The skip row the pause root shows. Skip Map stays in every Arcade match, with or without a cup, and in every Quickmatch
 * match. A match of any other mode has no row.
 * @return A PAUSE_SKIP_* value.
 */
static int pause_skip_row(void) {
    if (g_gameSettings.controllerMode != 0 && !Menu_IsQuickmatchMatch()) {
        return PAUSE_SKIP_HIDDEN;
    }
    return PAUSE_SKIP_MAP;
}

/** Reads the match menu's own values from the join state once per menu. */
static void pause_match_load(void) {
    if (s_match_valid) {
        return;
    }
    const int cap = Join_CountOpenPlayerSlots();
    const int low = Join_LeastBots(cap);
    int count = pause_clamp(Join_CountUsedSlots(), low, cap);
    s_match_count = count == 0 ? low : count;
    s_match_rank = pause_clamp(Join_GetJoinRequestRank(), 0, MATCH_RANK_MAX);
    s_match_valid = 1;
}

/** Forgets the match menu's own values so the next menu reads the join state again. */
static void pause_match_forget(void) {
    s_match_valid = 0;
}

/**
 * The numeric rows the match kind does not use, in laps, players, other limit, score limit order: the limits of the goals it
 * is not played for. A mode of the menus greys none.
 * @param off Receives 1 for a row that is greyed.
 */
static void pause_match_rows_off(int off[4]) {
    const ModesGoal goal = Modes_GoalOf(g_currentResultMode.kind);
    const bool limited = goal != MODES_GOAL_OWN;
    off[0] = 0;
    off[1] = limited && goal != MODES_GOAL_FRAGS;
    off[2] = limited && goal != MODES_GOAL_FLAGS;
    off[3] = limited && goal != MODES_GOAL_TAGS;
}

/**
 * Reads the fighters of a trial, their loadouts and the width of their bays, which its notice shows.
 * @param view Receives them, with no badge for a bay with no seated player.
 */
static void pause_trial_loadouts(PauseView *view) {
    int seats[MENU_TRIAL_FIGHTERS];
    const int seated = Menu_TrialSeats(seats);
    view->fighters = Menu_TrialPair() ? MENU_TRIAL_FIGHTERS : 1;
    view->narrow = true; /* as on the map it stands over, whose drawer has its room beside narrow bays */
    for (int i = 0; i < seated; i++) {
        view->loadout[i].badges = Menu_TrialLoadout(seats[i], view->loadout[i].badge, CONSOLE_FRAME_BADGES);
    }
}

/**
 * Names the place the match of a notice is entered at. A Quickmatch has its level drawn by then. A match on a random arena keeps
 * its arena to itself.
 * @param notice PAUSE_NOTICE_*.
 * @param place Receives the name in capitals.
 */
static void pause_name_place(int notice, char place[PAUSE_PLACE_BYTES]) {
    const MatchState *match = Match_StateGet();
    switch (notice) {
    case PAUSE_NOTICE_BOX:
        /* The copy fills its whole limit, so the limit leaves the last byte as the end. */
        memset(place, 0, PAUSE_PLACE_BYTES);
        Scene_CopyLevelName(&g_world, g_selectedLevelId, place, PAUSE_PLACE_BYTES - 1);
        break;
    case PAUSE_NOTICE_GAUNTLET:
        Com_Text(place, PAUSE_PLACE_BYTES, "%s", match->entry == MATCH_ENTRY_RANDOM ? "RANDOM ARENA" : "THE GAUNTLET");
        break;
    case PAUSE_NOTICE_TRIAL:
        Com_Text(place, PAUSE_PLACE_BYTES, "%s", G_TrialsName());
        break;
    default:
        Com_Text(place, PAUSE_PLACE_BYTES, "%s", match->arena);
        break;
    }
    for (char *at = place; *at != '\0'; at++) {
        *at = (char)toupper((unsigned char)*at);
    }
}

/**
 * Copies the game state the pause trees show.
 * @param view Receives the snapshot.
 */
void G_PauseSnapshot(PauseView *view) {
    pause_match_load();
    view->skip_row = pause_skip_row();
    view->laps = (int)g_gameSettings.laps;
    view->players = (int)g_gameSettings.players;
    view->other = (int)g_gameSettings.trialOther;
    view->score = (int)g_gameSettings.trialScore;
    view->count = s_match_count;
    view->count_cap = Join_CountOpenPlayerSlots();
    view->count_min = Join_LeastBots(view->count_cap);
    pause_match_rows_off(view->match_row_off);
    view->cheat_total = Cheat_Total();
    for (int i = 0; i < PAUSE_CHEAT_COUNT; i++) {
        view->cheat_on[i] = Cheat_IsOn(i);
        view->cheat_locked[i] = Cheat_Locked(i);
        view->cheat_need[i] = Cheat_Need(i);
    }
    view->notice = G_PauseNoticeKind();
    pause_name_place(view->notice, view->place);
    view->notice_leaves = G_PauseNoticeLeaves();
    view->fighters = 0;
    view->narrow = false;
    memset(view->loadout, 0, sizeof view->loadout);
    if (view->notice == PAUSE_NOTICE_TRIAL) {
        pause_trial_loadouts(view);
    }
}

/**
 * Seats the join requests for the player count and seating order the menu holds.
 * @param force 1 to rebuild the entries even when the count already matches.
 */
static void pause_match_sync(int force) {
    if (s_match_count <= 0) {
        Join_ResetJoinRequestEntries();
        return;
    }
    if (s_match_count != Join_CountUsedSlots() || force == 1) {
        Join_ResetJoinRequestEntries();
        Join_RandomizeJoinRequestEntries(s_match_count, s_match_rank);
    }
}

/**
 * Closes the match menu with the result code the scenario setup reads.
 * @param result The code, -1 for a back out.
 * @return The status of UI_ScreenClose.
 */
static int pause_match_close(int result) {
    Random_SetMenuChoiceResult(result);
    pause_match_forget();
    return UI_ScreenClose(PAUSE_SCREEN_MATCH);
}

/* Zeroes the value of a row of the match menu, or deals the bots again. Returns false for any other row. */
static bool pause_match_reset(int row) {
    switch (row) {
    case PAUSE_ROW_LAPS:
        g_gameSettings.laps = 0;
        return true;
    case PAUSE_ROW_PLAYERS:
        g_gameSettings.players = 0;
        return true;
    case PAUSE_ROW_OTHER:
        g_gameSettings.trialOther = 0;
        return true;
    case PAUSE_ROW_SCORE:
        g_gameSettings.trialScore = 0;
        return true;
    case PAUSE_ROW_COUNT:
        s_match_count = Join_LeastBots(Join_CountOpenPlayerSlots());
        return true;
    default:
        return false;
    }
}

/* Steps the value of a row of the match menu inside its range. Returns false for any other row. */
static bool pause_match_step(int row, int delta) {
    switch (row) {
    case PAUSE_ROW_LAPS:
        g_gameSettings.laps = (s8)pause_clamp(g_gameSettings.laps + delta, 0, PAUSE_MATCH_VALUE_MAX);
        return true;
    case PAUSE_ROW_PLAYERS:
        g_gameSettings.players = (s8)pause_clamp(g_gameSettings.players + delta, 0, PAUSE_MATCH_VALUE_MAX);
        return true;
    case PAUSE_ROW_OTHER:
        g_gameSettings.trialOther = (s8)pause_clamp(g_gameSettings.trialOther + delta, 0, PAUSE_MATCH_VALUE_MAX);
        return true;
    case PAUSE_ROW_SCORE:
        g_gameSettings.trialScore = (s8)pause_clamp(g_gameSettings.trialScore + delta, 0, PAUSE_MATCH_VALUE_MAX);
        return true;
    case PAUSE_ROW_COUNT:
        s_match_count = pause_clamp(s_match_count + delta, Join_LeastBots(Join_CountOpenPlayerSlots()),
                                    Join_CountOpenPlayerSlots());
        return true;
    default:
        return false;
    }
}

/* True for the back button and for a press on the back row. */
static bool asks_back(const MwuiAction *action, int backRow) {
    if (action->kind == MWUI_ACT_BACK) {
        return true;
    }
    return action->kind == MWUI_ACT_ACTIVATE && action->id == backRow;
}

static int pause_match_start(void) {
    if (s_match_count <= 0) {
        return MOTECH_OK;
    }
    pause_match_sync(0);
    return pause_match_close(23);
}

/**
 * Acts on a row of the match menu, screen 14.
 * @param action The solved action.
 * @return MOTECH_OK or the status of the screen it closed.
 */
int G_PauseMatchAction(const MwuiAction *action) {
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    pause_match_load();
    if (asks_back(action, PAUSE_ROW_MATCH_BACK)) {
        return pause_match_close(-1);
    }
    bool changed = false;
    if (action->kind == MWUI_ACT_ACTIVATE) {
        if (action->id == PAUSE_ROW_MATCH_START) {
            return pause_match_start();
        }
        changed = pause_match_reset(action->id);
    } else if (action->kind == MWUI_ACT_ADJUST) {
        /* A step past the range of a row ends at the range, so no sum with it overflows. */
        changed = pause_match_step(action->id, pause_clamp(action->delta, -PAUSE_MATCH_VALUE_MAX, PAUSE_MATCH_VALUE_MAX));
    }
    return changed ? UI_ScreenRefresh(PAUSE_SCREEN_MATCH) : MOTECH_OK;
}

/**
 * Acts on a row of the rule toggles, screen 23. A locked cheat stays as it is.
 * @param action The solved action.
 * @return MOTECH_OK or the status of the screen it closed.
 */
int G_PauseRulesAction(const MwuiAction *action) {
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    if (asks_back(action, PAUSE_ROW_RULES_BACK)) {
        Random_SetMenuChoiceResult(-1);
        return UI_ScreenClose(PAUSE_SCREEN_RULES);
    }
    const bool pressed = action->kind == MWUI_ACT_ACTIVATE || action->kind == MWUI_ACT_ADJUST;
    const bool named = action->id >= PAUSE_ROW_CHEAT0 && action->id < PAUSE_ROW_CHEAT0 + PAUSE_CHEAT_COUNT;
    if (!pressed || !named) {
        return MOTECH_OK;
    }
    const int cheat = action->id - PAUSE_ROW_CHEAT0;
    if (Cheat_Locked(cheat)) {
        return MOTECH_OK;
    }
    Cheat_Set(cheat, !Cheat_IsOn(cheat));
    return UI_ScreenRefresh(PAUSE_SCREEN_RULES);
}
