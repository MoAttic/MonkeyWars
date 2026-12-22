/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Input plugin contract mapping SDL events, Controller Pak storage, and rumble to MoTech.
 */
#ifndef IN_PLUGIN_H
#define IN_PLUGIN_H

#include <stdbool.h>
#include <stdint.h>

#include "motech/input.h"
#include "motech/plugin.h"

#ifdef __cplusplus
extern "C" {
#endif

#define IN_CODE_KEY(scancode) ((uint32_t)(scancode))
#define IN_CODE_PAD(player, button) (0x10000u | (((uint32_t)(player) & 0xFFu) << 8) | ((uint32_t)(button) & 0xFFu))

/**
 * Builds the MoTech Input plugin descriptor backed by SDL3 input polling.
 * @return Plugin descriptor ready for motech_engine_register_plugin.
 */
MoTechPluginInfo IN_Plugin(void);

/**
 * Returns the MoTech Input API table.
 * @return Pointer to the static MoTechInputApi table.
 */
const MoTechInputApi *IN_InputApi(void);

/**
 * Returns the shared MoTech input action and axis map.
 * @return Active MoTechInputMap pointer, or nullptr before initialization.
 */
MoTechInputMap *IN_Map(void);

/**
 * Triggers Rumble Pak haptic feedback for the given player slot.
 * @param player Zero based player index.
 * @param strength Normalized rumble strength from 0.0 to 1.0.
 * @param milliseconds Rumble duration in milliseconds.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int IN_Rumble(int player, float strength, uint32_t milliseconds);

/**
 * Consumes latched rising-edge menu action bits (indexed by IN_MenuTarget) recorded during input polling before
 * config bindings can swallow them. Survives zero-tick high-FPS render frames until drained by the game tick.
 * @return Bitmask of newly pressed IN_MenuTarget actions since the last consume.
 */
uint32_t IN_ConsumeMenuEdges(void);

/**
 * Consumes a latched left mouse button press recorded during input polling.
 * @return True if a left click occurred since the last consume.
 */
bool IN_ConsumePointerPress(void);

/**
 * Consumes a latched mouse motion flag recorded during input polling.
 * @return True if pointer motion occurred since the last consume.
 */
bool IN_ConsumePointerMove(void);

/**
 * Consumes a latched press of any keyboard, mouse, or gamepad button recorded during input polling.
 * @return True if any button press occurred since the last consume.
 */
bool IN_ConsumeAnyButtonPress(void);

/**
 * Clears all latched menu edges, pointer flags, and any-button flags (e.g. when console opens or menus close).
 */
void IN_ClearMenuInputs(void);

#ifdef __cplusplus
}
#endif

#endif
