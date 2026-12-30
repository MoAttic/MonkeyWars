/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one colour of each player. The badge in the bay, the cursor on the grid, the pins beside it, the picked tile, the lights
 * of a selector, the READY plate and the arrow in the own view all take it from here. The four are red, green, blue and gold as an
 * enamel on the steel of the console: each is held back in its strength, and all four are about as bright as one another.
 */
#ifndef UI_SCREENS_SEAT_COLOURS_H
#define UI_SCREENS_SEAT_COLOURS_H

#include <stdint.h>

/** The colours of a player as 0xRRGGBB. */
typedef struct SeatColours {
    uint32_t light; /* a line, a light or an arrow on dark steel */
    uint32_t plate; /* a plate behind white words */
} SeatColours;

/**
 * Finds the colours of a player.
 * @param seat The seat from 0. The seats that share a corner of a page share its colours.
 * @return The colours.
 */
static inline SeatColours Seat_Colours(uint32_t seat) {
    static const SeatColours colours[] = {
        {0xC8574B, 0x82332C}, {0x5FA67E, 0x2C5F46}, {0x5B8FC4, 0x2D5380}, {0xCDA24A, 0x7A5A1E}};
    return colours[seat % (sizeof colours / sizeof colours[0])];
}

#endif
