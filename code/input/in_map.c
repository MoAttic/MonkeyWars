/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The input maps of the seats, their actions and axes, and the bind command grammar of the Input plugin.
 */
#include "in_map.h"

#include <stdio.h>
#include <string.h>

static const char *const target_names[IN_ACT_GAME_COUNT] = {
    "a",          "b",          "z",          "l",          "r",         "start",      "cup",       "cdown",
    "cleft",      "cright",     "dup",        "ddown",      "dleft",     "dright",     "stick_up",  "stick_down",
    "stick_left", "stick_right", "look_up",   "look_down",  "look_left", "look_right", "walk"};

static const char *const menu_names[IN_MENU_COUNT] = {"up",   "down",    "left",      "right",    "confirm",
                                                       "back", "options", "prev_page", "next_page"};

static const char *const axis_names[IN_AXIS_KIND_COUNT] = {"move_x", "move_y", "look_x", "look_y",
                                                          "key_x",  "key_y",  "walk"};

/**
 * Names a game bind target.
 * @param target An IN_Target value below IN_ACT_GAME_COUNT.
 * @return The lowercase name used in bind commands, or nullptr for a value out of range.
 */
const char *IN_TargetName(int target)
{
    return target >= 0 && target < IN_ACT_GAME_COUNT ? target_names[target] : nullptr;
}

/**
 * Names a menu bind target.
 * @param target An IN_MenuTarget value below IN_MENU_COUNT.
 * @return The lowercase name used in bind commands, or nullptr for a value out of range.
 */
const char *IN_MenuTargetName(int target)
{
    return target >= 0 && target < IN_MENU_COUNT ? menu_names[target] : nullptr;
}

/**
 * Formats the bind command of a game target.
 * @param player Zero based player index.
 * @param target An IN_Target value.
 * @param out Destination buffer.
 * @param capacity Size of the buffer in bytes.
 * @return True when the command fit, false for a bad player or target or a short buffer.
 */
bool IN_TargetCommand(int player, int target, char *out, size_t capacity)
{
    if (player < 0 || player >= IN_PLAYERS)
        return false;
    if (!out || !IN_TargetName(target))
        return false;
    const int written = snprintf(out, capacity, "+p%d_%s", player + 1, target_names[target]);
    return written > 0 && (size_t)written < capacity;
}

/**
 * Formats the bind command of a menu target.
 * @param target An IN_MenuTarget value.
 * @param out Destination buffer.
 * @param capacity Size of the buffer in bytes.
 * @return True when the command fit, false for a bad target or a short buffer.
 */
bool IN_MenuCommand(int target, char *out, size_t capacity)
{
    if (!out || !IN_MenuTargetName(target))
        return false;
    const int written = snprintf(out, capacity, "+menu_%s", menu_names[target]);
    return written > 0 && (size_t)written < capacity;
}

/** Tells whether a command that starts with + names a player, as +p2 does. */
static bool names_player(const char *command)
{
    static_assert(IN_PLAYERS <= 9, "a bind names its player with one digit");
    return command[1] == 'p' && command[2] >= '1' && command[2] <= '0' + IN_PLAYERS;
}

/**
 * Parses a bind command into its target.
 * @param command Text such as "+p2_cup" or "+menu_back".
 * @param player Receives the zero based player, or -1 for a menu target.
 * @param target Receives the IN_Target or IN_MenuTarget value.
 * @return True when the command names a target of this plugin, false for any other command.
 */
bool IN_CommandParse(const char *command, int *player, int *target)
{
    if (!command || !player || !target)
        return false;
    if (command[0] != '+')
        return false;
    if (!strncmp(command, "+menu_", 6)) {
        for (int i = 0; i < IN_MENU_COUNT; ++i)
            if (!strcmp(command + 6, menu_names[i])) {
                *player = -1;
                *target = i;
                return true;
            }
        return false;
    }
    if (names_player(command) && command[3] == '_') {
        for (int i = 0; i < IN_ACT_GAME_COUNT; ++i)
            if (!strcmp(command + 4, target_names[i])) {
                *player = command[2] - '1';
                *target = i;
                return true;
            }
        return false;
    }
    for (int i = 0; i < IN_ACT_GAME_COUNT; ++i)
        if (!strcmp(command + 1, target_names[i])) {
            *player = IN_PLAYER_ANY;
            *target = i;
            return true;
        }
    return false;
}

/**
 * Formats the bind command of a game target for the pad of every player.
 * @param target An IN_Target value.
 * @param out Destination buffer.
 * @param capacity Size of the buffer in bytes.
 * @return True when the command fit, false for a bad target or a short buffer.
 */
bool IN_PadTargetCommand(int target, char *out, size_t capacity)
{
    if (!out || !IN_TargetName(target))
        return false;
    const int written = snprintf(out, capacity, "+%s", target_names[target]);
    return written > 0 && (size_t)written < capacity;
}

/**
 * Defines one named action and stores its id.
 * @param map The map to define on.
 * @param name Action name.
 * @param id Receives the id.
 * @return MOTECH_OK or a negative status.
 */
static int define_action(MoTechInputMap *map, const char *name, int *id)
{
    const int result = motech_input_define_action(map, name);
    if (result < 0)
        return result;
    *id = result;
    return MOTECH_OK;
}

/**
 * Defines one named axis and stores its id.
 * @param map The map to define on.
 * @param name Axis name.
 * @param clamp Nonzero to limit the axis to the unit range.
 * @param id Receives the id.
 * @return MOTECH_OK or a negative status.
 */
static int define_axis(MoTechInputMap *map, const char *name, int clamp, int *id)
{
    const int result = motech_input_define_axis(map, name, clamp);
    if (result < 0)
        return result;
    *id = result;
    return MOTECH_OK;
}

/**
 * Defines the actions and axes of one player.
 * @param map The map of a seat.
 * @param ids Receives the ids.
 * @return MOTECH_OK or the first negative status the map returned.
 */
static int define_seat(MoTechInputMap *map, IN_MapIds *ids)
{
    for (int target = 0; target < IN_ACT_BUTTON_COUNT; ++target) {
        const int status = define_action(map, target_names[target], &ids->action[target]);
        if (status < 0)
            return status;
    }
    for (int axis = 0; axis < IN_AXIS_KIND_COUNT; ++axis) {
        const int status = define_axis(map, axis_names[axis], axis >= IN_AXIS_KEY_X, &ids->axis[axis]);
        if (status < 0)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Defines the menu actions and the motion of the mouse.
 * @param map The shared map.
 * @param ids Receives the ids.
 * @return MOTECH_OK or the first negative status the map returned.
 */
static int define_shared(MoTechInputMap *map, IN_MapIds *ids)
{
    for (int menu = 0; menu < IN_MENU_COUNT; ++menu) {
        const int status = define_action(map, menu_names[menu], &ids->menu[menu]);
        if (status < 0)
            return status;
    }
    const int status = define_axis(map, "mouse_x", 0, &ids->mouse_x);
    return status < 0 ? status : define_axis(map, "mouse_y", 0, &ids->mouse_y);
}

int IN_MapsCreate(IN_Maps *maps, IN_MapIds *ids)
{
    if (!maps || !ids)
        return MOTECH_ERR_INVALID;
    *maps = (IN_Maps){.shared = motech_input_create()};
    int status = maps->shared ? define_shared(maps->shared, ids) : MOTECH_ERR_NOMEM;
    for (int seat = 0; seat < IN_PLAYERS && status >= 0; ++seat) {
        maps->seat[seat] = motech_input_create();
        status = maps->seat[seat] ? define_seat(maps->seat[seat], ids) : MOTECH_ERR_NOMEM;
    }
    if (status < 0)
        IN_MapsDestroy(maps);
    return status;
}

void IN_MapsDestroy(IN_Maps *maps)
{
    for (int seat = 0; seat < IN_PLAYERS; ++seat)
        motech_input_destroy(maps->seat[seat]);
    motech_input_destroy(maps->shared);
    *maps = (IN_Maps){0};
}

void IN_MapsBeginFrame(const IN_Maps *maps)
{
    for (int seat = 0; seat < IN_PLAYERS; ++seat)
        motech_input_begin_frame(maps->seat[seat]);
    motech_input_begin_frame(maps->shared);
}

void IN_MapsHandle(const IN_Maps *maps, const MoTechInputEvent *event)
{
    for (int seat = 0; seat < IN_PLAYERS; ++seat)
        motech_input_handle_event(maps->seat[seat], event);
    motech_input_handle_event(maps->shared, event);
}
