/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Routes scenario, arena, match options, multiplayer and quickmatch setup screen actions.
 */
#include "MATCH_INTERNAL.h"
#include "MENU/MENU_MODELS.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/SCREEN_SWITCH.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "ui/screens/pause_ids.h"
#include "ui/ui_screen.h"

extern void Frontend_StartQuickmatchPlayers(int humans);
extern void Stage_StartConfiguredMatch(void);

/**
 * Plays one cue of the match setup screens as a flat event. A run with no audio plays it in silence.
 * @param cue Cue identifier.
 * @return MOTECH_OK or the S_EventPlay error.
 */
int Match_CuePlay(unsigned cue) {
    const S_EventSource source = {.gain = 1.0f, .pitch = 1.0f, .player = -1, .spatial = false};
    const int played = S_EventPlay(cue, &source, nullptr);

    return played == MOTECH_ERR_CONTRACT ? MOTECH_OK : played; /* the answer when no audio plugin runs */
}

/**
 * Handles one action of the multiplayer screen (20018).
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int match_multiplayer(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == MATCH_ROW_BACK)) {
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
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == MATCH_ROW_BACK)) {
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
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == MATCH_ROW_BACK)) {
        return UI_ScreenClose(MATCH_SCREEN_QUICKMATCH);
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    if (action->id < MATCH_ROW_HUMANS_1 || action->id > MATCH_ROW_HUMANS_4) {
        return MOTECH_ERR_NOT_FOUND;
    }
    int status = UI_ScreenClose(MATCH_SCREEN_QUICKMATCH);
    if (status != MOTECH_OK) {
        return status;
    }
    Frontend_StartQuickmatchPlayers(action->id - MATCH_ROW_HUMANS_1 + 1);
    return MOTECH_OK;
}

/**
 * Handles one action of the results overlay of screen 20. Quit ends the overlay and opens the screen the match exit
 * resolves to: the setup page, or the main menu after a Quickmatch.
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int match_results_quit(const MwuiAction *action) {
    if (action->kind != MWUI_ACT_BACK && !(action->kind == MWUI_ACT_ACTIVATE && action->id == MATCH_ROW_RESULTS_QUIT)) {
        return MOTECH_OK;
    }
    Match_ResultsOverlayEnd();
    const int screen = Menu_ResolveMatchExitScreen(MATCH_SCREEN_SCENARIO);
    if (screen == MATCH_SCREEN_SCENARIO) {
        return UI_ScreenRefresh(MATCH_SCREEN_SCENARIO);
    }
    G_ScreenSwitch(screen);
    return MOTECH_OK;
}

/**
 * Handles one action of the scenario and arena screen (20).
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int match_scenario(const MwuiAction *action) {
    if (Match_ResultsOverlayActive()) {
        return match_results_quit(action);
    }
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == MATCH_ROW_BACK)) {
        Setup_Release();
        return UI_ScreenClose(MATCH_SCREEN_SCENARIO);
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
    const int status = Setup_Confirm();
    return status != MOTECH_OK ? status : MatchOptions_Open();
}

/**
 * Handles one action of the match options screen (21).
 * @param action Solved menu action.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int match_options(const MwuiAction *action) {
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && action->id == MATCH_ROW_BACK)) {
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
    if (action->id != MATCH_ROW_START) {
        return MatchOptions_Step(action->id, 1);
    }
    MatchOptions_SeatBots();
    Menu_CloseArenaView();
    Setup_Release();
    Stage_StartConfiguredMatch();
    return MOTECH_OK;
}

/**
 * Handles scenario, arena, multiplayer, and quickmatch setup actions.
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
    case MATCH_SCREEN_OPTIONS:
        return match_options(action);
    case MATCH_SCREEN_PLAYERS:
        return match_players(action);
    case MATCH_SCREEN_MULTIPLAYER:
        return match_multiplayer(action);
    case MATCH_SCREEN_QUICKMATCH:
        return match_quickmatch(action);
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}
