/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Input plugin contract mapping SDL events, Controller Pak storage, and rumble to MoTech.
 */
#ifndef IN_PLUGIN_H
#define IN_PLUGIN_H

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
 * Reads one 32 byte Controller Pak page for the given player slot.
 * @param player Zero based player index.
 * @param page Zero based 32 byte Controller Pak page index.
 * @param out Destination buffer receiving 32 bytes.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int IN_PakRead(int player, uint32_t page, uint8_t out[32]);

/**
 * Writes one 32 byte Controller Pak page for the given player slot.
 * @param player Zero based player index.
 * @param page Zero based 32 byte Controller Pak page index.
 * @param in Source buffer holding 32 bytes to write.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int IN_PakWrite(int player, uint32_t page, const uint8_t in[32]);

/**
 * Triggers Rumble Pak haptic feedback for the given player slot.
 * @param player Zero based player index.
 * @param strength Normalized rumble strength from 0.0 to 1.0.
 * @param milliseconds Rumble duration in milliseconds.
 * @return MOTECH_OK on success or a negative MoTechStatus error code.
 */
int IN_Rumble(int player, float strength, uint32_t milliseconds);

#ifdef __cplusplus
}
#endif

#endif
