/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Which badge stands in which place of the AWARDS page. A medal of the cartridge that is earned always has its own place.
 * The awards of the port, the other games and the mods fill the places of the medals that are not earned, left to right and top to
 * bottom, and after them new columns, top to bottom, as the pack characters do on character select (select_slots.h). The answer
 * follows from the medals and the count of the awards alone.
 */
#ifndef UI_SCREENS_AWARD_SLOTS_H
#define UI_SCREENS_AWARD_SLOTS_H

#include "ui/screens/badge_grid.h"

/** The medals of the cartridge and the grid of its page: eight full rows and two medals under the middle columns. */
constexpr int AWARD_SLOTS_MEDALS = 50;
constexpr int AWARD_SLOTS_COLUMNS = 6;
constexpr int AWARD_SLOTS_FULL_ROWS = 8;
constexpr int AWARD_SLOTS_LAST_COLUMN = 2;

/** The most awards beside the medals the page has places for with every medal earned. */
constexpr int AWARD_SLOTS_AWARDS = (BADGE_GRID_COLUMNS - AWARD_SLOTS_COLUMNS) * AWARD_SLOTS_FULL_ROWS;

/** A place of the grid. */
typedef struct AwardSlot {
    int column, row;
} AwardSlot;

/** The own place of a medal, the one it has on the page of the cartridge. */
static inline AwardSlot AwardSlots_Own(int medal) {
    const int row = medal / AWARD_SLOTS_COLUMNS;
    return (AwardSlot){medal % AWARD_SLOTS_COLUMNS + (row == AWARD_SLOTS_FULL_ROWS ? AWARD_SLOTS_LAST_COLUMN : 0), row};
}

/** The place of an award past the last free one of the medals. */
static inline AwardSlot AwardSlots_Past(int past) {
    return (AwardSlot){AWARD_SLOTS_COLUMNS + past / AWARD_SLOTS_FULL_ROWS, past % AWARD_SLOTS_FULL_ROWS};
}

/**
 * Lays the page out. The items are the medals from 0 and after them the awards. A medal that is not earned keeps its empty socket
 * while no award takes its place.
 * @param grid Receives the items.
 * @param held Which medals are earned.
 * @param awards The awards, of which no more than AWARD_SLOTS_AWARDS have a place.
 */
static inline void AwardSlots_Fill(BadgeGrid *grid, const bool held[AWARD_SLOTS_MEDALS], int awards) {
    int next = 0;
    BadgeGrid_Clear(grid);
    for (int medal = 0; medal < AWARD_SLOTS_MEDALS; medal++) {
        const AwardSlot at = AwardSlots_Own(medal);
        const bool taken = !held[medal] && next < awards;
        (void)BadgeGrid_Put(grid, at.column, at.row, taken ? AWARD_SLOTS_MEDALS + next : medal); /* the grid has every own place */
        next += taken;
    }
    for (int past = 0; next < awards; past++, next++) {
        const AwardSlot at = AwardSlots_Past(past);
        if (!BadgeGrid_Put(grid, at.column, at.row, AWARD_SLOTS_MEDALS + next)) {
            return;
        }
    }
}

#endif
