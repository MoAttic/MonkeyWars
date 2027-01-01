/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Routes the actions of the mode, map, match options and multiplayer screens.
 */
#include "MATCH_INTERNAL.h"
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_FLOW.H"
#include "PORT/SCREEN_SWITCH.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "motech/status.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"

/**
 * Tells whether an action leaves a setup screen: the back button or a press on its back row.
 * @param action Solved menu action.
 * @return true when it does.
 */
static bool goes_back(const MwuiAction *action) {
    const bool pressed = action->kind == MWUI_ACT_ACTIVATE && action->id == MATCH_ROW_BACK;
    return pressed || action->kind == MWUI_ACT_BACK;
}

/** The main menu, which a page goes back to with no page under it. */
static constexpr int MATCH_NEXT_MAIN_MENU = 3;

/**
 * Handles one action of the multiplayer screen (20018).
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int match_multiplayer(const MwuiAction *action) {
    if (goes_back(action)) {
        const int closed = UI_ScreenClose(MATCH_SCREEN_MULTIPLAYER);
        /* A match that ended leaves no page under this one. */
        return closed != MOTECH_OK || UI_ScreenTop(UI_LAYER_MENU) >= 0 ? closed : UI_ScreenOpen(MATCH_NEXT_MAIN_MENU);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    switch (action->id) {
    case MATCH_ROW_VERSUS:
        return G_PlayerFlowOpen(PLAYER_FLOW_MATCH);
    case MATCH_ROW_QUICKMATCH:
        return G_PlayerFlowOpen(PLAYER_FLOW_QUICKMATCH);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}

/** Opens the page of the arenas. */
static int open_maps(void) {
    return UI_ScreenOpen(MATCH_SCREEN_MAPS);
}

/**
 * Puts the page that follows in place of a setup page, which opens again when that page refuses.
 * @param from The setup page.
 * @param open Opens the page that follows.
 * @return MOTECH_OK or the first failing status.
 */
static int lead_on(int from, int (*open)(void)) {
    const int closed = UI_ScreenClose(from);
    if (closed != MOTECH_OK) {
        return closed;
    }
    const int opened = open();
    if (opened == MOTECH_OK) {
        return MOTECH_OK;
    }
    const int restored = UI_ScreenOpen(from);
    return restored != MOTECH_OK ? restored : opened;
}

/**
 * Leaves the mode page for Player Select before it, or for the humans and bots when bots play alone. A match that ended leads here
 * too.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int leave_mode(void) {
    Setup_Release();
    const int closed = UI_ScreenClose(MATCH_SCREEN_MODE);
    return closed != MOTECH_OK ? closed : G_PlayerFlowBeforeMaps();
}

/**
 * Handles one action of the mode page. Left, right and a press turn the mode and its teams. CONTINUE leads on, and the strap opens the
 * options over the page.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a press on a row the page does not have, or another negative MoTechStatus code.
 */
static int match_mode(const MwuiAction *action) {
    if (goes_back(action)) {
        return leave_mode();
    }
    if (action->kind == MWUI_ACT_ADJUST) {
        return action->id == MATCH_ROW_SIDES ? Setup_TurnSides() : Setup_TurnMode(action->delta);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    switch (action->id) {
    case MATCH_ROW_MODE:
        return Setup_TurnMode(1);
    case MATCH_ROW_SIDES:
        return Setup_TurnSides();
    case MATCH_ROW_CONTINUE:
        return lead_on(MATCH_SCREEN_MODE, open_maps);
    case MATCH_ROW_STRAP:
        return UI_ScreenOpen(PAUSE_PAGE_OPTIONS);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}

/** Sets the match to the choice and leads on to character select. */
static int start_choice(void) {
    const int status = Setup_Confirm();
    return status != MOTECH_OK ? status : lead_on(MATCH_SCREEN_MAPS, G_MenuOpenCharacterSelect);
}

/** Leaves the map page for the mode page before it. The mode and the arena stay. */
static int leave_maps(void) {
    const int closed = UI_ScreenClose(MATCH_SCREEN_MAPS);
    return closed != MOTECH_OK ? closed : UI_ScreenOpen(MATCH_SCREEN_MODE);
}

/**
 * Handles one action of the map page. The cursor chooses the entry it stands on, so the window shows it, and a press leads on to
 * character select. The wheel scrolls the arenas and the strap opens the options over the page, and the entry stays.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int match_maps(const MwuiAction *action) {
    const bool pressed = action->kind == MWUI_ACT_ACTIVATE, moved = action->kind == MWUI_ACT_FOCUS;
    if (goes_back(action)) {
        return leave_maps();
    }
    if (action->kind == MWUI_ACT_PAGE) {
        UI_MatchMapScroll(action->delta);
        return MOTECH_OK;
    }
    if (action->id == MATCH_ROW_STRAP) {
        return pressed ? UI_ScreenOpen(PAUSE_PAGE_OPTIONS) : MOTECH_OK;
    }
    const bool aside = action->id == 0, chooses = pressed || moved;
    if (aside || !chooses) {
        return pressed ? start_choice() : MOTECH_OK;
    }
    const int status = Setup_Choose(action->id);
    return status == MOTECH_OK && pressed ? start_choice() : status;
}

int G_MenuOpenMatchOptions(void) {
    return MatchOptions_Open();
}

/**
 * Leaves the match options for the weapons before them, or for bots alone for their characters.
 * @return MOTECH_OK or the first failing status.
 */
static int match_options_back(void) {
    const int closed = UI_ScreenClose(MATCH_SCREEN_OPTIONS);
    if (closed != MOTECH_OK) {
        return closed;
    }
    if (Match_StateGet()->count.humans == 0) {
        return G_MenuOpenCharacterSelect();
    }
    const int begun = Equip_BeginSelection();
    return begun != MOTECH_OK ? begun : UI_ScreenOpen(UI_SELECT_OWNER_EQUIPMENT);
}

/**
 * Handles one action of the match options screen (21).
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int match_options(const MwuiAction *action) {
    if (goes_back(action)) {
        return match_options_back();
    }
    if (action->kind == MWUI_ACT_ADJUST) {
        return MatchOptions_Step(action->id, action->delta);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    if (action->id != MATCH_ROW_START) {
        return MatchOptions_Step(action->id, 1);
    }
    MatchOptions_SeatBots();
    return G_PauseOpenMatchStart();
}

/**
 * Handles the actions of the mode, map, match options and multiplayer screens.
 * @param owner Screen owner identifier of the match setup slice.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a null action, or MOTECH_ERR_NOT_FOUND for an owner or row this slice lacks.
 */
int G_MenuMatchAction(int owner, const MwuiAction *action) {
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    switch (owner) {
    case MATCH_SCREEN_MODE:
        return match_mode(action);
    case MATCH_SCREEN_MAPS:
        return match_maps(action);
    case MATCH_SCREEN_OPTIONS:
        return match_options(action);
    case MATCH_SCREEN_MULTIPLAYER:
        return match_multiplayer(action);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}
