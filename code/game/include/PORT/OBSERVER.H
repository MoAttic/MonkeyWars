/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The place of an achievement service that judges the game by its memory (motech/achievement_observer.h). The program opens one
 * from a plugin. The game has no word of the service, no page for it and no rule of it. The awards of PORT/ACHIEVEMENTS.H go on beside it.
 *
 * Only a cheat pauses the service. A mod, a pack and a mode of the port never do.
 */
#ifndef PORT_OBSERVER_H
#define PORT_OBSERVER_H

#include <stdbool.h>

#include "motech/achievement_observer.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Opens a service over the memory of the game (PORT/CARTRIDGE_MEMORY.H).
 * @param open The function of the plugin.
 * @param setup What the program tells the plugin. The memory in it is not read.
 * @return MOTECH_OK, MOTECH_ERR_EXISTS while one is open, or the refusal of the plugin.
 */
int Observer_Open(MoTechObserverOpen open, const MoTechObserverSetup *setup);

/**
 * Lets the service judge the game after a tick and shows its next message. Without a service it does nothing.
 * @param ran True when the tick ran the game, its menus included. A tick that the pause of the player held only keeps the service alive.
 */
void Observer_Tick(bool ran);

/** Closes the service, which first writes what it has to the disk. */
void Observer_Close(void);

#ifdef __cplusplus
}
#endif

#endif
