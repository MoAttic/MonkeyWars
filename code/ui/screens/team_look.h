/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module How the teams of a match look in the menus. The first five have the emblems of the cartridge, in the order of its results
 * page: the moon of Coyote, Bear, Cougar, the snake of Viper and a fifth in purple. A mode that takes more teams gives each of the
 * others a square of its own colour.
 */
#ifndef UI_SCREENS_TEAM_LOOK_H
#define UI_SCREENS_TEAM_LOOK_H

#include <stdint.h>

#include "qcommon/com_seat.h"

/** The teams with an emblem of the cartridge, those its own modes play with, and the most a match has. */
enum { TEAM_LOOK_EMBLEMS = 5, TEAM_LOOK_CARTRIDGE = 4, TEAM_LOOK_MOST = COM_SEAT_MAX };

/** The look of a team. */
typedef struct TeamLook {
    const char *emblem; /* its archive picture, nullptr for a square of its colour */
    uint32_t rgb;       /* its colour as 0xRRGGBB */
} TeamLook;

/**
 * Finds how a team looks.
 * @param team The team from 0. One past the last starts over.
 * @return The look.
 */
static inline TeamLook Team_Look(uint32_t team) {
    static const TeamLook looks[TEAM_LOOK_MOST] = {
        {"0099", 0x0070BE},  {"0098", 0xDC0A2D},  {"0097", 0x7AB52E},  {"0095", 0xC9B40A},  {"0096", 0x8C46AA},  {nullptr, 0xFF8C1E},
        {nullptr, 0x00C8DC}, {nullptr, 0xFFA5D2}, {nullptr, 0xE6E6E6}, {nullptr, 0x8C5A2D}, {nullptr, 0x008C78}, {nullptr, 0xF000E1},
        {nullptr, 0xD2FF5A}, {nullptr, 0x3C50C8}, {nullptr, 0x787878}, {nullptr, 0xFFD2B4}};
    return looks[team % TEAM_LOOK_MOST];
}

/**
 * Finds the colour of a player: the bar of the badge in the bay, the pins of character select and what stands in the own view.
 * @param seat The seat from 0. The seats that share a corner of a page share its colour.
 * @return The colour as 0xRRGGBB.
 */
static inline uint32_t Seat_Rgb(uint32_t seat) {
    static const uint32_t rgb[] = {0xE03A44, 0x2EC27E, 0x4092F5, 0xF2B830};
    return rgb[seat % (sizeof rgb / sizeof rgb[0])];
}

#endif
