/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module How the teams of a match look in the menus. The first five have the signs of the cartridge, in the order of its results
 * page: the moon of Coyote, Bear, Cougar, the snake of Viper and a fifth in purple. The page draws a sign as an ink on the colour of
 * its team, which is muted as the menus are. A mode that takes more teams gives each of the others a square of its own colour.
 */
#ifndef UI_SCREENS_TEAM_LOOK_H
#define UI_SCREENS_TEAM_LOOK_H

#include <stdint.h>

#include "qcommon/com_seat.h"

/** The teams with an emblem of the cartridge, those its own modes play with, and the most a match has. */
enum { TEAM_LOOK_EMBLEMS = 5, TEAM_LOOK_CARTRIDGE = 4, TEAM_LOOK_MOST = COM_SEAT_MAX };

/** The look of a team. */
typedef struct TeamLook {
    const char *sign; /* the ink of its sign, nullptr for a square of its colour */
    uint32_t rgb;     /* its colour as 0xRRGGBB */
} TeamLook;

/**
 * Finds how a team looks.
 * @param team The team from 0. One past the last starts over.
 * @return The look.
 */
static inline TeamLook Team_Look(uint32_t team) {
    static const TeamLook looks[TEAM_LOOK_MOST] = {
        {"ink/ui/0099", 0x3E628A}, {"ink/ui/0098", 0x963A32}, {"ink/ui/0097", 0x587442}, {"ink/ui/0095", 0xA08838},
        {"ink/ui/0096", 0x6C4A80}, {nullptr, 0xB06A2C},       {nullptr, 0x3C8C94},       {nullptr, 0xB47E9C},
        {nullptr, 0xBCBCB8},       {nullptr, 0x74502E},       {nullptr, 0x2A6A60},       {nullptr, 0x9C3C92},
        {nullptr, 0x9CB452},       {nullptr, 0x3E4684},       {nullptr, 0x6A6A6A},       {nullptr, 0xC4A088}};
    return looks[team % TEAM_LOOK_MOST];
}

#endif
