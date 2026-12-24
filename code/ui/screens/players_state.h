/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shared page state and node ids of the Player Options pages.
 *
 * Player Options opens Select Players, Player Settings, Game Bindings and Input Devices, and Game Bindings opens the reset
 * confirmation. The page state names the player, the bindings tab, the device and the running capture, and the game side
 * action handler reads and moves it through this header.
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
    PLAYERS_SCREEN_HUB = 5,
    PLAYERS_SCREEN_BINDINGS = 20003,
    PLAYERS_SCREEN_RESET = 20013,
    PLAYERS_SCREEN_SELECT = 20022,
    PLAYERS_SCREEN_DEVICES = 20023,
    PLAYERS_SCREEN_SETTINGS = 20031
};

/** Node ids. Each id is unique inside one screen and nonzero for a focusable row. */
enum {
    PLAYERS_ID_PLAYER = 1,
    PLAYERS_ID_SELECT,
    PLAYERS_ID_SETTINGS,
    PLAYERS_ID_BINDINGS,
    PLAYERS_ID_DEVICES,
    PLAYERS_ID_PLUGGED,
    PLAYERS_ID_INPUT,
    PLAYERS_ID_REFRESH,
    PLAYERS_ID_HUD,
    PLAYERS_ID_DEVICE,
    PLAYERS_ID_VIBRATE,
    PLAYERS_ID_TABS,
    PLAYERS_ID_RESET,
    PLAYERS_ID_YES,
    PLAYERS_ID_NO,
    PLAYERS_ID_BACK,
    PLAYERS_ID_ROW_FIRST = 100 /* row n of Input Devices is this plus n, cell s of bindings row n is this plus 2 n plus s */
};

/** The keys a bindings row shows: the primary and the secondary one. */
enum { PLAYERS_SLOTS = 2 };

/** The widths of the pages in design units. The gamepad page asks for more room, so its longest slider label, its level and
 * its track stand side by side. */
#define PLAYERS_HUB_PANEL_W 220.0f
#define PLAYERS_SELECT_PANEL_W 244.0f
#define PLAYERS_PAD_PANEL_W 250.0f

/** What a device row edits when it is no tuning cvar: the confirm button layout of the seat. */
enum { PLAYERS_TUNE_LAYOUT = -2 };

/** The device the Input Devices page shows. */
typedef enum PlayersDevice { PLAYERS_DEVICE_NONE, PLAYERS_DEVICE_KEYBOARD, PLAYERS_DEVICE_PAD } PlayersDevice;

/**
 * Gives the screen definition of one owner of this slice.
 * @param owner A PLAYERS_SCREEN value.
 * @return The definition, or nullptr for an owner this slice does not own or before UI_ScreensPlayers ran.
 */
const UI_ScreenDef *Players_ScreenDef(int owner);

/**
 * Starts a visit of a page under Player Options: the first bindings tab and the first device show, and the players and
 * their inputs hold still while a match runs.
 * @param in_match True when a paused match stands behind the menu.
 */
void Players_PageEnter(bool in_match);

/**
 * Gives the player the pages edit.
 * @return A zero based player.
 */
int Players_Player(void);

/**
 * Turns the player a page shows to the next one the page offers, around the ends. Select Players offers a player while the
 * one below is plugged in, Game Bindings offers the players plugged in, and the other pages offer all four.
 * @param owner The screen that is up.
 * @param delta Minus one or one.
 */
void Players_PlayerTurn(int owner, int delta);

/**
 * Plugs the player in on a free pad, or out.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for the first player or inside a match, or the refusal of the pad.
 */
int Players_PlugTurn(void);

/**
 * Turns the input of the player to the next connected one.
 * @param delta Minus one or one.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND when there is no other input, MOTECH_ERR_INVALID inside a match, or the refusal
 * of the pad.
 */
int Players_InputTurn(int delta);

/**
 * Opens every connected pad no player holds.
 */
void Players_InputsRefresh(void);

/**
 * Turns the HUD layout of the player between the corners and the centre.
 * @return MOTECH_OK, or the refusal of the cvar.
 */
int Players_HudTurn(void);

/**
 * Gives the device the Input Devices page shows for the player. It changes when the page is entered, built or turned, never
 * between, so the rows on show keep their words when a pad leaves.
 * @return The device, PLAYERS_DEVICE_NONE for a player with none.
 */
PlayersDevice Players_Device(void);

/**
 * Turns the Input Devices page to the other device of a player with two.
 */
void Players_DeviceTurn(void);

/**
 * Rumbles the pad of the player once.
 * @return MOTECH_OK, or the refusal of the pad.
 */
int Players_VibrationTest(void);

/**
 * Counts the setting rows of the device on show.
 * @return The number of rows, 0 for no device.
 */
int Players_DeviceRows(void);

/**
 * Names the tuning row a setting row of the device on show edits.
 * @param row Zero based row.
 * @return An IN_Tune value, PLAYERS_TUNE_LAYOUT for the confirm button, or -1 for a row out of range.
 */
int Players_DeviceTune(int row);

/**
 * Turns one setting row of the device on show by its step. A step past the top starts again at the bottom, a step past the
 * bottom stays there, and a choice goes around both ends.
 * @param row Zero based row.
 * @param delta Minus one or one.
 * @return True when the setting took the value, false and the reason in UI_BindingError otherwise.
 */
bool Players_DeviceAdjust(int row, int delta);

/**
 * Gives the bindings tab on show.
 * @return An IN_BindCategory value.
 */
int Players_Category(void);

/**
 * Turns the bindings tab by one, around the ends.
 * @param delta Minus one or one.
 */
void Players_CategoryTurn(int delta);

/**
 * Names the key a cell of the bindings tab on show holds, for the kind of device the player last used.
 * @param row Zero based row.
 * @param slot 0 for the primary key, 1 for the secondary one.
 * @return A MoTech key name, or nullptr for a cell with no key.
 */
const char *Players_CellKey(int row, int slot);

/**
 * Tells whether a key capture is waiting for a key.
 * @return True while the capture runs.
 */
bool Players_Capturing(void);

/**
 * Starts the capture for a cell of the bindings tab on show. The caught key takes the place of the key of the cell.
 * @param row Zero based row.
 * @param slot 0 for the primary key, 1 for the secondary one.
 * @return True when the capture started, false for a cell the tab does not have or while another capture runs.
 */
bool Players_CaptureCell(int row, int slot);

/**
 * Applies the key a running capture caught.
 */
void Players_CapturePoll(void);

/**
 * Ends a running capture without a bind.
 */
void Players_CaptureCancel(void);

#ifdef __cplusplus
}
#endif

#endif
