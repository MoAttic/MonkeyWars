/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Routes scenario, arena, match options, multiplayer and quickmatch setup screen actions.
 */
#include "MATCH_INTERNAL.h"
#include "PORT/MENU_SEAM.H"
#include "PORT/SCREEN_SWITCH.H"
#include "PORT/TEAM_ASSIGN.H"
#include "motech/status.h"
#include "ui/screens/mode_words.h"
#include "ui/screens/pause_ids.h"
#include "ui/screens/team_select.h"
#include "ui/ui_screen.h"

extern void Frontend_StartQuickmatchPlayers(int humans);

/**
 * Tells whether an action leaves a setup screen: the back button or a press on its back row.
 * @param action Solved menu action.
 * @return true when it does.
 */
static bool goes_back(const MwuiAction *action) {
    const bool pressed = action->kind == MWUI_ACT_ACTIVATE && action->id == MATCH_ROW_BACK;
    return pressed || action->kind == MWUI_ACT_BACK;
}

/**
 * Handles one action of the multiplayer screen (20018).
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int match_multiplayer(const MwuiAction *action) {
    if (goes_back(action)) {
        return UI_ScreenClose(MATCH_SCREEN_MULTIPLAYER);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    switch (action->id) {
    case MATCH_ROW_VERSUS:
        return UI_ScreenOpen(MATCH_SCREEN_PLAYERS);
    case MATCH_ROW_QUICKMATCH:
        return UI_ScreenOpen(MATCH_SCREEN_QUICKMATCH);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}

/**
 * Handles one action of the multiplayer player count screen (26).
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int match_players(const MwuiAction *action) {
    if (goes_back(action)) {
        return UI_ScreenClose(MATCH_SCREEN_PLAYERS);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    if (action->id < MATCH_ROW_PLAYERS_1 || action->id > MATCH_ROW_PLAYERS_4) {
        return MOTECH_ERR_NOT_FOUND;
    }
    return PlayerCount_OpenCharacterSelect(action->id - MATCH_ROW_PLAYERS_1 + 1);
}

/**
 * Handles one action of the quickmatch player count screen (20027).
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int match_quickmatch(const MwuiAction *action) {
    if (goes_back(action)) {
        return UI_ScreenClose(MATCH_SCREEN_QUICKMATCH);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    if (action->id < MATCH_ROW_HUMANS_1 || action->id > MATCH_ROW_FOUR_BOTS) {
        return MOTECH_ERR_NOT_FOUND;
    }
    int status = UI_ScreenClose(MATCH_SCREEN_QUICKMATCH);
    if (status != MOTECH_OK) {
        return status;
    }
    /* FOUR BOTS seats no human. */
    Frontend_StartQuickmatchPlayers(action->id == MATCH_ROW_FOUR_BOTS ? 0 : action->id - MATCH_ROW_HUMANS_1 + 1);
    return MOTECH_OK;
}

/**
 * Leaves the scenario and arena screen (20). A match that ended leaves no page under it, and character select opens then.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int match_scenario_back(void) {
    Setup_Release();
    const int closed = UI_ScreenClose(MATCH_SCREEN_SCENARIO);
    return closed != MOTECH_OK || UI_ScreenTop(UI_LAYER_MENU) >= 0 ? closed : G_MenuOpenCharacterSelect();
}

/**
 * Handles one action of the scenario and arena screen (20).
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int match_scenario(const MwuiAction *action) {
    if (goes_back(action)) {
        return match_scenario_back();
    }
    if (action->kind == MWUI_ACT_FOCUS) {
        /* The cursor chooses the arena it stands on. On the strap, or on no row, the arena stays. */
        return action->id >= MATCH_ROW_ENTRY ? Setup_Choose(action->id) : MOTECH_OK;
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    if (action->id != MATCH_ROW_CONFIRM) {
        const int chosen = Setup_Choose(action->id);
        if (chosen != MOTECH_OK) {
            return chosen;
        }
    }
    if (Match_StateGet()->category == MATCH_CATEGORY_PACK) {
        return UI_ScreenOpen(MATCH_SCREEN_MODES);
    }
    const int status = Setup_Confirm();
    return status != MOTECH_OK ? status : MatchOptions_Open();
}

/**
 * Handles one action of the mode page of a pack arena. The cursor chooses the mode it stands on, as on the arena page.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int match_modes(const MwuiAction *action) {
    if (goes_back(action)) {
        return UI_ScreenClose(MATCH_SCREEN_MODES);
    }
    if (action->kind == MWUI_ACT_FOCUS) {
        return action->id >= MATCH_ROW_KIND ? Setup_ChooseKind(action->id) : MOTECH_OK;
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    int status = Setup_ChooseKind(action->id);
    if (status == MOTECH_OK) {
        status = Setup_Confirm();
    }
    return status != MOTECH_OK ? status : MatchOptions_Open();
}

/**
 * Handles one action of the match options screen (21).
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int match_options(const MwuiAction *action) {
    if (goes_back(action)) {
        return UI_ScreenClose(MATCH_SCREEN_OPTIONS);
    }
    if (action->kind == MWUI_ACT_ADJUST) {
        return MatchOptions_Step(action->id, action->delta);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    if (action->id == MATCH_ROW_BOT_CONFIG) {
        return Match_StateGet()->options.bots > 0 ? G_MenuOpenBotConfiguration() : MOTECH_OK;
    }
    const MatchOptions *options = &Match_StateGet()->options;
    if (action->id == MATCH_ROW_TEAMS) { /* without teams there is nothing to choose */
        return options->teams > 0 ? G_TeamSelectOpen(ModeWords(options->mode)) : MOTECH_OK;
    }
    if (action->id != MATCH_ROW_START) {
        return MatchOptions_Step(action->id, 1);
    }
    if (options->one_holds_all) {
        return MOTECH_OK; /* the row refuses */
    }
    MatchOptions_SeatBots();
    return G_PauseOpenMatchStart();
}

/**
 * Handles one action of the TEAMS page. The match options under it show the teams as they are when it closes.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int match_teams(const MwuiAction *action) {
    const int status = G_TeamSelectAction(action);
    MatchOptions *options = &Match_StateGet()->options;
    options->one_holds_all = options->team_row && TeamAssign_OneHoldsAll(G_Teams());
    return status;
}

/**
 * Handles scenario, arena, mode page, match options, teams, multiplayer, and quickmatch setup actions.
 * @param owner Screen owner identifier of the match setup slice.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a null action, or MOTECH_ERR_NOT_FOUND for an owner or row this slice lacks.
 */
int G_MenuMatchAction(int owner, const MwuiAction *action) {
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    switch (owner) {
    case MATCH_SCREEN_SCENARIO:
        return match_scenario(action);
    case MATCH_SCREEN_MODES:
        return match_modes(action);
    case MATCH_SCREEN_OPTIONS:
        return match_options(action);
    case MATCH_SCREEN_PLAYERS:
        return match_players(action);
    case MATCH_SCREEN_MULTIPLAYER:
        return match_multiplayer(action);
    case MATCH_SCREEN_QUICKMATCH:
        return match_quickmatch(action);
    case TEAM_SELECT_OWNER:
        return match_teams(action);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}
