/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shared page state and node ids of the Controls pages.
 *
 * Controls opens Controllers, Key Bindings, Mouse and Keyboard and Gamepad, and Key Bindings opens the reset confirmation. The
 * page state names the player, the bindings tab, the device, the controller and the running capture, and the game side action
 * handler reads and moves it through this header.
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
    PLAYERS_SCREEN_KEYBOARD = 20023,
    PLAYERS_SCREEN_GAMEPAD = 20024
};

/** Node ids. Each id is unique inside one screen and nonzero for a focusable row. */
enum {
    PLAYERS_ID_PLAYER = 1,
    PLAYERS_ID_SELECT = 2,
    PLAYERS_ID_BINDINGS = 3,
    PLAYERS_ID_KEYBOARD = 4,
    PLAYERS_ID_PLUGGED = 5,
    PLAYERS_ID_INPUT = 6,
    PLAYERS_ID_REFRESH = 7,
    PLAYERS_ID_PAD = 8,
    PLAYERS_ID_VIBRATE = 9,
    PLAYERS_ID_TABS = 10,
    PLAYERS_ID_RESET = 11,
    PLAYERS_ID_YES = 12,
    PLAYERS_ID_NO = 13,
    PLAYERS_ID_BACK = 14,
    PLAYERS_ID_GAMEPAD = 15,
    PLAYERS_ID_PAD_TABS = 16,
    PLAYERS_ID_APPLY = 17,
    PLAYERS_ID_ROW_FIRST = 100 /* row n of a device page is this plus n, cell s of bindings row n is this plus 2 n plus s */
};

/** The keys a bindings row shows: the primary and the secondary one. */
enum { PLAYERS_SLOTS = 2 };

/** What a device row edits when it is no tuning cvar: the confirm button layout of the seat. */
enum { PLAYERS_TUNE_LAYOUT = -2 };

/** The device whose settings a device page shows. */
typedef enum PlayersDevice { PLAYERS_DEVICE_KEYBOARD, PLAYERS_DEVICE_PAD } PlayersDevice;

/**
 * Gives the screen definition of one owner of this slice.
 * @param owner A PLAYERS_SCREEN value.
 * @return The definition, or nullptr for an owner this slice does not own or before UI_ScreensPlayers ran.
 */
const UI_ScreenDef *Players_ScreenDef(int owner);

/**
 * Starts a visit of a page under Controls: the first bindings tab and the first controller show, and the players and
 * their inputs hold still while a match runs.
 * @param in_match True when a paused match stands behind the menu.
 */
void Players_PageEnter(bool in_match);

/**
 * Follows the controllers that are plugged in and pulled while the hub or the Gamepad page stands open. The hub greys its
 * Gamepad row while none is connected. The Gamepad page goes to the first controller when the one it edits is pulled, and
 * closes as by Back when the last one is. The game calls it once an engine tick.
 * @return MOTECH_OK, or the refusal of the refresh or of the close.
 */
int Players_Step(void);

/**
 * Gives the player that Controllers and Key Bindings show.
 * @return A zero based player.
 */
int Players_Player(void);

/**
 * Turns the player a page shows to the next one the page offers, around the ends. Controllers offers a player while the
 * one below is plugged in, and Key Bindings offers the players plugged in.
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
 * Gives the device whose settings show. It changes when a device page is built, never between, so the rows on show keep
 * their words when a pad leaves.
 * @return The device.
 */
PlayersDevice Players_Device(void);

/**
 * Gives the seat whose settings show.
 * @return The zero based seat of the controller on show, or the first one, which has the keyboard and the mouse.
 */
int Players_DeviceSeat(void);

/**
 * Turns the Gamepad page to the next connected controller, around the ends. With none connected nothing turns.
 * @param delta Minus one or one.
 */
void Players_PadTurn(int delta);

/**
 * Gives every other connected controller the settings of the one on show: each row of both tabs, the confirm button included.
 * @return True when every setting was taken, false and the reason in UI_BindingError otherwise.
 */
bool Players_PadApply(void);

/**
 * Rumbles the controller on show once.
 * @return MOTECH_OK, or the refusal of the pad.
 */
int Players_VibrationTest(void);

/**
 * Counts the setting rows of the device on show.
 * @return The number of rows.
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
 * Turns the Gamepad page to its other tab: the sticks, or the triggers and the rumble.
 */
void Players_PadTabTurn(void);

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
