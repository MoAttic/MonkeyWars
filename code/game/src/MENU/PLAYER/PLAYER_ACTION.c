/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Game side actions of the player, bindings, input device and assignment screens.
 *
 * Screens 5, 20003, 20004, 20013, 20017, 20022, 20023 and 20031. A row press moves the page state of the screens, edits
 * the config binds through the binding editor, or opens the next page. Sounds play through the native audio events.
 */
#include <stdio.h>

#include "PORT/MENU_SEAM.H"
#include "audio/s_events.h"
#include "motech/status.h"
#include "ui/binding_menu.h"
#include "ui/screens/players_state.h"

/** Cue ids of the menu sounds in data/audio/cues.json. */
enum { PLAYERS_CUE_OPEN = 3704, PLAYERS_CUE_CLOSE = 3705, PLAYERS_CUE_MOVE = 3713 };

/** Pages a back press can return to, innermost last. */
enum { RETURN_DEPTH = 4 };

static int returns[RETURN_DEPTH];
static int return_count;

/**
 * Plays one menu cue and reports a refusal on the host log stream.
 * @param cue A PLAYERS_CUE value.
 */
static void cue_play(uint32_t cue)
{
    const S_EventSource source = {.gain = 1.0f, .pitch = 1.0f, .player = -1, .spatial = false};
    const int status = S_EventPlay(cue, &source, nullptr);
    if (status < 0)
        fprintf(stderr, "players menu cue %u refused: %s\n", cue, motech_status_name(status));
}

/**
 * Opens a page from the page that is up and remembers the way back.
 * @param owner The screen that is up.
 * @param next The screen to open.
 * @return MOTECH_OK or the status of the screen calls.
 */
static int go(int owner, int next)
{
    if (return_count == RETURN_DEPTH)
        return MOTECH_ERR_INVALID;
    int status = UI_ScreenClose(owner);
    if (status < 0)
        return status;
    returns[return_count++] = owner;
    status = UI_ScreenOpen(next);
    if (status >= 0)
        cue_play(PLAYERS_CUE_OPEN);
    return status;
}

/**
 * Leaves a page, to the page that opened it or to nothing.
 * @param owner The screen that is up.
 * @return MOTECH_OK or the status of the screen calls.
 */
static int leave(int owner)
{
    Players_CaptureCancel();
    int status = UI_ScreenClose(owner);
    if (status < 0)
        return status;
    cue_play(PLAYERS_CUE_CLOSE);
    if (return_count == 0)
        return MOTECH_OK;
    return UI_ScreenOpen(returns[--return_count]);
}

/**
 * Handles a press of a row of a hub page, the Player and Player Settings screens.
 * @param owner The screen that is up.
 * @param id The node id pressed.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int hub(int owner, int id)
{
    switch (id) {
    case PLAYERS_ID_PLAYER:
        Players_PlayerNext();
        return UI_ScreenRefresh(owner);
    case PLAYERS_ID_BINDINGS: return go(owner, PLAYERS_SCREEN_BINDINGS);
    case PLAYERS_ID_MENU_BINDINGS: return go(owner, PLAYERS_SCREEN_MENU_BINDINGS);
    case PLAYERS_ID_OPTIONS: return go(owner, PLAYERS_SCREEN_OPTIONS);
    case PLAYERS_ID_DEVICES: return go(owner, PLAYERS_SCREEN_DEVICES);
    case PLAYERS_ID_RESET: return owner == PLAYERS_SCREEN_SETTINGS ? go(owner, PLAYERS_SCREEN_RESET) : MOTECH_ERR_NOT_FOUND;
    case PLAYERS_ID_BACK: return leave(owner);
    default: return MOTECH_ERR_NOT_FOUND;
    }
}

/**
 * Handles a press of a row of the Bindings or Menu Bindings screen.
 * @param owner The screen that is up.
 * @param id The node id pressed.
 * @param delta Minus one or one for a left or right turn of the tabs or the player, zero for a press.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int list(int owner, int id, int delta)
{
    if (id == PLAYERS_ID_BACK)
        return leave(owner);
    if (Players_Capturing())
        return MOTECH_OK;
    if (id == PLAYERS_ID_PLAYER && owner == PLAYERS_SCREEN_BINDINGS) {
        Players_PlayerNext();
        return UI_ScreenRefresh(owner);
    }
    if (id == PLAYERS_ID_TABS && owner == PLAYERS_SCREEN_BINDINGS) {
        Players_CategoryTurn(delta ? delta : 1);
        return UI_ScreenRefresh(owner);
    }
    if (id == PLAYERS_ID_RESET && owner == PLAYERS_SCREEN_BINDINGS)
        return go(owner, PLAYERS_SCREEN_RESET);
    if (id >= PLAYERS_ID_ROW_FIRST && delta == 0)
        return Players_CaptureRow(owner, id - PLAYERS_ID_ROW_FIRST) ? MOTECH_OK : MOTECH_ERR_INVALID;
    return delta ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Handles a press or a turn of a row of the Player Options screen.
 * @param owner The screen that is up.
 * @param id The node id pressed.
 * @param delta Minus one or one for a turn, zero for a press that takes one step up.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when the cvar refused the value.
 */
static int options(int owner, int id, int delta)
{
    if (id == PLAYERS_ID_BACK)
        return leave(owner);
    if (id < PLAYERS_ID_ROW_FIRST || id >= PLAYERS_ID_ROW_FIRST + PLAYERS_OPTION_ROWS)
        return MOTECH_ERR_NOT_FOUND;
    if (!Players_OptionAdjust(id - PLAYERS_ID_ROW_FIRST, delta ? delta : 1)) {
        fprintf(stderr, "players menu option %d of player %d refused: %s\n", id - PLAYERS_ID_ROW_FIRST + 1,
                Players_Player() + 1, UI_BindingError());
        return MOTECH_ERR_INVALID;
    }
    return MOTECH_OK;
}

/**
 * Handles a press of the reset confirmation.
 * @param owner The screen that is up.
 * @param id The node id pressed.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID when the factory binds were refused.
 */
static int reset(int owner, int id)
{
    if (id == PLAYERS_ID_YES && !UI_BindingReset()) {
        fprintf(stderr, "players menu reset refused: %s\n", UI_BindingError());
        return MOTECH_ERR_INVALID;
    }
    if (id != PLAYERS_ID_YES && id != PLAYERS_ID_NO && id != PLAYERS_ID_BACK)
        return MOTECH_ERR_NOT_FOUND;
    return leave(owner);
}

/**
 * Handles a press of the input device list or the assignment page.
 * @param owner The screen that is up.
 * @param id The node id pressed.
 * @return MOTECH_OK or a negative MoTechStatus.
 */
static int devices(int owner, int id)
{
    if (id == PLAYERS_ID_BACK)
        return leave(owner);
    if (owner == PLAYERS_SCREEN_DEVICES) {
        if (id < PLAYERS_ID_ROW_FIRST || !Players_PlayerSet(id - PLAYERS_ID_ROW_FIRST))
            return MOTECH_ERR_NOT_FOUND;
        return go(owner, PLAYERS_SCREEN_ASSIGN);
    }
    switch (id) {
    case PLAYERS_ID_PLAYER:
        Players_PlayerNext();
        return UI_ScreenRefresh(owner);
    case PLAYERS_ID_BINDINGS: return go(owner, PLAYERS_SCREEN_BINDINGS);
    case PLAYERS_ID_OPTIONS: return go(owner, PLAYERS_SCREEN_OPTIONS);
    default: return MOTECH_ERR_NOT_FOUND;
    }
}

/**
 * Handles player, bindings, input device and assignment actions.
 * @param owner Screen owner identifier from screens.h, one of 5, 20003, 20004, 20013, 20017, 20022, 20023 or 20031.
 * @param action Solved menu action from UI_ScreenInput.
 * @return MOTECH_OK on handling, MOTECH_ERR_INVALID for a refused edit, or MOTECH_ERR_NOT_FOUND for an owner or row
 * this slice does not have.
 */
int G_MenuPlayersAction(int owner, const MwuiAction *action)
{
    if (!action)
        return MOTECH_ERR_INVALID;
    int id = action->id;
    int delta = 0;
    switch (action->kind) {
    case MWUI_ACT_NONE: return MOTECH_OK;
    case MWUI_ACT_FOCUS:
        cue_play(PLAYERS_CUE_MOVE);
        return MOTECH_OK;
    case MWUI_ACT_BACK:
        id = owner == PLAYERS_SCREEN_RESET ? PLAYERS_ID_NO : PLAYERS_ID_BACK;
        break;
    case MWUI_ACT_ADJUST: delta = action->delta < 0 ? -1 : 1; break;
    case MWUI_ACT_ACTIVATE: break;
    }
    const bool turnable = owner == PLAYERS_SCREEN_BINDINGS || owner == PLAYERS_SCREEN_OPTIONS;
    if (delta != 0 && !turnable && id != PLAYERS_ID_PLAYER)
        return MOTECH_OK;
    switch (owner) {
    case PLAYERS_SCREEN_PLAYER:
    case PLAYERS_SCREEN_SETTINGS: return hub(owner, id);
    case PLAYERS_SCREEN_BINDINGS:
    case PLAYERS_SCREEN_MENU_BINDINGS: return list(owner, id, delta);
    case PLAYERS_SCREEN_OPTIONS: return options(owner, id, delta);
    case PLAYERS_SCREEN_RESET: return reset(owner, id);
    case PLAYERS_SCREEN_DEVICES:
    case PLAYERS_SCREEN_ASSIGN: return devices(owner, id);
    default: return MOTECH_ERR_NOT_FOUND;
    }
}
