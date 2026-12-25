/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Presentation names and page groups of the bind targets for the Game Bindings pages.
 */
#include "in_control_labels.h"

#define GAME(value) {.menu = false, .target = (value)}
#define MENU(value) {.menu = true, .target = (value)}

static const char *const category_labels[IN_BIND_CATEGORY_COUNT] = {
    [IN_BIND_MOVEMENT] = "MOVEMENT",
    [IN_BIND_COMBAT] = "COMBAT",
    [IN_BIND_CAMERA] = "CAMERA",
    [IN_BIND_MENU_NAV] = "UI CONTROLS",
    [IN_BIND_MENU_ACTIONS] = "MENU ACTIONS",
};

static const char *const target_labels[IN_ACT_GAME_COUNT] = {
    [IN_ACT_A] = "WEAPON SELECT",       [IN_ACT_B] = "WEAPON MODE",       [IN_ACT_Z] = "FIRE",
    [IN_ACT_R] = "JUMP",                [IN_ACT_START] = "PAUSE",         [IN_ACT_DDOWN] = "USE ITEM",
    [IN_ACT_DLEFT] = "PREVIOUS WEAPON", [IN_ACT_DRIGHT] = "NEXT WEAPON",  [IN_ACT_STICK_UP] = "MOVE FORWARD",
    [IN_ACT_STICK_DOWN] = "MOVE BACK",  [IN_ACT_STICK_LEFT] = "STRAFE LEFT", [IN_ACT_STICK_RIGHT] = "STRAFE RIGHT",
    [IN_ACT_LOOK_UP] = "LOOK UP",       [IN_ACT_LOOK_DOWN] = "LOOK DOWN", [IN_ACT_LOOK_LEFT] = "LOOK LEFT",
    [IN_ACT_LOOK_RIGHT] = "LOOK RIGHT", [IN_ACT_WALK] = "WALK"};

static const char *const menu_labels[IN_MENU_COUNT] = {"MENU UP",      "MENU DOWN", "MENU LEFT",   "MENU RIGHT",
                                                       "MENU CONFIRM", "MENU BACK", "MENU OPTIONS"};

static const struct {
    int count;
    IN_BindRow rows[IN_BINDING_PAGE_ROWS];
} categories[IN_BIND_CATEGORY_COUNT] = {
    [IN_BIND_MOVEMENT] = {6, {GAME(IN_ACT_STICK_UP), GAME(IN_ACT_STICK_DOWN), GAME(IN_ACT_STICK_LEFT),
                              GAME(IN_ACT_STICK_RIGHT), GAME(IN_ACT_WALK), GAME(IN_ACT_R)}},
    [IN_BIND_COMBAT] = {6, {GAME(IN_ACT_A), GAME(IN_ACT_B), GAME(IN_ACT_Z), GAME(IN_ACT_DDOWN), GAME(IN_ACT_DLEFT),
                            GAME(IN_ACT_DRIGHT)}},
    [IN_BIND_CAMERA] = {4, {GAME(IN_ACT_LOOK_UP), GAME(IN_ACT_LOOK_DOWN), GAME(IN_ACT_LOOK_LEFT), GAME(IN_ACT_LOOK_RIGHT)}},
    [IN_BIND_MENU_NAV] = {4, {MENU(IN_MENU_UP), MENU(IN_MENU_DOWN), MENU(IN_MENU_LEFT), MENU(IN_MENU_RIGHT)}},
    [IN_BIND_MENU_ACTIONS] = {4, {GAME(IN_ACT_START), MENU(IN_MENU_CONFIRM), MENU(IN_MENU_BACK), MENU(IN_MENU_OPTIONS)}},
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
    if (row.target < 0 || row.target >= (row.menu ? (int)IN_MENU_COUNT : (int)IN_ACT_GAME_COUNT))
        return nullptr;
    return row.menu ? menu_labels[row.target] : target_labels[row.target];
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
