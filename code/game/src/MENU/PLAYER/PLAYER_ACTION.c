/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Game side actions of the Player Options pages.
 *
 * Screens 5, 20003, 20013, 20022, 20023 and 20031. The hub opens its four pages over itself and Game Bindings opens the
 * reset confirmation, so the screen stack holds the way back from the main menu and from a paused match alike. The stack
 * sounds the open and close cues.
 */
#include <stdio.h>

#include "PORT/MENU_SEAM.H"
#include "motech/status.h"
#include "ui/binding_menu.h"
#include "ui/screens/players_state.h"

/**
 * Handles a press of a row of the Player Options hub.
 * @param id The node id pressed.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int hub(int id)
{
    int page;
    switch (id) {
    case PLAYERS_ID_SELECT: page = PLAYERS_SCREEN_SELECT; break;
    case PLAYERS_ID_SETTINGS: page = PLAYERS_SCREEN_SETTINGS; break;
    case PLAYERS_ID_BINDINGS: page = PLAYERS_SCREEN_BINDINGS; break;
    case PLAYERS_ID_DEVICES: page = PLAYERS_SCREEN_DEVICES; break;
    default: return MOTECH_ERR_NOT_FOUND;
    }
    Players_PageEnter(G_MatchPaused());
    return UI_ScreenOpen(page);
}

/**
 * Shows the new state of a page after an edit.
 * @param owner The screen that is up.
 * @param status The status of the edit. No other input to turn to is no fault: the page stays as it is.
 * @return MOTECH_OK, or the refusal of the edit or of the refresh.
 */
static int show(int owner, int status)
{
    const int drawn = UI_ScreenRefresh(owner);
    return status != MOTECH_OK && status != MOTECH_ERR_NOT_FOUND ? status : drawn;
}

/**
 * Handles a press or a turn of a row of the Select Players page.
 * @param id The node id.
 * @param delta Minus one or one for a turn, zero for a press.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int select_players(int id, int delta)
{
    switch (id) {
    case PLAYERS_ID_PLUGGED: return show(PLAYERS_SCREEN_SELECT, Players_PlugTurn());
    case PLAYERS_ID_INPUT: return show(PLAYERS_SCREEN_SELECT, Players_InputTurn(delta < 0 ? -1 : 1));
    case PLAYERS_ID_REFRESH:
        Players_InputsRefresh();
        return UI_ScreenRefresh(PLAYERS_SCREEN_SELECT);
    default: return MOTECH_ERR_NOT_FOUND;
    }
}

/**
 * Handles a press or a turn of a row of the Input Devices page.
 * @param id The node id.
 * @param delta Minus one or one for a turn, zero for a press.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a refused value, or another negative MoTechStatus.
 */
static int devices(int id, int delta)
{
    if (id == PLAYERS_ID_DEVICE) {
        Players_DeviceTurn();
        return UI_ScreenRefresh(PLAYERS_SCREEN_DEVICES);
    }
    if (id == PLAYERS_ID_VIBRATE)
        return Players_VibrationTest();
    const int row = id - PLAYERS_ID_ROW_FIRST;
    if (row < 0 || row >= Players_DeviceRows())
        return MOTECH_ERR_NOT_FOUND;
    if (!Players_DeviceAdjust(row, delta < 0 ? -1 : 1)) {
        fprintf(stderr, "players menu setting %d of player %d refused: %s\n", row + 1, Players_Player() + 1, UI_BindingError());
        return MOTECH_ERR_INVALID;
    }
    return MOTECH_OK;
}

/**
 * Handles a press or a turn of a row of the Game Bindings page.
 * @param id The node id.
 * @param delta Minus one or one for a turn, zero for a press.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a capture that does not start, or another negative MoTechStatus.
 */
static int bindings(int id, int delta)
{
    if (id == PLAYERS_ID_TABS) {
        Players_CategoryTurn(delta < 0 ? -1 : 1);
        return UI_ScreenRefresh(PLAYERS_SCREEN_BINDINGS);
    }
    if (id == PLAYERS_ID_RESET)
        return UI_ScreenOpen(PLAYERS_SCREEN_RESET);
    if (id < PLAYERS_ID_ROW_FIRST)
        return MOTECH_ERR_NOT_FOUND;
    const int cell = id - PLAYERS_ID_ROW_FIRST;
    return Players_CaptureCell(cell / PLAYERS_SLOTS, cell % PLAYERS_SLOTS) ? MOTECH_OK : MOTECH_ERR_INVALID;
}

/**
 * Handles a press of the reset confirmation.
 * @param id The node id pressed.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when the factory binds were refused.
 */
static int reset(int id)
{
    if (id != PLAYERS_ID_YES && id != PLAYERS_ID_NO)
        return MOTECH_ERR_NOT_FOUND;
    if (id == PLAYERS_ID_YES && !UI_BindingReset()) {
        fprintf(stderr, "players menu reset refused: %s\n", UI_BindingError());
        return MOTECH_ERR_INVALID;
    }
    return UI_ScreenClose(PLAYERS_SCREEN_RESET);
}

/**
 * Handles the actions of the Player Options pages.
 * @param owner Screen owner identifier from screens.h, one of 5, 20003, 20013, 20022, 20023 or 20031.
 * @param action Solved menu action from UI_ScreenInput.
 * @return MOTECH_OK on handling, MOTECH_ERR_INVALID for a refused edit, or MOTECH_ERR_NOT_FOUND for an owner or row
 * this slice does not have.
 */
int G_MenuPlayersAction(int owner, const MwuiAction *action)
{
    if (!action)
        return MOTECH_ERR_INVALID;
    int delta = 0;
    switch (action->kind) {
    case MWUI_ACT_NONE:
    case MWUI_ACT_FOCUS: return MOTECH_OK; /* the input raises the one list cursor cue */
    case MWUI_ACT_BACK: Players_CaptureCancel(); return UI_ScreenClose(owner);
    case MWUI_ACT_ADJUST: delta = action->delta < 0 ? -1 : 1; break;
    case MWUI_ACT_ACTIVATE: break;
    default: return MOTECH_ERR_INVALID;
    }
    if (Players_Capturing())
        return MOTECH_OK; /* the next press belongs to the capture */
    if (action->id == PLAYERS_ID_BACK)
        return UI_ScreenClose(owner);
    if (action->id == PLAYERS_ID_PLAYER && owner != PLAYERS_SCREEN_HUB && owner != PLAYERS_SCREEN_RESET) {
        Players_PlayerTurn(owner, delta < 0 ? -1 : 1);
        return UI_ScreenRefresh(owner);
    }
    switch (owner) {
    case PLAYERS_SCREEN_HUB: return hub(action->id);
    case PLAYERS_SCREEN_SELECT: return select_players(action->id, delta);
    case PLAYERS_SCREEN_SETTINGS:
        return action->id == PLAYERS_ID_HUD ? Players_HudTurn() : MOTECH_ERR_NOT_FOUND;
    case PLAYERS_SCREEN_BINDINGS: return bindings(action->id, delta);
    case PLAYERS_SCREEN_RESET: return reset(action->id);
    case PLAYERS_SCREEN_DEVICES: return devices(action->id, delta);
    default: return MOTECH_ERR_NOT_FOUND;
    }
}
