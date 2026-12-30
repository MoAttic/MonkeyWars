/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Where the number of a fighter stands. See PORT/FIGHTER_ROSTER.H.
 */
#include "TYPES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/FIGHTER_ROSTER.H"
#include "PORT/GAME_FAIL.H"
#include "assets/pack_cast.h"
#include "ui/screens/select_slots.h"

static_assert(sizeof g_frontendKeyEntries / sizeof g_frontendKeyEntries[0] == UI_SELECT_ROSTER, "every row of the roster has a square");

s32 Fighter_RosterRow(s32 number) {
    for (s32 row = 0; row < UI_SELECT_ROSTER; row++) {
        if (g_frontendKeyEntries[row].characterIndex == number) {
            return row;
        }
    }
    G_Fatal("fighter: the roster has no character %d", (int)number);
}

s32 Fighter_Cell(s32 number) {
    return number >= PACK_CHARACTER_FIRST ? UI_SELECT_ROSTER + number - PACK_CHARACTER_FIRST : Fighter_RosterRow(number);
}

s32 Fighter_OfCell(s32 cell) {
    if (cell < 0) {
        G_Fatal("fighter: character select has no cell %d", (int)cell);
    }
    return cell < UI_SELECT_ROSTER ? g_frontendKeyEntries[cell].characterIndex : PACK_CHARACTER_FIRST + cell - UI_SELECT_ROSTER;
}
