/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Per frame entry of the menu slices, called once from the game frame tick.
 */
#ifndef MENU_ROUTER_H
#define MENU_ROUTER_H

#include <stdint.h>

/**
 * Steps every menu slice that runs on time: the title whoosh, the pause TAB slide and the results countdown.
 * @param elapsed_ms Milliseconds the frame lasted.
 */
void G_MenuFrameTick(uint32_t elapsed_ms);

#endif
