/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Who stands in which square of character select. An unlocked character of the cartridge always has its own square of the
 * grid. The pack characters on show fill the squares of the locked ones, left to right and top to bottom, and after them the
 * columns of the ring behind the grid, top to bottom. The answer follows from the unlocks and the cast alone.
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

/** The square of the question mark, which no character takes. */
constexpr int SELECT_RANDOM_COLUMN = 1;
constexpr int SELECT_RANDOM_ROW = 2;

/** The squares the pack characters stand in. */
typedef struct SelectSlots {
    int spare;                             /* the squares of the grid no unlocked character has */
    SelectSquare square[UI_SELECT_ROSTER]; /* those squares, in the order they fill */
    int shown;                             /* the pack characters on show */
    uint16_t place[SELECT_SLOTS_CAST];     /* their places in the cast, rising */
} SelectSlots;

/**
 * Finds the own square of a character of the cartridge.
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
 * Finds the character of the cartridge whose own square one is.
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
 * Places the cast.
 * @param slots Receives the squares.
 * @param open Which characters of the cartridge are unlocked, by roster row.
 * @param packs The pack characters of the cast, 0 to SELECT_SLOTS_CAST.
 * @param hidden Tells whether the pack character at a place is not on show, which gives it no square. Not called without a cast.
 */
static inline void SelectSlots_Fill(SelectSlots *slots, const bool open[UI_SELECT_ROSTER], int packs, bool (*hidden)(int place)) {
    slots->spare = 0;
    slots->shown = 0;
    for (int i = 0; i < SELECT_SLOTS_GRID; i++) {
        const SelectSquare at = {i % SELECT_RING_HOME, i / SELECT_RING_HOME};
        const int owner = SelectSlots_Owner(at);
        if (owner >= 0 && !open[owner]) {
            slots->square[slots->spare++] = at;
        }
    }
    for (int place = 0; place < packs; place++) {
        if (!hidden(place)) {
            slots->place[slots->shown++] = (uint16_t)place;
        }
    }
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

#endif
