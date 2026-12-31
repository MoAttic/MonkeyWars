/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one colour of each player. The badge in the bay, the cursor on the grid, the pins beside it, the picked tile, the lights
 * of a selector, the READY plate and the arrow in the own view all take it from here. The four are red, green, blue and gold as an
 * enamel on the steel of the console: each is held back in its strength, and all four are about as bright as one another.
 */
#ifndef UI_SCREENS_SEAT_COLOURS_H
#define UI_SCREENS_SEAT_COLOURS_H

#include <stdint.h>

/**
 * Finds the colour of a player, muted as the paint on the steel of the menus.
 * @param seat The seat from 0. The seats that share a corner of a page share its colour.
 * @return The colour as 0xRRGGBB.
 */
static inline uint32_t Seat_Colour(uint32_t seat) {
    static const uint32_t colours[] = {0x9E3830, 0x387052, 0x446094, 0xAA8E34};
    return colours[seat % (sizeof colours / sizeof colours[0])];
}

#endif
