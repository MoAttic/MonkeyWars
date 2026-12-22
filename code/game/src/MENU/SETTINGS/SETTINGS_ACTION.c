/**
 * @module The game side of the TAB console, the compact options page, the match menu and the rule toggles.
 *
 * Each action reads the id of a row from a solved MwuiAction, changes the game settings at once and refreshes the screen,
 * so the screen never holds a value of its own. G_PauseSnapshot copies the settings the trees show.
 */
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
#include "PORT/CHEATS.H"
#include "motech/status.h"
#include "ui/screens/pause_ids.h"
#include "ui/ui_scene.h"
#include "ui/ui_screen.h"

extern void Tsmos_ActivateControllerState(void);
extern void Tsmos_DeactivateControllerState(void);
extern void ScenarioSetup_HideOptionsCue(void);
extern void Join_ResetJoinRequestEntries(void);

/** How long the TAB console takes to slide a page in, in milliseconds. */
enum { PAUSE_TAB_SLIDE_MS = 160 };

/** The match menu's own values: the player count and the seating order, valid from the first read until the menu closes. */
static int s_match_valid;
static int s_match_count;
static int s_match_rank;

/** The tab shown by the TAB console and how far its page has slid in, 0 to 1. */
static int s_tab;
static float s_slide = 1.0f;

/**
 * Clamps a value to a range.
 * @param value The value.
 * @param low The least.
 * @param high The most.
 * @return The value inside the range.
 */
static int pause_clamp(int value, int low, int high) {
    return value < low ? low : (value > high ? high : value);
}

/**
 * The skip row the pause root shows. Skip Map stays in every Arcade match, with or without a cup, and a Quickmatch match
 * keeps the row as Shuffle Match. A match of any other mode has no row.
 * @return A PAUSE_SKIP_* value.
 */
static int pause_skip_row(void) {
    if (g_gameSettings.controllerMode != 0 && !Menu_IsQuickmatchMatch()) {
        return PAUSE_SKIP_HIDDEN;
    }
    return Menu_IsQuickmatchMatch() ? PAUSE_SKIP_SHUFFLE : PAUSE_SKIP_MAP;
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
    s_match_rank = pause_clamp(Join_GetJoinRequestRank(), 0, PAUSE_RANK_MAX);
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
 * Copies the game state the pause trees show.
 * @param view Receives the snapshot.
 */
void G_PauseSnapshot(PauseView *view) {
    pause_match_load();
    view->skip_row = pause_skip_row();
    view->tab = s_tab;
    view->blood = g_gameSettings.bloodMode != 0;
    view->layout = g_gameSettings.twoPlayerScreenPreference != 0;
    view->gamma = pause_clamp((int)g_gameSettings.lightingGamma, 0, PAUSE_GAMMA_MAX);
    view->laps = g_gameSettings.laps;
    view->players = g_gameSettings.players;
    view->other = g_gameSettings.trialOther;
    view->score = g_gameSettings.trialScore;
    view->count = s_match_count;
    view->count_cap = Join_CountOpenPlayerSlots();
    view->count_min = view->count_cap == 3 ? 1 : 0;
    view->rule = pause_clamp(g_gameSettings.multiplayerRuleBytes[0], 0, PAUSE_RULE_MAX);
    view->rank = s_match_rank;
    pause_match_rows_off(view->match_row_off);
    view->cheat_total = Cheat_Total();
    for (int i = 0; i < PAUSE_CHEAT_COUNT; i++) {
        view->cheat_on[i] = Cheat_IsOn(i);
        view->cheat_locked[i] = Cheat_Locked(i);
        view->cheat_need[i] = Cheat_Need(i);
    }
    view->quick = Menu_IsQuickmatchMatch();
}

/**
 * Advances the TAB console slide.
 * @param milliseconds Time since the last call.
 */
void G_PauseTabStep(unsigned milliseconds) {
    if (s_slide < 1.0f) {
        s_slide += (float)milliseconds / (float)PAUSE_TAB_SLIDE_MS;
        if (s_slide > 1.0f) {
            s_slide = 1.0f;
        }
    }
    if (UI_ScreenTop(UI_LAYER_MENU) == PAUSE_SCREEN_TAB) {
        UI_SceneSetOpen(UI_LAYER_MENU, s_slide, 1.0f);
    }
}

/**
 * Opens the TAB console on its first tab with the page not yet slid in.
 * @return The status of UI_ScreenOpen.
 */
int G_PauseTabOpen(void) {
    s_tab = PAUSE_TAB_SOUND;
    s_slide = 0.0f;
    return UI_ScreenOpen(PAUSE_SCREEN_TAB);
}

/**
 * Moves a gamma byte by a signed step.
 * @param delta -1 or 1.
 */
static void pause_gamma_turn(int delta) {
    g_gameSettings.lightingGamma =
        (u32)pause_clamp((int)g_gameSettings.lightingGamma + delta * PAUSE_GAMMA_STEP, 0, PAUSE_GAMMA_MAX);
}

/**
 * Opens one options page from a row of the TAB console or the compact page.
 * @param page The screen the page owns.
 * @return The status of UI_ScreenOpen.
 */
static int pause_open_page(int page) {
    return UI_ScreenOpen(page);
}

/**
 * Acts on a row of the TAB console, screen 22.
 * @param action The solved action.
 * @return MOTECH_OK or the status of the screen it opened or closed.
 */
int G_PauseTabAction(const MwuiAction *action) {
    int status = MOTECH_OK;
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == PAUSE_ROW_TAB_BACK)) {
        s_tab = 0;
        Tsmos_ActivateControllerState();
        status = UI_ScreenClose(PAUSE_SCREEN_TAB);
        return status != MOTECH_OK ? status : G_PauseShowRoot();
    }
    if (action->kind == MWUI_ACT_ADJUST && action->id == PAUSE_ROW_TABS) {
        s_tab = (s_tab + action->delta + PAUSE_TAB_COUNT) % PAUSE_TAB_COUNT;
        s_slide = 0.0f;
        return UI_ScreenRefresh(PAUSE_SCREEN_TAB);
    }
    if (action->kind == MWUI_ACT_ADJUST && action->id == PAUSE_ROW_TAB_GAMMA) {
        pause_gamma_turn(action->delta);
        return UI_ScreenRefresh(PAUSE_SCREEN_TAB);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    switch (action->id) {
    case PAUSE_ROW_PAGE_SOUND:
        return pause_open_page(PAUSE_PAGE_SOUND);
    case PAUSE_ROW_PAGE_BINDINGS:
        return pause_open_page(PAUSE_PAGE_BINDINGS);
    case PAUSE_ROW_PAGE_PLAYER:
        return pause_open_page(PAUSE_PAGE_PLAYER);
    case PAUSE_ROW_PAGE_GAME:
        return pause_open_page(PAUSE_PAGE_GAME);
    case PAUSE_ROW_PAGE_VIDEO:
        return pause_open_page(PAUSE_PAGE_VIDEO);
    case PAUSE_ROW_PAGE_ADVANCED:
        return pause_open_page(PAUSE_PAGE_ADVANCED_VIDEO);
    default:
        return MOTECH_OK;
    }
}

/**
 * Acts on a row of the compact options page, screen 11.
 * @param action The solved action.
 * @return MOTECH_OK or the status of the screen it opened or closed.
 */
int G_PauseCompactAction(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == PAUSE_ROW_COMPACT_BACK)) {
        Random_SetMenuChoiceResult(-1);
        return UI_ScreenClose(PAUSE_SCREEN_COMPACT);
    }
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == PAUSE_ROW_CONTROLS) {
        return pause_open_page(PAUSE_PAGE_BINDINGS);
    }
    if (action->kind == MWUI_ACT_ADJUST && action->id == PAUSE_ROW_GAMMA) {
        pause_gamma_turn(action->delta);
        return UI_ScreenRefresh(PAUSE_SCREEN_COMPACT);
    }
    if (action->id == PAUSE_ROW_BLOOD && (action->kind == MWUI_ACT_ADJUST || action->kind == MWUI_ACT_ACTIVATE)) {
        g_gameSettings.bloodMode = g_gameSettings.bloodMode ? 0 : 1;
        return UI_ScreenRefresh(PAUSE_SCREEN_COMPACT);
    }
    if (action->id == PAUSE_ROW_LAYOUT && (action->kind == MWUI_ACT_ADJUST || action->kind == MWUI_ACT_ACTIVATE)) {
        g_gameSettings.twoPlayerScreenPreference = g_gameSettings.twoPlayerScreenPreference ? 0 : 1;
        return UI_ScreenRefresh(PAUSE_SCREEN_COMPACT);
    }
    return MOTECH_OK;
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
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == PAUSE_ROW_MATCH_SEAT) {
        pause_match_sync(0);
        Join_SeatJoinRequests();
        ScenarioSetup_HideOptionsCue();
        const int status = pause_match_close(25);
        Tsmos_DeactivateControllerState();
        return status;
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
    switch (action->id) {
    case PAUSE_ROW_LAPS:
        g_gameSettings.laps = (s8)pause_clamp(g_gameSettings.laps + action->delta, 0, PAUSE_MATCH_VALUE_MAX);
        break;
    case PAUSE_ROW_PLAYERS:
        g_gameSettings.players = (s8)pause_clamp(g_gameSettings.players + action->delta, 0, PAUSE_MATCH_VALUE_MAX);
        break;
    case PAUSE_ROW_OTHER:
        g_gameSettings.trialOther = (s8)pause_clamp(g_gameSettings.trialOther + action->delta, 0, PAUSE_MATCH_VALUE_MAX);
        break;
    case PAUSE_ROW_SCORE:
        g_gameSettings.trialScore = (s8)pause_clamp(g_gameSettings.trialScore + action->delta, 0, PAUSE_MATCH_VALUE_MAX);
        break;
    case PAUSE_ROW_COUNT:
        s_match_count = pause_clamp(s_match_count + action->delta, Join_CountOpenPlayerSlots() == 3 ? 1 : 0,
                                    Join_CountOpenPlayerSlots());
        break;
    case PAUSE_ROW_RULE:
        g_gameSettings.multiplayerRuleBytes[0] =
            (u8)pause_clamp(g_gameSettings.multiplayerRuleBytes[0] + action->delta, 0, PAUSE_RULE_MAX);
        break;
    case PAUSE_ROW_RANK:
        s_match_rank = pause_clamp(s_match_rank + action->delta, 0, PAUSE_RANK_MAX);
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
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == PAUSE_ROW_RULES_BACK)) {
        Random_SetMenuChoiceResult(-1);
        return UI_ScreenClose(PAUSE_SCREEN_RULES);
    }
    if (action->kind == MWUI_ACT_ACTIVATE && action->id == PAUSE_ROW_CODE) {
        (void)Cheat_Poll();
        return UI_ScreenRefresh(PAUSE_SCREEN_RULES);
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
