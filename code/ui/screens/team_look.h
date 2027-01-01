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
 * Gives the colour of a team past those that have one of their own. Each is over half way around the circle of hues from the one
 * before, and the step meets no hue twice in a whole match. All are as muted as the menus are.
 * @param place The team, counted from the first such one.
 * @return The colour as 0xRRGGBB.
 */
static inline uint32_t Team_MixedColour(uint32_t place) {
    enum { SIXTH = 256, CIRCLE = 6 * SIXTH, STEP = 949, LOW = 0x40, SPAN = 0x70 };
    const uint32_t hue = place * STEP % CIRCLE, sixth = hue / SIXTH;
    const uint32_t high = LOW + SPAN, rises = LOW + SPAN * (hue % SIXTH) / SIXTH, falls = high - SPAN * (hue % SIXTH) / SIXTH;
    const uint32_t mixed[6][3] = {{high, rises, LOW}, {falls, high, LOW}, {LOW, high, rises},
                                  {LOW, falls, high}, {rises, LOW, high}, {high, LOW, falls}};
    return mixed[sixth][0] << 16U | mixed[sixth][1] << 8U | mixed[sixth][2];
}

/**
 * Finds how a team looks.
 * @param team The team from 0. One past the last starts over.
 * @return The look.
 */
static inline TeamLook Team_Look(uint32_t team) {
    static const TeamLook looks[] = {
        {"ink/ui/0099", 0x3E628A}, {"ink/ui/0098", 0x963A32}, {"ink/ui/0097", 0x587442}, {"ink/ui/0095", 0xA08838},
        {"ink/ui/0096", 0x6C4A80}, {nullptr, 0xB06A2C},       {nullptr, 0x3C8C94},       {nullptr, 0xB47E9C},
        {nullptr, 0xBCBCB8},       {nullptr, 0x74502E},       {nullptr, 0x2A6A60},       {nullptr, 0x9C3C92},
        {nullptr, 0x9CB452},       {nullptr, 0x3E4684},       {nullptr, 0x6A6A6A},       {nullptr, 0xC4A088}};
    static constexpr uint32_t NAMED = sizeof looks / sizeof looks[0];
    const uint32_t seat = team % TEAM_LOOK_MOST;
    return seat < NAMED ? looks[seat] : (TeamLook){nullptr, Team_MixedColour(seat - NAMED)};
}

#endif
