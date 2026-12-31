/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The named actions and axes the Input plugin defines on its MoTech input maps.
 *
 * Every player owns the fourteen pad buttons as actions and seven axes, on a map of the own (in_map.h). Digital stick, look
 * and walk binds are axis contributions.
 * A bind in config.cfg names its target as "+p<player>_<name>", for example "bind x +p1_a".
 */
#ifndef IN_ACTIONS_H
#define IN_ACTIONS_H

#include <stddef.h>
#include <stdint.h>

#include "in_players.h"
#include "in_plugin.h"
#include "motech/input.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The bind targets of one player. The first fourteen are map actions, the rest are axis contributions. */
typedef enum IN_Target {
    IN_ACT_A,
    IN_ACT_B,
    IN_ACT_Z,
    IN_ACT_L,
    IN_ACT_R,
    IN_ACT_START,
    IN_ACT_CUP,
    IN_ACT_CDOWN,
    IN_ACT_CLEFT,
    IN_ACT_CRIGHT,
    IN_ACT_DUP,
    IN_ACT_DDOWN,
    IN_ACT_DLEFT,
    IN_ACT_DRIGHT,
    IN_ACT_STICK_UP,
    IN_ACT_STICK_DOWN,
    IN_ACT_STICK_LEFT,
    IN_ACT_STICK_RIGHT,
    IN_ACT_LOOK_UP,
    IN_ACT_LOOK_DOWN,
    IN_ACT_LOOK_LEFT,
    IN_ACT_LOOK_RIGHT,
    IN_ACT_WALK,
    IN_ACT_GAME_COUNT
} IN_Target;

/** The number of map actions, which come before the first axis contribution. */
enum { IN_ACT_BUTTON_COUNT = IN_ACT_STICK_UP };

/** The menu actions, bound as "+menu_<name>". A bind on a pad key counts for the seat of each pad on its own. */
typedef enum IN_MenuTarget {
    IN_MENU_UP,
    IN_MENU_DOWN,
    IN_MENU_LEFT,
    IN_MENU_RIGHT,
    IN_MENU_CONFIRM,
    IN_MENU_BACK,
    IN_MENU_OPTIONS, /* the button on the strap of a console page, C-up on the cartridge's pad */
    IN_MENU_PREV_PAGE, /* a grid that scrolls sideways shifts by a column */
    IN_MENU_NEXT_PAGE,
    IN_MENU_COUNT
} IN_MenuTarget;

/** The axes of one player. The keys that move have axes of their own, so no setting of a gamepad reaches them. */
typedef enum IN_AxisKind {
    IN_AXIS_MOVE_X,
    IN_AXIS_MOVE_Y,
    IN_AXIS_LOOK_X,
    IN_AXIS_LOOK_Y,
    IN_AXIS_KEY_X,
    IN_AXIS_KEY_Y,
    IN_AXIS_WALK,
    IN_AXIS_KIND_COUNT
} IN_AxisKind;

/* Device code layout inside MoTechInputEvent.code and MoTechInputSource.code for the gamepad device. */
enum {
    IN_PAD_BUTTONS = 16,    /* pad0 to pad15: the SDL buttons the controller maps */
    IN_PAD_HALF_AXES = 10,  /* pad16 to pad25: left x-, x+, y-, y+, right x-, x+, y-, y+, left trigger, right trigger */
    IN_PAD_ANALOG_BASE = 0x80, /* 0x80 + SDL axis: the analog value of the axis */
    IN_PAD_SCRIPT_BASE = 0xC0  /* 0xC0 + target: a scripted press from the scenario runner */
};

/* Mouse button codes of the wheel notches, above the eight buttons the config can name. */
enum { IN_CODE_WHEEL_UP = 0x100, IN_CODE_WHEEL_DOWN = 0x101 };

/* The player field of IN_CODE_PAD a pad also uses for the menu actions of its seat: this value plus the zero based seat. */
enum { IN_PAD_MENU_SEAT = 16 };

/* The menu seats: one for each player and, after them, the spare seat of every pad no player holds. It owns no fighter. */
enum { IN_MENU_SEAT_SPARE = IN_PLAYERS, IN_MENU_SEATS };
static_assert((int)IN_MENU_SEATS <= (int)IN_PAD_MENU_SEAT, "no player number reaches the menu seats");

/* The pad key number of the Start button. */
enum { IN_PAD_KEY_START = 5 };

/**
 * Names a game bind target.
 * @param target An IN_Target value below IN_ACT_GAME_COUNT.
 * @return The lowercase name used in bind commands, or nullptr for a value out of range.
 */
const char *IN_TargetName(int target);

/**
 * Names a menu bind target.
 * @param target An IN_MenuTarget value below IN_MENU_COUNT.
 * @return The lowercase name used in bind commands, or nullptr for a value out of range.
 */
const char *IN_MenuTargetName(int target);

/**
 * Formats the bind command of a game target.
 * @param player Zero based player index.
 * @param target An IN_Target value.
 * @param out Destination buffer.
 * @param capacity Size of the buffer in bytes.
 * @return True when the command fit, false for a bad player or target or a short buffer.
 */
bool IN_TargetCommand(int player, int target, char *out, size_t capacity);

/**
 * Formats the bind command of a menu target.
 * @param target An IN_MenuTarget value.
 * @param out Destination buffer.
 * @param capacity Size of the buffer in bytes.
 * @return True when the command fit, false for a bad target or a short buffer.
 */
bool IN_MenuCommand(int target, char *out, size_t capacity);

/** The player value of a menu target from IN_CommandParse. */
enum { IN_PLAYER_MENU = -1, IN_PLAYER_ANY = -2 };

/**
 * Formats the bind command of a game target for the pad of every player, "+a" for example.
 * @param target An IN_Target value.
 * @param out Destination buffer.
 * @param capacity Size of the buffer in bytes.
 * @return True when the command fit, false for a bad target or a short buffer.
 */
bool IN_PadTargetCommand(int target, char *out, size_t capacity);

/**
 * Parses one bind statement into its target.
 * @param command Text such as "+p2_cup", "+cup" (the pad of every player) or "+menu_back".
 * @param player Receives the zero based player, IN_PLAYER_MENU or IN_PLAYER_ANY.
 * @param target Receives the IN_Target or IN_MenuTarget value.
 * @return True when the command names a target of this plugin, false for any other command.
 */
bool IN_CommandParse(const char *command, int *player, int *target);

#ifdef __cplusplus
}
#endif

#endif
