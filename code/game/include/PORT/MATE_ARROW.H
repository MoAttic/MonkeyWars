/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The arrow over the head of a teammate: its shape and its colour. The cartridge draws a green pyramid that stands on its tip,
 * 40 units wide and 40 high in the world. It is as large as the fighter under it in every view and at every resolution, so nothing
 * here scales it.
 */
#ifndef PORT_MATE_ARROW_H
#define PORT_MATE_ARROW_H

#include <stdint.h>

#include "ui/screens/seat_colours.h"
#include "ui/screens/team_look.h"

/** The half width and the height of the arrow in units of the world, and its alpha. */
enum { MATE_ARROW_HALF = 20, MATE_ARROW_HIGH = 40, MATE_ARROW_ALPHA = 150 };

/** The green of the cartridge as 0xRRGGBB. */
enum { MATE_ARROW_GREEN = 0x00C800 };

/** Where the colour comes from, the values of the cvar g_mateArrow. */
typedef enum MateArrowColour {
    MATE_ARROW_CARTRIDGE = 0, /* green for everyone */
    MATE_ARROW_TEAM = 1,      /* the colour of the team */
    MATE_ARROW_VIEW = 2       /* the colour of the player whose view it is */
} MateArrowColour;

/** What a colour is chosen from. */
typedef struct MateArrowAsk {
    MateArrowColour source;
    int team;   /* the team of the fighter under the arrow, below 0 in a match without teams */
    int viewer; /* the seat of the player whose view it is, below 0 for none */
} MateArrowAsk;

/**
 * Finds the colour of an arrow in one view.
 * @param ask What it is chosen from.
 * @return The colour as 0xRRGGBB, the green of the cartridge where the source names none.
 */
static inline uint32_t MateArrow_Rgb(MateArrowAsk ask) {
    if (ask.source == MATE_ARROW_TEAM && ask.team >= 0 && ask.team < TEAM_LOOK_MOST) {
        return Team_Look((uint32_t)ask.team).rgb;
    }
    if (ask.source == MATE_ARROW_VIEW && ask.viewer >= 0) {
        return Seat_Colours((uint32_t)ask.viewer).light;
    }
    return MATE_ARROW_GREEN;
}

#endif
