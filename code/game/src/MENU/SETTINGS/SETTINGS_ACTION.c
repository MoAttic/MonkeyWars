/**
 * @module The game side of the options mirror, the match menu and the rule toggles.
 *
 * Each action reads the id of a row from a solved MwuiAction, changes the game settings at once and refreshes the screen,
 * so the screen never holds a value of its own. G_PauseSnapshot copies the settings the trees show.
 */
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
#include "MENU/PAUSELOADOUT.H"
#include "PORT/CHEATS.H"
#include "motech/status.h"
#include "qcommon/com_seat.h"
#include "ui/screens/options_rows.h"
#include "ui/screens/pause_ids.h"
#include "ui/ui_screen.h"

extern void Join_ResetJoinRequestEntries(void);

/** The match menu's own values: the player count and the seating order, valid from the first read until the menu closes. */
static int s_match_valid;
static int s_match_count;
/** The last seating order the join requests hold. The menu keeps the order the join state gave and never edits it. */
enum { MATCH_RANK_MAX = 4 };
static int s_match_rank;

/**
 * Copies the cvar of one options row into the game setting that mirrors it.
 * @param row The row, whose cvar is set.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when the blood cvar holds no label.
 */
static int row_mirror(const OptRow *row) {
    if (strcmp(row->cvar, "g_bloodColor") == 0) {
        static const u8 modes[] = {BLOOD_RED, BLOOD_GREEN, BLOOD_NONE}; /* in the order of the labels of the row */
        const int index = Options_RowIndex(row);
        if (index < 0 || (size_t)index >= sizeof modes) {
            return MOTECH_ERR_INVALID;
        }
        g_gameSettings.bloodMode = modes[index];
    } else if (strcmp(row->cvar, "r_brightness") == 0) {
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
    const int low = cap == 3 ? 1 : 0;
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
 * The numeric rows the match kind does not use, in laps, players, other limit, score limit order.
 * @param off Receives 1 for a row that is greyed.
 */
static void pause_match_rows_off(int off[4]) {
    off[0] = off[1] = off[2] = off[3] = 0;
    switch (g_currentResultMode.kind) {
    case 1:
        off[2] = off[1] = 1;
        break;
    case 0:
        off[3] = off[1] = 1;
        break;
    case 2:
    case 3:
        off[2] = off[3] = 1;
        break;
    default:
        break;
    }
}

/**
 * Reads the loadout of the first seated player, whose fighter the notice of a trial shows.
 * @param view Receives the badges, none with no seated player.
 */
static void pause_trial_loadout(PauseView *view) {
    for (int seat = 0; seat < COM_SEAT_MAX; seat++) {
        if (g_gameSettings.playerSettings[seat].enabled == 1) {
            view->badges = Menu_TrialLoadout(seat, view->badge, CONSOLE_FRAME_BADGES);
            return;
        }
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
    view->count_min = view->count_cap == 3 ? 1 : 0;
    pause_match_rows_off(view->match_row_off);
    view->cheat_total = Cheat_Total();
    for (int i = 0; i < PAUSE_CHEAT_COUNT; i++) {
        view->cheat_on[i] = Cheat_IsOn(i);
        view->cheat_locked[i] = Cheat_Locked(i);
        view->cheat_need[i] = Cheat_Need(i);
    }
    view->notice = G_PauseNoticeKind();
    view->badges = 0;
    if (view->notice == PAUSE_NOTICE_TRIAL) {
        pause_trial_loadout(view);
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
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == PAUSE_ROW_MATCH_BACK)) {
        return pause_match_close(-1);
    }
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == PAUSE_ROW_MATCH_START) {
        if (s_match_count > 0) {
            pause_match_sync(0);
            return pause_match_close(23);
        }
        return MOTECH_OK;
    }
    if (action->kind == MWUI_ACT_ACTIVATE) {
        switch (action->id) {
        case PAUSE_ROW_LAPS:
            g_gameSettings.laps = 0;
            break;
        case PAUSE_ROW_PLAYERS:
            g_gameSettings.players = 0;
            break;
        case PAUSE_ROW_OTHER:
            g_gameSettings.trialOther = 0;
            break;
        case PAUSE_ROW_SCORE:
            g_gameSettings.trialScore = 0;
            break;
        case PAUSE_ROW_COUNT:
            s_match_count = pause_clamp(0, Join_CountOpenPlayerSlots() == 3 ? 1 : 0, Join_CountOpenPlayerSlots());
            break;
        default:
            return MOTECH_OK;
        }
        return UI_ScreenRefresh(PAUSE_SCREEN_MATCH);
    }
    if (action->kind != MWUI_ACT_ADJUST) {
        return MOTECH_OK;
    }
    /* A step past the range of a row ends at the range, so no sum with it overflows. */
    const int delta = pause_clamp(action->delta, -PAUSE_MATCH_VALUE_MAX, PAUSE_MATCH_VALUE_MAX);
    switch (action->id) {
    case PAUSE_ROW_LAPS:
        g_gameSettings.laps = (s8)pause_clamp(g_gameSettings.laps + delta, 0, PAUSE_MATCH_VALUE_MAX);
        break;
    case PAUSE_ROW_PLAYERS:
        g_gameSettings.players = (s8)pause_clamp(g_gameSettings.players + delta, 0, PAUSE_MATCH_VALUE_MAX);
        break;
    case PAUSE_ROW_OTHER:
        g_gameSettings.trialOther = (s8)pause_clamp(g_gameSettings.trialOther + delta, 0, PAUSE_MATCH_VALUE_MAX);
        break;
    case PAUSE_ROW_SCORE:
        g_gameSettings.trialScore = (s8)pause_clamp(g_gameSettings.trialScore + delta, 0, PAUSE_MATCH_VALUE_MAX);
        break;
    case PAUSE_ROW_COUNT:
        s_match_count = pause_clamp(s_match_count + delta,Join_CountOpenPlayerSlots() == 3 ? 1 : 0,
                                    Join_CountOpenPlayerSlots());
        break;
    default:
        return MOTECH_OK;
    }
    return UI_ScreenRefresh(PAUSE_SCREEN_MATCH);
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
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == PAUSE_ROW_RULES_BACK)) {
        Random_SetMenuChoiceResult(-1);
        return UI_ScreenClose(PAUSE_SCREEN_RULES);
    }
    if ((action->kind == MWUI_ACT_ACTIVATE || action->kind == MWUI_ACT_ADJUST) && action->id >= PAUSE_ROW_CHEAT0 &&
        action->id < PAUSE_ROW_CHEAT0 + PAUSE_CHEAT_COUNT) {
        const int cheat = action->id - PAUSE_ROW_CHEAT0;
        if (Cheat_Locked(cheat)) {
            return MOTECH_OK;
        }
        Cheat_Set(cheat, !Cheat_IsOn(cheat));
        return UI_ScreenRefresh(PAUSE_SCREEN_RULES);
    }
    return MOTECH_OK;
}
