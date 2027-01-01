/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The quarter turns clockwise of the picture on the glass, as Screen Orientation sets them. The video side draws
 * with them, and the input side lays its places out on the upright picture.
 */
#ifndef COM_SCREEN_H
#define COM_SCREEN_H

#include <stdint.h>

/**
 * Keeps the turn of every later picture.
 * @param turns Quarter turns clockwise, 0 to 3.
 */
void Com_SetScreenTurns(uint32_t turns);

/**
 * Reads the turn Com_SetScreenTurns keeps. Any thread may ask.
 * @return Quarter turns clockwise, zero at start.
 */
uint32_t Com_ScreenTurns(void);

/**
 * Makes the size of the upright picture of a size on the glass: an odd turn swaps the sides.
 * @param width The width, replaced.
 * @param height The height, replaced.
 */
void Com_ScreenUpright(int *width, int *height);

#endif
