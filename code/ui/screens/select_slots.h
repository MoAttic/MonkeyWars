/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Who stands in which square of character select. An unlocked character of the cartridge always has its own square of the
 * grid. The pack characters on show fill the squares of the locked ones, left to right and top to bottom, and after them the
 * columns of the ring behind the grid, top to bottom. The answer follows from the unlocks and the cast alone.
 *
 * The few fighters of a category (select_category.h) stand close together instead, since those left in their own squares would have no
 * neighbour to step to. One or two stand beside the question mark, and more fill the grid from its first square.
 */
#ifndef UI_SELECT_SLOTS_H
#define UI_SELECT_SLOTS_H

#include <stdbool.h>
#include <stdint.h>

#include "ui/screens/select_ring.h"

/** Characters of the portrait grid, in roster order. */
constexpr int UI_SELECT_ROSTER = 17;
/** The squares of the grid: one for each character of the roster and one for the question mark. */
constexpr int SELECT_SLOTS_GRID = SELECT_RING_HOME * SELECT_RING_ROWS;
/** The most pack characters a cast has: a player record holds a place in 16 bits. */
constexpr int SELECT_SLOTS_CAST = UINT16_MAX;
static_assert(SELECT_SLOTS_GRID == UI_SELECT_ROSTER + 1, "the roster and the question mark fill the grid");

/** A square of the ring. The first three columns are the grid. */
typedef struct SelectSquare {
    int column, row;
} SelectSquare;

/** The square of the question mark, which no character takes. It is also its slot in every window of a ring that turns. */
constexpr int SELECT_RANDOM_COLUMN = 1;
constexpr int SELECT_RANDOM_ROW = 2;

/** The squares the characters stand in. */
typedef struct SelectSlots {
    SelectSquare own[UI_SELECT_ROSTER];    /* the square of each character of the cartridge, the column -1 for one with none */
    int spare;                             /* the squares of the grid no character of the cartridge has */
    SelectSquare square[UI_SELECT_ROSTER]; /* those squares, in the order they fill */
    int shown;                             /* the pack characters on show */
    uint16_t place[SELECT_SLOTS_CAST];     /* their places in the cast, rising */
} SelectSlots;

/**
 * Finds the square a character of the cartridge has in the grid of the cartridge.
 * @param character The roster row, 0 to UI_SELECT_ROSTER - 1.
 * @return Its square of the grid.
 */
static inline SelectSquare SelectSlots_Own(int character) {
    static const SelectSquare own[UI_SELECT_ROSTER] = {{1, 1}, {0, 2}, {1, 0}, {2, 0}, {2, 3}, {2, 2}, {2, 1}, {1, 3}, {0, 4},
                                                       {0, 0}, {0, 1}, {1, 4}, {0, 5}, {1, 5}, {2, 5}, {0, 3}, {2, 4}};
    return own[character];
}

/** Tells whether two squares are the same. */
static inline bool SelectSlots_Same(SelectSquare one, SelectSquare other) {
    return one.column == other.column && one.row == other.row;
}

/**
 * Finds the character of the cartridge that has a square in the grid of the cartridge.
 * @param at The square.
 * @return The roster row, or -1 for the question mark and for a square past the grid.
 */
static inline int SelectSlots_Owner(SelectSquare at) {
    for (int i = 0; i < UI_SELECT_ROSTER; i++) {
        if (SelectSlots_Same(SelectSlots_Own(i), at)) {
            return i;
        }
    }
    return -1;
}

/**
 * Counts the columns of the ring.
 * @param spare The squares of the grid no unlocked character has.
 * @param shown The pack characters on show.
 * @return The three columns of the grid and those the pack characters need after it.
 */
static inline int SelectSlots_Columns(int spare, int shown) {
    return SelectRing_Columns(shown > spare ? shown - spare : 0);
}

/**
 * Lists the pack characters on show.
 * @param slots Receives them.
 * @param packs The pack characters of the cast, 0 to SELECT_SLOTS_CAST.
 * @param hidden Tells whether the pack character at a place is not on show, which gives it no square. Not called without a cast.
 */
static inline void SelectSlots_List(SelectSlots *slots, int packs, bool (*hidden)(int place)) {
    slots->shown = 0;
    for (int place = 0; place < packs; place++) {
        if (!hidden(place)) {
            slots->place[slots->shown++] = (uint16_t)place;
        }
    }
}

/**
 * Places the cast around the characters of the cartridge, each of whom keeps its square.
 * @param slots Receives the squares.
 * @param open Which characters of the cartridge are unlocked, by roster row.
 * @param packs The pack characters of the cast, 0 to SELECT_SLOTS_CAST.
 * @param hidden Tells whether the pack character at a place is not on show, which gives it no square. Not called without a cast.
 */
static inline void SelectSlots_Fill(SelectSlots *slots, const bool open[UI_SELECT_ROSTER], int packs, bool (*hidden)(int place)) {
    slots->spare = 0;
    for (int i = 0; i < UI_SELECT_ROSTER; i++) {
        slots->own[i] = SelectSlots_Own(i);
    }
    for (int i = 0; i < SELECT_SLOTS_GRID; i++) {
        const SelectSquare at = {i % SELECT_RING_HOME, i / SELECT_RING_HOME};
        const int owner = SelectSlots_Owner(at);
        if (owner >= 0 && !open[owner]) {
            slots->square[slots->spare++] = at;
        }
    }
    SelectSlots_List(slots, packs, hidden);
}

/**
 * Places the fighters of a category close together: the characters of the cartridge first, then the cast.
 * @param slots Receives the squares.
 * @param open Which characters of the cartridge are on show, by roster row. The others get no square.
 * @param packs The pack characters of the cast, 0 to SELECT_SLOTS_CAST.
 * @param hidden Tells whether the pack character at a place is not on show, which gives it no square. Not called without a cast.
 */
static inline void SelectSlots_Gather(SelectSlots *slots, const bool open[UI_SELECT_ROSTER], int packs, bool (*hidden)(int place)) {
    static constexpr int BESIDE = SELECT_RING_HOME - 1; /* the squares beside the question mark in its row */
    int row[UI_SELECT_ROSTER], rows = 0, turn = 0;
    for (int i = 0; i < UI_SELECT_ROSTER; i++) {
        slots->own[i] = (SelectSquare){-1, -1};
        if (open[i]) {
            row[rows++] = i;
        }
    }
    SelectSlots_List(slots, packs, hidden);
    slots->spare = 0;
    const int first = rows + slots->shown <= BESIDE ? SELECT_RANDOM_ROW * SELECT_RING_HOME : 0;
    for (int i = 0; i < SELECT_SLOTS_GRID; i++) {
        const int place = (first + i) % SELECT_SLOTS_GRID;
        const SelectSquare at = {place % SELECT_RING_HOME, place / SELECT_RING_HOME};
        if (SelectSlots_Same(at, (SelectSquare){SELECT_RANDOM_COLUMN, SELECT_RANDOM_ROW})) {
            continue;
        }
        if (turn < rows) {
            slots->own[row[turn++]] = at;
        } else {
            slots->square[slots->spare++] = at;
        }
    }
}

/**
 * Finds the character of the cartridge a square belongs to, locked or not.
 * @param slots The squares.
 * @param at The square.
 * @return The roster row, or -1 for a square of none of them.
 */
static inline int SelectSlots_RosterAt(const SelectSlots *slots, SelectSquare at) {
    for (int i = 0; at.column >= 0 && i < UI_SELECT_ROSTER; i++) {
        if (SelectSlots_Same(slots->own[i], at)) {
            return i;
        }
    }
    return -1;
}

/**
 * Finds the pack character in a square. One that a play mode shows faded has its square as any other.
 * @param slots The squares.
 * @param at The square.
 * @return Its place in the cast, or -1 for a square with none.
 */
static inline int SelectSlots_PackAt(const SelectSlots *slots, SelectSquare at) {
    int turn = slots->spare + (at.column - SELECT_RING_HOME) * SELECT_RING_ROWS + at.row;
    if (at.column < SELECT_RING_HOME) {
        turn = 0;
        while (turn < slots->spare && !SelectSlots_Same(slots->square[turn], at)) {
            turn++;
        }
        if (turn == slots->spare) {
            return -1;
        }
    }
    return turn < slots->shown ? slots->place[turn] : -1;
}

/**
 * Finds the square of a pack character.
 * @param slots The squares.
 * @param place Its place in the cast, any number.
 * @param at Receives the square, unchanged for a character with none.
 * @return Whether it has one.
 */
static inline bool SelectSlots_PackSquare(const SelectSlots *slots, int place, SelectSquare *at) {
    int turn = 0;
    for (int end = slots->shown; turn < end;) {
        const int middle = turn + (end - turn) / 2;
        if (slots->place[middle] < place) {
            turn = middle + 1;
        } else {
            end = middle;
        }
    }
    if (turn == slots->shown || slots->place[turn] != place) {
        return false;
    }
    const int past = turn - slots->spare;
    *at = past < 0 ? slots->square[turn] : (SelectSquare){SELECT_RING_HOME + past / SELECT_RING_ROWS, past % SELECT_RING_ROWS};
    return true;
}

/*
 * The question mark stands in the middle of the grid at every turn of the ring. The characters of its row go round without it: they
 * stand in line, each a place further than its column where that lies past the question mark, and an empty place closes the round, so
 * a lap of the row is as long as one of the others. A ring the window holds whole does not turn, and every square is in its column.
 */

/** Tells whether the squares of a row go round without the question mark. */
static inline bool SelectSlots_RowTurns(SelectWindow window, int row) {
    return row == SELECT_RANDOM_ROW && window.shown < window.columns;
}

/**
 * Finds the square that stands in a slot.
 * @param window The window.
 * @param slot The slot, in the window or past it.
 * @param row The row.
 * @return The square. The empty place of the row of the question mark has the column -1, which no character has.
 */
static inline SelectSquare SelectSlots_At(SelectWindow window, int slot, int row) {
    if (!SelectSlots_RowTurns(window, row)) {
        return (SelectSquare){SelectRing_Column(window, slot), row};
    }
    if (slot == SELECT_RANDOM_COLUMN) {
        return (SelectSquare){SELECT_RANDOM_COLUMN, SELECT_RANDOM_ROW};
    }
    const int along = SelectRing_Wrap(window.turn + slot - (slot > SELECT_RANDOM_COLUMN), window.columns);
    return (SelectSquare){along == window.columns - 1 ? -1 : along + (along >= SELECT_RANDOM_COLUMN), row};
}

/**
 * Finds the slot of a square.
 * @param window The window.
 * @param at The square.
 * @param slot Receives the slot, past the right end of the window for one that is not in it.
 * @return Whether it is in the window.
 */
static inline bool SelectSlots_Slot(SelectWindow window, SelectSquare at, int *slot) {
    if (!SelectSlots_RowTurns(window, at.row)) {
        return SelectRing_Slot(window, at.column, slot);
    }
    if (at.column == SELECT_RANDOM_COLUMN) {
        *slot = SELECT_RANDOM_COLUMN;
        return true;
    }
    const int along = at.column - (at.column > SELECT_RANDOM_COLUMN);
    const int place = window.first + SelectRing_Wrap(along - window.turn - window.first, window.columns);
    *slot = place + (place >= SELECT_RANDOM_COLUMN);
    return *slot < window.first + window.shown;
}

/**
 * Finds the turn that brings a square into the window by the shorter way, the right one for two ways as long.
 * @param window The window.
 * @param at The square.
 * @return The turn, the one of the window for a square it shows.
 */
static inline int SelectSlots_Reveal(SelectWindow window, SelectSquare at) {
    int slot = 0;
    if (SelectSlots_Slot(window, at, &slot)) {
        return window.turn;
    }
    if (!SelectSlots_RowTurns(window, at.row)) {
        return SelectRing_Reveal(window, at.column);
    }
    const int along = at.column - (at.column > SELECT_RANDOM_COLUMN), last = window.first + window.shown - 2;
    const int right = SelectRing_Wrap(along - window.turn - last, window.columns);
    const int left = SelectRing_Wrap(window.turn + window.first - along, window.columns);
    return SelectRing_Wrap(along - (right <= left ? last : window.first), window.columns);
}

#endif
