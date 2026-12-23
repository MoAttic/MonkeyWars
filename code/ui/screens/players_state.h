/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shared page state and node ids of the player, bindings and input device screens.
 *
 * The screens are constant trees over the config binds. The page state names the player, the bindings page and the
 * running capture, and the game side action handler reads and moves it through this header.
 */
#ifndef UI_SCREENS_PLAYERS_STATE_H
#define UI_SCREENS_PLAYERS_STATE_H

#include <stdbool.h>

#include "ui/ui_screen.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Screen owner ids of this slice, as listed in screens.h. */
enum {
    PLAYERS_SCREEN_PLAYER = 5,
    PLAYERS_SCREEN_BINDINGS = 20003,
    PLAYERS_SCREEN_OPTIONS = 20004,
    PLAYERS_SCREEN_RESET = 20013,
    PLAYERS_SCREEN_MENU_BINDINGS = 20017,
    PLAYERS_SCREEN_ASSIGN = 20022,
    PLAYERS_SCREEN_DEVICES = 20023,
    PLAYERS_SCREEN_SETTINGS = 20031
};

/** Node ids. Each id is unique inside one screen and nonzero for a focusable row. */
enum {
    PLAYERS_ID_PLAYER = 1,
    PLAYERS_ID_BINDINGS,
    PLAYERS_ID_MENU_BINDINGS,
    PLAYERS_ID_OPTIONS,
    PLAYERS_ID_DEVICES,
    PLAYERS_ID_RESET,
    PLAYERS_ID_ASSIGN,
    PLAYERS_ID_BACK,
    PLAYERS_ID_TABS,
    PLAYERS_ID_YES,
    PLAYERS_ID_NO,
    PLAYERS_ID_ROW_FIRST = 100 /* row n of a list page is PLAYERS_ID_ROW_FIRST + n */
};

/** Rows of the bindings pages, the most any page lists. */
enum { PLAYERS_MAX_ROWS = 8 };

/** Options rows of the Player Options page, in display order. */
enum { PLAYERS_OPTION_ROWS = 10 };

/** The width of the Player Options page in design units: the room its longest slider label, its level and its track ask. */
#define PLAYERS_OPTIONS_PANEL_W 250.0f

/** What Players_OptionTune names for the confirm button row, which edits the confirm layout of the seat and no cvar. */
enum { PLAYERS_OPTION_LAYOUT = -2 };

/**
 * Gives the screen definition of one owner of this slice.
 * @param owner A PLAYERS_SCREEN value.
 * @return The definition, or nullptr for an owner this slice does not own or before UI_ScreensPlayers ran.
 */
const UI_ScreenDef *Players_ScreenDef(int owner);

/**
 * Gives the player the pages edit.
 * @return A zero based player.
 */
int Players_Player(void);

/**
 * Turns the player the pages edit to the next one, wrapping after the last.
 */
void Players_PlayerNext(void);

/**
 * Sets the player the pages edit.
 * @param player Zero based player.
 * @return True when the player exists, false and no change for a player out of range.
 */
bool Players_PlayerSet(int player);

/**
 * Turns one Player Options row by a step.
 * @param row Zero based row below PLAYERS_OPTION_ROWS.
 * @param delta Minus one or one. A choice row flips, a slider row moves a twentieth of its range.
 * @return True when the cvar took the new value, false and the reason in UI_BindingError otherwise.
 */
bool Players_OptionAdjust(int row, int delta);

/**
 * Gives the bindings page shown by the Bindings screen.
 * @return An IN_BindCategory value of the game pages.
 */
int Players_Category(void);

/**
 * Turns the bindings page by one.
 * @param delta Minus one or one. The page wraps inside the game pages.
 */
void Players_CategoryTurn(int delta);

/**
 * Names what the row of a list page binds.
 * @param owner The Bindings or Menu Bindings screen.
 * @param row Zero based row of the page.
 * @return An IN_Target or IN_MenuTarget value, or -1 for a row the page does not list.
 */
int Players_RowTarget(int owner, int row);

/**
 * Names the tuning row that a Player Options row edits.
 * @param row Zero based row below PLAYERS_OPTION_ROWS.
 * @return An IN_Tune value, PLAYERS_OPTION_LAYOUT for the confirm button row, or -1 for a row out of range.
 */
int Players_OptionTune(int row);

/**
 * Tells whether an Options row is a slider rather than a choice.
 * @param row Zero based row below PLAYERS_OPTION_ROWS.
 * @return True for a slider row.
 */
bool Players_OptionIsSlider(int row);

/**
 * Tells whether a key capture is waiting for a key.
 * @return True while the capture runs.
 */
bool Players_Capturing(void);

/**
 * Starts the capture for a row of a bindings page.
 * @param owner The Bindings or Menu Bindings screen.
 * @param row Zero based row of the page.
 * @return True when the capture started.
 */
bool Players_CaptureRow(int owner, int row);

/**
 * Ends a running capture without a bind.
 */
void Players_CaptureCancel(void);

#ifdef __cplusplus
}
#endif

#endif
