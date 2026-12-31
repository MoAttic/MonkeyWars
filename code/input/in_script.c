/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Scripted pad input for the scenario runner, injected as map events.
 */
#include "in_script.h"

#include "in_actions.h"
#include "in_pad.h"
#include "in_sdl.h"

static const struct {
    int target;
    unsigned bit;
} script_buttons[] = {
    {IN_ACT_A, IN_PAD_A},         {IN_ACT_B, IN_PAD_B},         {IN_ACT_Z, IN_PAD_Z},       {IN_ACT_L, IN_PAD_L},
    {IN_ACT_R, IN_PAD_R},         {IN_ACT_START, IN_PAD_START}, {IN_ACT_CUP, IN_PAD_CUP},   {IN_ACT_CDOWN, IN_PAD_CDOWN},
    {IN_ACT_CLEFT, IN_PAD_CLEFT}, {IN_ACT_CRIGHT, IN_PAD_CRIGHT}, {IN_ACT_DUP, IN_PAD_UP},  {IN_ACT_DDOWN, IN_PAD_DOWN},
    {IN_ACT_DLEFT, IN_PAD_LEFT},  {IN_ACT_DRIGHT, IN_PAD_RIGHT}};

static bool present[IN_PLAYERS];
static uint16_t last_buttons[IN_PLAYERS];
static int last_x[IN_PLAYERS];
static int last_y[IN_PLAYERS];

/**
 * Tests whether the runner scripts the pad of a player.
 * @param player Zero based player.
 * @return True once IN_ScriptPad was called for the player.
 */
bool IN_ScriptPresent(int player)
{
    return player >= 0 && player < IN_PLAYERS && present[player];
}

/**
 * Queues one scripted axis value.
 * @param player Zero based player.
 * @param target IN_ACT_STICK_RIGHT for the x axis or IN_ACT_STICK_UP for the y axis.
 * @param value Stick units, -80 to 80.
 * @return MOTECH_OK or MOTECH_ERR_FULL.
 */
static int push_axis(int player, int target, int value)
{
    const MoTechInputEvent event = {.type = MOTECH_INPUT_AXIS,
                                    .device = MOTECH_DEVICE_GAMEPAD,
                                    .code = IN_CODE_PAD(player, IN_PAD_SCRIPT_BASE + target),
                                    .value = (float)value / (float)IN_STICK_MAX};
    return IN_SdlPush(&event);
}

/**
 * Sets the scripted pad of one player. Only changes since the last call become events.
 * @param player Zero based player.
 * @param buttons The cartridge pad word, as IN_PAD_* in in_pad.h.
 * @param stick_x -80 to 80, right is positive.
 * @param stick_y -80 to 80, up is positive.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad player or stick, or MOTECH_ERR_FULL when the event ring is full. A
 * change the ring refused is sent again by the next call.
 */
int IN_ScriptPad(int player, uint16_t buttons, int stick_x, int stick_y)
{
    const bool seated = player >= 0 && player < IN_PLAYERS;
    const bool across = stick_x >= -IN_STICK_MAX && stick_x <= IN_STICK_MAX;
    const bool along = stick_y >= -IN_STICK_MAX && stick_y <= IN_STICK_MAX;
    if (!seated || !across || !along)
        return MOTECH_ERR_INVALID;
    present[player] = true;
    int result = MOTECH_OK;
    const uint16_t changed = (uint16_t)(buttons ^ last_buttons[player]);
    for (size_t i = 0; i < sizeof script_buttons / sizeof script_buttons[0]; ++i) {
        if (!(changed & script_buttons[i].bit))
            continue;
        const MoTechInputEvent event = {.type = MOTECH_INPUT_BUTTON,
                                        .device = MOTECH_DEVICE_GAMEPAD,
                                        .code = IN_CODE_PAD(player, IN_PAD_SCRIPT_BASE + script_buttons[i].target),
                                        .value = (buttons & script_buttons[i].bit) ? 1.0f : 0.0f};
        if (IN_SdlPush(&event) != MOTECH_OK)
            result = MOTECH_ERR_FULL;
        else
            last_buttons[player] = (uint16_t)(last_buttons[player] ^ script_buttons[i].bit);
    }
    if (stick_x != last_x[player]) {
        if (push_axis(player, IN_ACT_STICK_RIGHT, stick_x) != MOTECH_OK)
            result = MOTECH_ERR_FULL;
        else
            last_x[player] = stick_x;
    }
    if (stick_y != last_y[player]) {
        if (push_axis(player, IN_ACT_STICK_UP, stick_y) != MOTECH_OK)
            result = MOTECH_ERR_FULL;
        else
            last_y[player] = stick_y;
    }
    return result;
}
