/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Scripted pad input for the scenario runner, injected as map events.
 *
 * The runner presses cartridge pad buttons and sets the stick. The presses enter the input map as events from the
 * scripted sources of the plugin, so the game reads them through IN_Map like a real pad.
 */
#ifndef IN_SCRIPT_H
#define IN_SCRIPT_H

#include <stdint.h>

#include "motech/status.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Tests whether the runner scripts the pad of a player.
 * @param player Zero based player.
 * @return True once IN_ScriptPad was called for the player.
 */
bool IN_ScriptPresent(int player);

/**
 * Sets the scripted pad of one player. Only changes since the last call become events.
 * @param player Zero based player.
 * @param buttons The cartridge pad word, as IN_PAD_* in in_pad.h.
 * @param stick_x -80 to 80, right is positive.
 * @param stick_y -80 to 80, up is positive.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a bad player or stick, or MOTECH_ERR_FULL when the event ring is full.
 */
int IN_ScriptPad(int player, uint16_t buttons, int stick_x, int stick_y);

#ifdef __cplusplus
}
#endif

#endif
