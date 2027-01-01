/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Which badge stands in which place of PLAYER AWARDS. The page has two layouts. The classic one is that of the cartridge: 50
 * medals in six columns, the last two under the middle ones. In the other one those two stand at the left end of the last row, the
 * first awards of the port, the other games and the mods fill the rest of that row, and the others make columns of their own. Every
 * medal keeps its row. A badge has its place earned or not, so nothing moves when a player earns something.
 */
#ifndef UI_SCREENS_AWARD_SLOTS_H
#define UI_SCREENS_AWARD_SLOTS_H

#include "ui/screens/badge_grid.h"

/** The medals of the cartridge and the grid of its page: eight full rows and two medals under the middle columns. */
constexpr int AWARD_SLOTS_MEDALS = 50;
constexpr int AWARD_SLOTS_COLUMNS = 6;
constexpr int AWARD_SLOTS_FULL_ROWS = 8;
constexpr int AWARD_SLOTS_LAST_COLUMN = 2;

/** The medals of the last row and the places beside them, which the first awards take. */
constexpr int AWARD_SLOTS_LAST_MEDALS = AWARD_SLOTS_MEDALS - AWARD_SLOTS_COLUMNS * AWARD_SLOTS_FULL_ROWS;
constexpr int AWARD_SLOTS_LAST_AWARDS = AWARD_SLOTS_COLUMNS - AWARD_SLOTS_LAST_MEDALS;

/** The most awards beside the medals the page has places for. */
constexpr int AWARD_SLOTS_AWARDS = AWARD_SLOTS_LAST_AWARDS + (BADGE_GRID_COLUMNS - AWARD_SLOTS_COLUMNS) * BADGE_GRID_ROWS;

/** A place of the grid. */
typedef struct AwardSlot {
    int column, row;
} AwardSlot;

/** The place of a medal beside the awards: row by row from the left. */
static inline AwardSlot AwardSlots_Medal(int medal) {
    return (AwardSlot){medal % AWARD_SLOTS_COLUMNS, medal / AWARD_SLOTS_COLUMNS};
}

/** The place of a medal with the medals alone, the one it has on the page of the cartridge. */
static inline AwardSlot AwardSlots_Own(int medal) {
    AwardSlot at = AwardSlots_Medal(medal);
    at.column += at.row == AWARD_SLOTS_FULL_ROWS ? AWARD_SLOTS_LAST_COLUMN : 0;
    return at;
}

/** The place of an award: beside the last medals, then in the columns after them from top to bottom. */
static inline AwardSlot AwardSlots_Award(int award) {
    const int after = award - AWARD_SLOTS_LAST_AWARDS;
    if (after < 0) {
        return (AwardSlot){AWARD_SLOTS_LAST_MEDALS + award, AWARD_SLOTS_FULL_ROWS};
    }
    return (AwardSlot){AWARD_SLOTS_COLUMNS + after / BADGE_GRID_ROWS, after % BADGE_GRID_ROWS};
}

/** The medal nearest to the place of an award: the last one of its row, and above the last row the one in its column. */
static inline int AwardSlots_Nearest(AwardSlot award) {
    const int column = award.column < AWARD_SLOTS_COLUMNS ? award.column : AWARD_SLOTS_COLUMNS - 1;
    const int row = award.row < AWARD_SLOTS_FULL_ROWS ? award.row : AWARD_SLOTS_FULL_ROWS - 1;
    return AWARD_SLOTS_COLUMNS * row + column;
}

/**
 * Lays out the medals alone, as the cartridge does. The items are the medals from 0.
 * @param grid Receives the items.
 */
static inline void AwardSlots_FillClassic(BadgeGrid *grid) {
    BadgeGrid_Clear(grid);
    for (int medal = 0; medal < AWARD_SLOTS_MEDALS; medal++) {
        const AwardSlot at = AwardSlots_Own(medal);
        (void)BadgeGrid_Put(grid, at.column, at.row, medal); /* the grid has every own place */
    }
}

/**
 * Lays out the medals with the awards. The items are the medals from 0 and after them the awards.
 * @param grid Receives the items.
 * @param awards The awards, of which no more than AWARD_SLOTS_AWARDS have a place.
 */
static inline void AwardSlots_FillAll(BadgeGrid *grid, int awards) {
    BadgeGrid_Clear(grid);
    for (int medal = 0; medal < AWARD_SLOTS_MEDALS; medal++) {
        const AwardSlot at = AwardSlots_Medal(medal);
        (void)BadgeGrid_Put(grid, at.column, at.row, medal); /* the grid has every place of a medal */
    }
    for (int award = 0; award < awards; award++) {
        const AwardSlot at = AwardSlots_Award(award);
        if (!BadgeGrid_Put(grid, at.column, at.row, AWARD_SLOTS_MEDALS + award)) {
            return;
        }
    }
}

#endif
