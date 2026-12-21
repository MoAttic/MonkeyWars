/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Presentation names and page groups of the bind targets for the Game Bindings pages.
 */
#include "in_control_labels.h"

static const char *const target_labels[IN_ACT_GAME_COUNT] = {
    [IN_ACT_A] = "WEAPON SELECT",       [IN_ACT_B] = "WEAPON MODE",       [IN_ACT_Z] = "FIRE",
    [IN_ACT_R] = "JUMP",                [IN_ACT_START] = "PAUSE",         [IN_ACT_DDOWN] = "USE ITEM",
    [IN_ACT_DLEFT] = "ALT WEAPON",      [IN_ACT_DRIGHT] = "NEXT ITEM",    [IN_ACT_STICK_UP] = "MOVE FORWARD",
    [IN_ACT_STICK_DOWN] = "MOVE BACK",  [IN_ACT_STICK_LEFT] = "STRAFE LEFT", [IN_ACT_STICK_RIGHT] = "STRAFE RIGHT",
    [IN_ACT_LOOK_UP] = "LOOK UP",       [IN_ACT_LOOK_DOWN] = "LOOK DOWN", [IN_ACT_LOOK_LEFT] = "LOOK LEFT",
    [IN_ACT_LOOK_RIGHT] = "LOOK RIGHT", [IN_ACT_WALK] = "WALK"};

static const char *const menu_labels[IN_MENU_COUNT] = {"MENU UP", "MENU DOWN", "MENU LEFT", "MENU RIGHT", "MENU CONFIRM", "MENU BACK"};

static const int categories[IN_BIND_CATEGORY_COUNT][IN_BINDING_PAGE_ROWS + 1] = {
    [IN_BIND_MOVEMENT] = {IN_ACT_STICK_UP, IN_ACT_STICK_DOWN, IN_ACT_STICK_LEFT, IN_ACT_STICK_RIGHT, IN_ACT_R, IN_ACT_WALK, -1},
    [IN_BIND_COMBAT] = {IN_ACT_Z, IN_ACT_A, IN_ACT_B, IN_ACT_DDOWN, IN_ACT_DLEFT, IN_ACT_DRIGHT, -1},
    [IN_BIND_CAMERA] = {IN_ACT_LOOK_UP, IN_ACT_LOOK_DOWN, IN_ACT_LOOK_LEFT, IN_ACT_LOOK_RIGHT, -1},
    [IN_BIND_MENU_NAV] = {-1},
    [IN_BIND_MENU_ACTIONS] = {IN_ACT_START, -1},
};

/**
 * Names a game bind target for display.
 * @param target An IN_Target value.
 * @return The upper case label, or nullptr for a target the page does not list.
 */
const char *IN_TargetLabel(int target)
{
    return target >= 0 && target < IN_ACT_GAME_COUNT ? target_labels[target] : nullptr;
}

/**
 * Names a menu bind target for display.
 * @param target An IN_MenuTarget value.
 * @return The upper case label, or nullptr for a value out of range.
 */
const char *IN_MenuLabel(int target)
{
    return target >= 0 && target < IN_MENU_COUNT ? menu_labels[target] : nullptr;
}

/**
 * Gives the page of a game bind target.
 * @param target An IN_Target value.
 * @return An IN_BindCategory value, or -1 for a target no page lists.
 */
int IN_TargetCategory(int target)
{
    for (int category = 0; category < IN_BIND_CATEGORY_COUNT; ++category)
        for (int i = 0; categories[category][i] >= 0; ++i)
            if (categories[category][i] == target)
                return category;
    return -1;
}

/**
 * Lists the game targets of a page in display order.
 * @param category An IN_BindCategory value.
 * @param out Receives up to IN_BINDING_PAGE_ROWS targets.
 * @return The number of targets written.
 */
int IN_CategoryTargets(int category, int out[IN_BINDING_PAGE_ROWS])
{
    if (category < 0 || category >= IN_BIND_CATEGORY_COUNT)
        return 0;
    int count = 0;
    for (; count < IN_BINDING_PAGE_ROWS && categories[category][count] >= 0; ++count)
        out[count] = categories[category][count];
    return count;
}
