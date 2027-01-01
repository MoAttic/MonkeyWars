/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The number of a fighter in the upper inner corner of a bay: a dark plate in a pale rim with a bar in the colour of the player at
 * the wall it stands at. Character select, weapon select and The Netherscape show the same one.
 */
#ifndef UI_SCREENS_SEAT_BADGE_H
#define UI_SCREENS_SEAT_BADGE_H

#include <stdbool.h>
#include <stdint.h>

#include "qcommon/com_format.h"
#include "qcommon/com_seat.h"
#include "ui/mwui_menu.h"

/** The dark of a plate that carries a number. */
enum { SEAT_BADGE_PLATE_RGB = 0x23272E };

/** The nodes of a badge: its rim, its plate, its bar and its number. */
enum { SEAT_BADGE_NODES = 4 };

/** The side of a badge in cells. */
static constexpr float SEAT_BADGE_SIDE = 10.0f;

/**
 * Makes the number of a fighter. It is in the bold font: the thin one is seven texels high, and its 8 closes up to a crossed 0.
 * @param fighter The number, from 1.
 * @param cells The box it stands in the middle of.
 * @return The label.
 */
static inline MwuiNode SeatBadge_Digits(int fighter, MwuiCells cells) {
    /* The bold font is 24 texels high, so the number is about seven cells high. */
    static constexpr float LETTERS = 0.26f;
    /* A node keeps the address of its words, so each number has a place of its own. */
    static char words[COM_SEAT_MAX][sizeof "=" COM_SEAT_MAX_TEXT];
    const bool seated = fighter >= 1 && fighter <= COM_SEAT_MAX;
    if (seated) {
        Com_Text(words[fighter - 1], sizeof words[0], "%c%d", MWUI_LITERAL_PREFIX, fighter);
    }
    return (MwuiNode){.kind = MWUI_LABEL, .text_key = seated ? words[fighter - 1] : "=", .bare = 1, .bold = 1, .letters = LETTERS,
                      .align = MWUI_ALIGN_CENTRE, .cells = cells};
}

/**
 * Builds the badge of a fighter.
 * @param bay The box of the bay.
 * @param right True for a bay of the right console, whose inner wall is its left one.
 * @param colour The colour of the player as 0xRRGGBB.
 * @param fighter The number, from 1.
 * @param out Receives the nodes, from back to front.
 */
static inline void SeatBadge_Build(MwuiCells bay, bool right, uint32_t colour, int fighter, MwuiNode out[SEAT_BADGE_NODES]) {
    /* the widths of its rim and of its bar in cells, and the colour of the rim */
    static constexpr float RIM = 0.5f, BAR = 1.5f;
    enum { RIM_RGB = 0x8A919C, SOLID = 255 };
    const float inner = right ? bay.x : bay.x + bay.w - SEAT_BADGE_SIDE;
    const MwuiCells plate = {inner + (right ? BAR : RIM), bay.y + RIM, SEAT_BADGE_SIDE - RIM - BAR, SEAT_BADGE_SIDE - 2.0f * RIM};
    const MwuiCells bar = {right ? inner : inner + SEAT_BADGE_SIDE - BAR, bay.y, BAR, SEAT_BADGE_SIDE};
    out[0] = (MwuiNode){.kind = MWUI_FILL, .rgb = RIM_RGB, .alpha = SOLID, .cells = {inner, bay.y, SEAT_BADGE_SIDE, SEAT_BADGE_SIDE}};
    out[1] = (MwuiNode){.kind = MWUI_FILL, .rgb = SEAT_BADGE_PLATE_RGB, .alpha = SOLID, .cells = plate};
    out[2] = (MwuiNode){.kind = MWUI_FILL, .rgb = colour, .alpha = SOLID, .cells = bar};
    out[3] = SeatBadge_Digits(fighter, plate);
}

#endif
