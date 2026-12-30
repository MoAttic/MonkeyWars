/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ring of portrait columns of character select. The columns follow one another and the last leads back to the first.
 * A window shows the three columns of the grid and the same number of columns beside each side of it.
 */
#ifndef UI_SELECT_RING_H
#define UI_SELECT_RING_H

#include <math.h>

/** Rows of a column, the columns of the grid itself and the most columns a window shows beside each side of it. */
constexpr int SELECT_RING_ROWS = 6;
constexpr int SELECT_RING_HOME = 3;
constexpr int SELECT_RING_SIDES_MAX = 7;

/** What a window shows of a ring. Slots count from the left column of the grid, so the grid has the slots 0 to 2. */
typedef struct SelectWindow {
    int columns; /* the columns of the ring, at least SELECT_RING_HOME */
    int first;   /* the leftmost slot */
    int shown;   /* the slots, each with a column of its own */
    int turn;    /* the ring column in slot 0 */
} SelectWindow;

/** A value taken into 0 to count - 1, where count is above zero. */
static inline int SelectRing_Wrap(int value, int count) {
    const int rest = value % count;
    return rest < 0 ? rest + count : rest;
}

/** The columns a ring takes for the grid and a cast of so many pack characters. */
static inline int SelectRing_Columns(int packs) {
    return SELECT_RING_HOME + (packs + SELECT_RING_ROWS - 1) / SELECT_RING_ROWS;
}

/**
 * The columns a window has room for beside each side of the grid. The page of the screen takes 306 cells with none and 68 cells
 * more for each, and the glass fills the room of a part of a column. A page width read back from whole pixels may miss a step by less than 2 cells.
 * @param cells The width of the page in cells.
 * @return 0 to SELECT_RING_SIDES_MAX.
 */
static inline int SelectRing_Sides(float cells) {
    const float sides = floorf((cells - 306.0f + 2.0f) / 68.0f);
    return (int)(fminf(fmaxf(sides, 0.0f), (float)SELECT_RING_SIDES_MAX));
}

/**
 * The window on a ring. A ring the window holds whole does not turn and stands around the grid.
 * @param columns Columns of the ring.
 * @param sides Columns the window has room for beside each side of the grid.
 * @param turn The ring column asked into slot 0, any number.
 * @return The window.
 */
static inline SelectWindow SelectRing_Window(int columns, int sides, int turn) {
    const int room = SELECT_RING_HOME + 2 * sides;
    if (columns <= room) {
        return (SelectWindow){columns, -((columns - SELECT_RING_HOME) / 2), columns, 0};
    }
    return (SelectWindow){columns, -sides, room, SelectRing_Wrap(turn, columns)};
}

/** The ring column in a slot. */
static inline int SelectRing_Column(SelectWindow window, int slot) {
    return SelectRing_Wrap(window.turn + slot, window.columns);
}

/** Tells whether a ring column is in the window, and gives its slot, past the right end for one that is not. */
static inline bool SelectRing_Slot(SelectWindow window, int column, int *slot) {
    const int along = SelectRing_Wrap(column - window.turn - window.first, window.columns);
    *slot = window.first + along;
    return along < window.shown;
}

/**
 * The turn that brings a column into the window by the shorter way, the right one for two ways as long.
 * @param window The window.
 * @param column The ring column.
 * @return The turn, the one of the window for a column it shows.
 */
static inline int SelectRing_Reveal(SelectWindow window, int column) {
    int slot = 0;
    if (SelectRing_Slot(window, column, &slot)) {
        return window.turn;
    }
    const int last = window.first + window.shown - 1;
    const int right = SelectRing_Wrap(column - window.turn - last, window.columns);
    const int left = SelectRing_Wrap(window.turn + window.first - column, window.columns);
    return SelectRing_Wrap(column - (right <= left ? last : window.first), window.columns);
}

#endif
