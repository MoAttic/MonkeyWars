/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Presentation names and page groups of the bind targets for the Key Bindings pages.
 */
#include "in_control_labels.h"

#define GAME(value) {.kind = IN_BIND_KIND_GAME, .target = (value)}
#define MENU(value) {.kind = IN_BIND_KIND_MENU, .target = (value)}
#define COMMAND(value) {.kind = IN_BIND_KIND_COMMAND, .target = (value)}

static const char *const category_labels[IN_BIND_CATEGORY_COUNT] = {
    [IN_BIND_MOVEMENT] = "MOVEMENT",
    [IN_BIND_COMBAT] = "COMBAT",
    [IN_BIND_CAMERA] = "CAMERA",
    [IN_BIND_MENU_NAV] = "MENU",
    [IN_BIND_MENU_ACTIONS] = "ACTIONS",
    [IN_BIND_COMMANDS] = "CONSOLE",
};

static const char *const target_labels[IN_ACT_GAME_COUNT] = {
    [IN_ACT_A] = "WEAPON SELECT",       [IN_ACT_B] = "WEAPON MODE",       [IN_ACT_Z] = "FIRE",
    [IN_ACT_R] = "JUMP",                [IN_ACT_START] = "PAUSE",         [IN_ACT_DDOWN] = "USE ITEM",
    [IN_ACT_DLEFT] = "PREVIOUS WEAPON", [IN_ACT_DRIGHT] = "NEXT WEAPON",  [IN_ACT_STICK_UP] = "MOVE FORWARD",
    [IN_ACT_STICK_DOWN] = "MOVE BACK",  [IN_ACT_STICK_LEFT] = "STRAFE LEFT", [IN_ACT_STICK_RIGHT] = "STRAFE RIGHT",
    [IN_ACT_LOOK_UP] = "LOOK UP",       [IN_ACT_LOOK_DOWN] = "LOOK DOWN", [IN_ACT_LOOK_LEFT] = "LOOK LEFT",
    [IN_ACT_LOOK_RIGHT] = "LOOK RIGHT", [IN_ACT_WALK] = "WALK"};

static const char *const menu_labels[IN_MENU_COUNT] = {"MENU UP",   "MENU DOWN",    "MENU LEFT",     "MENU RIGHT", "MENU CONFIRM",
                                                       "MENU BACK", "MENU OPTIONS", "PREVIOUS PAGE", "NEXT PAGE"};

static const struct {
    const char *label;
    const char *command;
} command_rows[IN_COMMAND_COUNT] = {
    [IN_COMMAND_VIEW_NEXT] = {"NEXT CHARACTER", "view_next"},
    [IN_COMMAND_VIEW_PREV] = {"PREV CHARACTER", "view_prev"},
    [IN_COMMAND_LIGHTING] = {"DYNAMIC LIGHT", "dynamic_light"},
    [IN_COMMAND_SHOW_FPS] = {"SHOW FPS", "toggle r_showFps"},
};

static const struct {
    int count;
    IN_BindRow rows[IN_BINDING_PAGE_ROWS];
} categories[IN_BIND_CATEGORY_COUNT] = {
    [IN_BIND_MOVEMENT] = {6, {GAME(IN_ACT_STICK_UP), GAME(IN_ACT_STICK_DOWN), GAME(IN_ACT_STICK_LEFT),
                              GAME(IN_ACT_STICK_RIGHT), GAME(IN_ACT_WALK), GAME(IN_ACT_R)}},
    [IN_BIND_COMBAT] = {6, {GAME(IN_ACT_A), GAME(IN_ACT_B), GAME(IN_ACT_Z), GAME(IN_ACT_DDOWN), GAME(IN_ACT_DLEFT),
                            GAME(IN_ACT_DRIGHT)}},
    [IN_BIND_CAMERA] = {4, {GAME(IN_ACT_LOOK_UP), GAME(IN_ACT_LOOK_DOWN), GAME(IN_ACT_LOOK_LEFT), GAME(IN_ACT_LOOK_RIGHT)}},
    [IN_BIND_MENU_NAV] = {6, {MENU(IN_MENU_UP), MENU(IN_MENU_DOWN), MENU(IN_MENU_LEFT), MENU(IN_MENU_RIGHT),
                              MENU(IN_MENU_PREV_PAGE), MENU(IN_MENU_NEXT_PAGE)}},
    [IN_BIND_MENU_ACTIONS] = {4, {GAME(IN_ACT_START), MENU(IN_MENU_CONFIRM), MENU(IN_MENU_BACK), MENU(IN_MENU_OPTIONS)}},
    [IN_BIND_COMMANDS] = {4, {COMMAND(IN_COMMAND_VIEW_NEXT), COMMAND(IN_COMMAND_VIEW_PREV), COMMAND(IN_COMMAND_LIGHTING),
                              COMMAND(IN_COMMAND_SHOW_FPS)}},
};

/**
 * Names a bindings page for display.
 * @param category An IN_BindCategory value.
 * @return The upper case label, or nullptr for a value out of range.
 */
const char *IN_CategoryLabel(int category)
{
    return category >= 0 && category < IN_BIND_CATEGORY_COUNT ? category_labels[category] : nullptr;
}

/**
 * Names the target of a row for display.
 * @param row The row.
 * @return The upper case label, or nullptr for a target no page lists.
 */
const char *IN_BindRowLabel(IN_BindRow row)
{
    if (row.target < 0)
        return nullptr;
    switch (row.kind) {
    case IN_BIND_KIND_GAME: return row.target < IN_ACT_GAME_COUNT ? target_labels[row.target] : nullptr;
    case IN_BIND_KIND_MENU: return row.target < IN_MENU_COUNT ? menu_labels[row.target] : nullptr;
    case IN_BIND_KIND_COMMAND: return row.target < IN_COMMAND_COUNT ? command_rows[row.target].label : nullptr;
    }
    return nullptr;
}

/**
 * Gives the console command a row binds.
 * @param row The row.
 * @return The command text, or nullptr for a row that binds no command.
 */
const char *IN_BindRowCommand(IN_BindRow row)
{
    return row.kind == IN_BIND_KIND_COMMAND && row.target >= 0 && row.target < IN_COMMAND_COUNT
               ? command_rows[row.target].command
               : nullptr;
}

/**
 * Lists the rows of a page in display order.
 * @param category An IN_BindCategory value.
 * @param out Receives up to IN_BINDING_PAGE_ROWS rows.
 * @return The number of rows written, 0 for a category out of range or a null out.
 */
int IN_CategoryRows(int category, IN_BindRow out[IN_BINDING_PAGE_ROWS])
{
    if (!out || category < 0 || category >= IN_BIND_CATEGORY_COUNT)
        return 0;
    for (int i = 0; i < categories[category].count; ++i)
        out[i] = categories[category].rows[i];
    return categories[category].count;
}
