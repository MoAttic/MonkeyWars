/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The bind command grammar of the Input plugin: every game and menu target formats to a command that parses back.
 */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_actions.h"
#include "in_map.h"
#include "in_test_support.h"

/**
 * Every game target of every player formats to "+p<n>_<name>" and parses back to the same player and target.
 */
static void game_targets_round_trip(void)
{
    char command[40];
    for (int player = 0; player < IN_PLAYERS; ++player) {
        for (int target = 0; target < IN_ACT_GAME_COUNT; ++target) {
            int parsed_player = -9;
            int parsed_target = -9;
            TEST_CHECK(IN_TargetCommand(player, target, command, sizeof command));
            TEST_CHECK(IN_CommandParse(command, &parsed_player, &parsed_target));
            TEST_CHECK(parsed_player == player && parsed_target == target);
        }
    }
    TEST_CHECK(IN_TargetCommand(0, IN_ACT_A, command, sizeof command) && !strcmp(command, "+p1_a"));
    TEST_CHECK(IN_TargetCommand(3, IN_ACT_STICK_RIGHT, command, sizeof command) && !strcmp(command, "+p4_stick_right"));
    TEST_CHECK(IN_TargetCommand(7, IN_ACT_WALK, command, sizeof command) && !strcmp(command, "+p8_walk"));
}

/**
 * The pad form has no player and the menu form has none either.
 */
static void pad_and_menu_forms(void)
{
    char command[40];
    int player = 0;
    int target = 0;
    for (int t = 0; t < IN_ACT_GAME_COUNT; ++t) {
        TEST_CHECK(IN_PadTargetCommand(t, command, sizeof command));
        TEST_CHECK(IN_CommandParse(command, &player, &target) && player == IN_PLAYER_ANY && target == t);
    }
    for (int t = 0; t < IN_MENU_COUNT; ++t) {
        TEST_CHECK(IN_MenuCommand(t, command, sizeof command));
        TEST_CHECK(IN_CommandParse(command, &player, &target) && player == IN_PLAYER_MENU && target == t);
    }
    TEST_CHECK(IN_MenuCommand(IN_MENU_BACK, command, sizeof command) && !strcmp(command, "+menu_back"));
}

/**
 * Commands that are not targets of the plugin are refused, and a short buffer is refused.
 */
static void foreign_commands_are_refused(void)
{
    int player = 0;
    int target = 0;
    char tiny[4], command[40];
    TEST_CHECK(!IN_CommandParse("+attack", &player, &target) && !IN_CommandParse("jump", &player, &target));
    TEST_CHECK(!IN_CommandParse("+p9_a", &player, &target) && !IN_CommandParse("+p1_", &player, &target));
    TEST_CHECK(!IN_CommandParse("+menu_pause", &player, &target) && !IN_CommandParse(nullptr, &player, &target));
    TEST_CHECK(!IN_TargetCommand(IN_PLAYERS, IN_ACT_A, command, sizeof command) && !IN_TargetCommand(0, IN_ACT_GAME_COUNT, tiny, sizeof tiny));
    TEST_CHECK(!IN_TargetCommand(0, IN_ACT_A, tiny, sizeof tiny) && !IN_MenuCommand(IN_MENU_COUNT, tiny, sizeof tiny));
    TEST_CHECK(IN_TargetName(IN_ACT_GAME_COUNT) == nullptr && IN_MenuTargetName(-1) == nullptr);
}

/**
 * Negative and huge numbers, missing buffers, exact capacities and truncated command texts.
 */
static void hostile_commands_are_refused(void)
{
    char command[40];
    int player = 0;
    int target = 0;
    static const int out_of_range[] = {INT_MIN, -1, INT_MAX};
    for (size_t i = 0; i < sizeof out_of_range / sizeof out_of_range[0]; ++i) {
        const int bad = out_of_range[i];
        TEST_CHECK(!IN_TargetCommand(bad, IN_ACT_A, command, sizeof command));
        TEST_CHECK(!IN_TargetCommand(0, bad, command, sizeof command));
        TEST_CHECK(!IN_PadTargetCommand(bad, command, sizeof command));
        TEST_CHECK(!IN_MenuCommand(bad, command, sizeof command));
        TEST_CHECK(IN_TargetName(bad) == nullptr && IN_MenuTargetName(bad) == nullptr);
    }
    TEST_CHECK(!IN_TargetCommand(0, IN_ACT_A, nullptr, sizeof command) && !IN_MenuCommand(0, nullptr, sizeof command));
    TEST_CHECK(!IN_TargetCommand(0, IN_ACT_A, command, 0) && !IN_TargetCommand(0, IN_ACT_A, command, strlen("+p1_a")));
    TEST_CHECK(IN_TargetCommand(0, IN_ACT_A, command, sizeof "+p1_a"));
    static const char *const broken[] = {"", "+", "+p", "+p1", "+p0_a", "+p1a", "+menu_", "+p1_a ", "-p1_a"};
    for (size_t i = 0; i < sizeof broken / sizeof broken[0]; ++i)
        TEST_CHECK(!IN_CommandParse(broken[i], &player, &target));
    TEST_CHECK(!IN_CommandParse("+p1_a", nullptr, &target) && !IN_CommandParse("+p1_a", &player, nullptr));
}

/**
 * Every seat has a map of the own with every action and axis, and the menu and the mouse share one more.
 */
static void maps_hold_every_target(void)
{
    IN_Maps maps;
    IN_MapIds ids;
    TEST_CHECK(IN_MapsCreate(&maps, nullptr) == MOTECH_ERR_INVALID && IN_MapsCreate(&maps, &ids) == MOTECH_OK);
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        for (int target = 0; target < IN_ACT_BUTTON_COUNT; ++target)
            TEST_CHECK(motech_input_find_action(maps.seat[seat], IN_TargetName(target)) == ids.action[target]);
        TEST_CHECK(motech_input_find_axis(maps.seat[seat], "walk") == ids.axis[IN_AXIS_WALK]);
        TEST_CHECK(motech_input_find_action(maps.seat[seat], "confirm") < 0 && motech_input_find_axis(maps.seat[seat], "mouse_x") < 0);
        for (int other = 0; other < seat; ++other)
            TEST_CHECK(maps.seat[seat] != maps.seat[other]);
    }
    for (int menu = 0; menu < IN_MENU_COUNT; ++menu)
        TEST_CHECK(motech_input_find_action(maps.shared, IN_MenuTargetName(menu)) == ids.menu[menu]);
    TEST_CHECK(ids.action[IN_ACT_A] != ids.action[IN_ACT_B] && ids.menu[IN_MENU_UP] != ids.menu[IN_MENU_OPTIONS]);
    TEST_CHECK(ids.axis[IN_AXIS_MOVE_X] != ids.axis[IN_AXIS_MOVE_Y] && ids.mouse_x != ids.mouse_y);
    IN_MapsDestroy(&maps);
    TEST_CHECK(!maps.shared && !maps.seat[0] && !maps.seat[IN_PLAYERS - 1]);
}

/**
 * Runs the grammar tests.
 * @return Zero when every check held.
 */
int main(void)
{
    game_targets_round_trip();
    pad_and_menu_forms();
    foreign_commands_are_refused();
    hostile_commands_are_refused();
    maps_hold_every_target();
    printf("input actions passed\n");
    return 0;
}
