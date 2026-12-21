/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The shutdown call of the Input plugin and the rebind entry of the binding menu.
 */
#ifndef IN_LIFE_H
#define IN_LIFE_H

#include "motech/config.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Saves the Controller Pak cards, closes the gamepads and frees the input map.
 * The engine owner calls it once after the game mod shut down.
 */
void IN_Shutdown(void);

/**
 * Gives the config that holds the binds.
 * @return The engine config, or nullptr before the plugin was built.
 */
MoTechConfig *IN_Config(void);

#ifdef __cplusplus
}
#endif

#endif
