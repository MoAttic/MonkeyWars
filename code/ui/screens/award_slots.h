/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Which badge stands in which place of PLAYER AWARDS. A medal of the cartridge always has its own place, earned or not. The
 * awards of the port, the other games and the mods stand after the medals in columns of their own, top to bottom. So nothing moves
 * when a player earns something. The answer follows from the count of the awards alone.
 */
#ifndef UI_SCREENS_AWARD_SLOTS_H
#define UI_SCREENS_AWARD_SLOTS_H

#include "ui/screens/badge_grid.h"

/** The medals of the cartridge and the grid of its page: eight full rows and two medals under the middle columns. */
constexpr int AWARD_SLOTS_MEDALS = 50;
constexpr int AWARD_SLOTS_COLUMNS = 6;
constexpr int AWARD_SLOTS_FULL_ROWS = 8;
constexpr int AWARD_SLOTS_LAST_COLUMN = 2;

/** The most awards beside the medals the page has places for. */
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

/** The place of an award, in the columns after the medals. */
static inline AwardSlot AwardSlots_Award(int award) {
    return (AwardSlot){AWARD_SLOTS_COLUMNS + award / AWARD_SLOTS_FULL_ROWS, award % AWARD_SLOTS_FULL_ROWS};
}

/**
 * Lays the page out. The items are the medals from 0 and after them the awards.
 * @param grid Receives the items.
 * @param awards The awards, of which no more than AWARD_SLOTS_AWARDS have a place.
 */
static inline void AwardSlots_Fill(BadgeGrid *grid, int awards) {
    BadgeGrid_Clear(grid);
    for (int medal = 0; medal < AWARD_SLOTS_MEDALS; medal++) {
        const AwardSlot at = AwardSlots_Own(medal);
        (void)BadgeGrid_Put(grid, at.column, at.row, medal); /* the grid has every own place */
    }
    for (int award = 0; award < awards; award++) {
        const AwardSlot at = AwardSlots_Award(award);
        if (!BadgeGrid_Put(grid, at.column, at.row, AWARD_SLOTS_MEDALS + award)) {
            return;
        }
    }
}

#endif
