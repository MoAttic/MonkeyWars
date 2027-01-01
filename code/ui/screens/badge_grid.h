/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module A grid of badges that scrolls sideways alone. Its columns stand in a ring, so left and right never end, and up and down
 * stop at the first and the last row. A grid the glass holds whole stands still.
 *
 * The grid knows numbers of items and no badge, so the pages that use it decide what an item is and how it looks.
 * Pure C: no clock, no renderer and no game.
 */
#ifndef UI_SCREENS_BADGE_GRID_H
#define UI_SCREENS_BADGE_GRID_H

#include <stdint.h>

#include "ui/grid_shift.h"
#include "ui/mwui_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The most columns and rows of a grid, and the number of an empty place. */
constexpr int BADGE_GRID_COLUMNS = 64;
constexpr int BADGE_GRID_ROWS = 9;
constexpr int BADGE_GRID_NONE = -1;

/** A grid with its cursor. */
typedef struct BadgeGrid {
    int16_t item[BADGE_GRID_COLUMNS][BADGE_GRID_ROWS];
    int columns;     /* of the ring */
    int column, row; /* the cursor, in the ring */
    int shown;       /* the whole columns the glass has room for */
    GridShift shift;
} BadgeGrid;

/** Takes every item off the grid. The cursor and the shift stay. */
void BadgeGrid_Clear(BadgeGrid *grid);

/**
 * Puts an item on a place.
 * @param grid The grid, which gets as many columns as the place needs.
 * @param column The column.
 * @param row The row.
 * @param item The number of the item, from 0.
 * @return False for a place past the last column or row.
 */
bool BadgeGrid_Put(BadgeGrid *grid, int column, int row, int item);

/** Tells whether the glass is too narrow for the grid, so that it scrolls. */
bool BadgeGrid_Scrolls(const BadgeGrid *grid);

/**
 * Says how many columns the glass has room for, and brings the column of the cursor into it by the shorter way.
 * @param grid The grid.
 * @param shown The whole columns, at least 1. A shift that brings the cursor back into a narrower glass is silent.
 */
void BadgeGrid_Fit(BadgeGrid *grid, int shown);

/** The item on a place, whose column may be any number, or BADGE_GRID_NONE. */
int BadgeGrid_At(const BadgeGrid *grid, int column, int row);

/** The item under the cursor, or BADGE_GRID_NONE for a grid with none. */
int BadgeGrid_Under(const BadgeGrid *grid);

/**
 * Tells which way leads to an item out of view, by the shorter way round the ring.
 * @param grid The grid.
 * @param item The item.
 * @return -1 for left, 1 for right, 0 for an item in view or one the grid has not.
 */
int BadgeGrid_WayTo(const BadgeGrid *grid, int item);

/** Puts the cursor on an item. False for an item the grid has not. */
bool BadgeGrid_Select(BadgeGrid *grid, int item);

/**
 * Moves the cursor to the next item in a direction. Left and right go round the ring, and a grid that scrolls shifts by a column
 * at the edge of the glass. Up and down stop at the edges of the page.
 * @param grid The grid.
 * @param across -1 for left, 1 for right, else 0.
 * @param down -1 for up, 1 for down, else 0.
 * @return Whether the cursor moved.
 */
bool BadgeGrid_Move(BadgeGrid *grid, int across, int down);

/**
 * Shifts the grid by columns: the previous page and the next page. The cursor keeps its place on the glass and takes the item
 * that slides under it.
 * @param grid The grid.
 * @param columns Below 0 for the previous page.
 * @return Whether it shifted. A grid the glass holds whole does not.
 */
bool BadgeGrid_Page(BadgeGrid *grid, int columns);

/**
 * Puts the cursor on an item and leaves the columns where they stand, also when the glass does not show that item.
 * @param grid The grid.
 * @param item The item.
 * @return False for an item the grid has not.
 */
bool BadgeGrid_Point(BadgeGrid *grid, int item);

/** Ends the shift where it goes, in the first round of the ring. A grid that folds stands so. */
void BadgeGrid_Settle(BadgeGrid *grid);

/** Moves the shift of the grid by a time. True while the picture changes. */
bool BadgeGrid_Step(BadgeGrid *grid, double seconds);

/** How a page lays a grid out, in cells of the menu grid. */
typedef struct BadgeGridLook {
    float y;                /* the top of the first row */
    float pitch_x, pitch_y; /* from one badge to the next */
    float side;             /* of the box of a badge */
    float glow;             /* the side of the round light behind the badge under the cursor, which has one middle with the badge */
    int rows;
} BadgeGridLook;

/** How far the later items of a grid have come out. Some items are always there and have a grid of their own, in whose places they
 * stand alone. They move from there to their places in the whole grid, in the same rows. All others slide as one sheet out from
 * behind the steel at the right of the glass. */
typedef struct BadgeGridFold {
    const BadgeGrid *alone; /* the items that are always there */
    float open;             /* 0 with the others behind the steel to 1 with all of them in place */
} BadgeGridFold;

/** The most nodes a grid builds: the badges, their buttons, the cursor and the four ways off a badge. */
constexpr int BADGE_GRID_NODES = 600;

/** The ids a grid answers with. */
typedef struct BadgeGridIds {
    int first;                 /* plus the item: its button */
    int left, right, up, down; /* where the focus goes when a direction is pressed. The page then moves the cursor */
} BadgeGridIds;

/** Draws one item: writes the picture nodes of a badge in a box and gives how many, at most 2. */
typedef int (*BadgeGridDraw)(void *user, int item, MwuiCells at, MwuiNode *out);

/** The columns of a glass as wide as this, at least 1. */
int BadgeGrid_Room(const BadgeGridLook *look, float width);

/**
 * Builds the nodes of the grid. One that scrolls runs on past both ends of the glass with the next column, which has no buttons, and
 * its pictures are cut at the edges of the page. So the page draws its steel over them.
 * @param grid The grid.
 * @param look Its layout.
 * @param ids Its ids.
 * @param left The left end of the glass in cells.
 * @param width The width of the glass. A grid that does not fold is in its middle.
 * @param fold How far its later items have come out, or nullptr for a grid that does not fold. One that does starts at the left end
 *        of the glass, and on its way, above 0 and below 1, it has no shift.
 * @param draw Draws an item.
 * @param user Handed to draw.
 * @return A page, valid until the next build.
 */
MwuiNode BadgeGrid_Build(const BadgeGrid *grid, const BadgeGridLook *look, const BadgeGridIds *ids, float left, float width,
                         const BadgeGridFold *fold, BadgeGridDraw draw, void *user);

#ifdef __cplusplus
}
#endif

#endif
