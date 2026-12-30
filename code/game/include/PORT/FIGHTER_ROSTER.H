/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The one number of a fighter and where it stands. A fighter has the number the match settings hold from its square on
 * character select to its seat, its body and its voice: 0 to 18 for the cartridge, from PACK_CHARACTER_FIRST on for a pack. The
 * tables of the cartridge go by roster row, and the page goes by cell: a roster row, or UI_SELECT_ROSTER plus the place of a pack
 * character in the cast. Nothing else names a fighter.
 */
#ifndef PORT_FIGHTER_ROSTER_H
#define PORT_FIGHTER_ROSTER_H

#include <stdbool.h>

#include "TYPES.H"

/**
 * Tells whether a number is one of the seventeen characters of the roster.
 * @param number Any number.
 * @return False for a pack character, for 15 and 16, which only a match seats, and for a number that names nobody.
 */
static inline bool Fighter_OnRoster(s32 number) {
    return (number >= 0 && number <= 14) || number == 17 || number == 18;
}

/**
 * Finds the row of the roster tables a character has. A number off the roster stops the game, since any row would be the
 * body, the name or the picture of somebody else.
 * @param number A number Fighter_OnRoster takes.
 * @return The row, 0 to 16.
 */
s32 Fighter_RosterRow(s32 number);

/**
 * Finds the cell a fighter has on character select.
 * @param number The number of a character of the roster or of a pack.
 * @return Its roster row, or UI_SELECT_ROSTER plus its place in the cast.
 */
s32 Fighter_Cell(s32 number);

/**
 * Finds the fighter of a cell, the inverse of Fighter_Cell.
 * @param cell A cell from 0 on.
 * @return Its number. The cast may have nobody there.
 */
s32 Fighter_OfCell(s32 cell);

#endif
