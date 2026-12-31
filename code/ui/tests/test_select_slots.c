/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_select_slots.c
 * @brief Who stands in which square of character select: the own squares of the cartridge's characters, the pack characters
 *        that fill the squares of the locked ones and the columns after the grid, and what an unlock moves.
 */
#include <limits.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../screens/select_slots.h"

/** The bit of a character in a set of unlocked ones. */
static unsigned bit(int character) {
    return 1U << (unsigned)character;
}

/** Roster rows by where they stand: the top left square, the one under it, and the bottom right one. */
enum { TOP_LEFT = 9, UNDER_IT = 10, BOTTOM_RIGHT = 14 };

static SelectSlots s_slots;
static bool s_hidden[SELECT_SLOTS_CAST];

static bool hidden_at(int place) {
    return s_hidden[place];
}

/** Places a cast over a roster given as one bit for each unlocked character. */
static void fill(unsigned unlocked, int packs) {
    bool open[UI_SELECT_ROSTER];
    for (int i = 0; i < UI_SELECT_ROSTER; i++)
        open[i] = (unlocked & bit(i)) != 0;
    SelectSlots_Fill(&s_slots, open, packs, packs > 0 ? hidden_at : nullptr);
}

/** Tells whether a pack character stands in a square, asked both ways. */
static bool stands(int place, int column, int row) {
    SelectSquare at = {-1, -1};
    return SelectSlots_PackSquare(&s_slots, place, &at) && SelectSlots_Same(at, (SelectSquare){column, row}) &&
           SelectSlots_PackAt(&s_slots, at) == place;
}

static const unsigned EVERYONE = 0x1FFFF; /* all seventeen */

/** Each character of the cartridge has a square of the grid to itself, and none has the one of the question mark. */
static void check_own_squares(void) {
    for (int i = 0; i < UI_SELECT_ROSTER; i++) {
        const SelectSquare at = SelectSlots_Own(i);
        Test_Check(at.column >= 0 && at.column < SELECT_RING_HOME && at.row >= 0 && at.row < SELECT_RING_ROWS, "in the grid");
        Test_Check(SelectSlots_Owner(at) == i, "one owner to a square");
    }
    Test_Check(SelectSlots_Owner((SelectSquare){SELECT_RANDOM_COLUMN, SELECT_RANDOM_ROW}) == -1, "the question mark has its own");
    Test_Check(SelectSlots_Owner((SelectSquare){SELECT_RING_HOME, 0}) == -1, "nobody owns a square past the grid");
}

/** With the whole roster unlocked the cast has the columns after the grid, six to a column. */
static void check_whole_roster(void) {
    fill(EVERYONE, 8);
    Test_Check(s_slots.spare == 0 && SelectSlots_Columns(s_slots.spare, s_slots.shown) == 5, "eight need two columns");
    Test_Check(stands(0, 3, 0) && stands(5, 3, 5) && stands(6, 4, 0) && stands(7, 4, 1), "top to bottom, column by column");
    Test_Check(SelectSlots_PackAt(&s_slots, (SelectSquare){4, 2}) == -1, "the rest of the last column is empty");
}

/** With nobody unlocked the cast fills the grid from the top left, around the question mark, before it takes a column. */
static void check_locked_roster(void) {
    fill(0, 18);
    Test_Check(s_slots.spare == 17, "every square but the question mark is to spare");
    Test_Check(stands(0, 0, 0) && stands(1, 1, 0) && stands(2, 2, 0) && stands(3, 0, 1), "left to right, then the next row");
    Test_Check(stands(6, 0, 2) && stands(7, 2, 2), "and around the question mark");
    Test_Check(stands(16, 2, 5) && stands(17, 3, 0), "the first one the grid has no room for starts a column");
    Test_Check(SelectSlots_Columns(17, 17) == 3 && SelectSlots_Columns(17, 18) == 4, "which the ring has only then");
}

/** An unlock gives the character its own square back and moves the pack characters after it on by one. */
static void check_unlock(void) {
    const unsigned before = EVERYONE & ~(bit(TOP_LEFT) | bit(UNDER_IT) | bit(BOTTOM_RIGHT));
    fill(before, 4);
    Test_Check(stands(0, 0, 0) && stands(1, 0, 1) && stands(2, 2, 5) && stands(3, 3, 0), "three fill the grid and one is past it");

    fill(before | bit(UNDER_IT), 4);
    Test_Check(SelectSlots_PackAt(&s_slots, SelectSlots_Own(UNDER_IT)) == -1, "the unlocked character has its square");
    Test_Check(stands(0, 0, 0) && stands(1, 2, 5) && stands(2, 3, 0) && stands(3, 3, 1), "the others move to what is left");

    fill(before, 4);
    Test_Check(stands(1, 0, 1), "the same unlocks give the same squares again");
}

/** Whatever is unlocked, no pack character has the square of an unlocked one, and each on show has one square. */
static void check_every_unlock(void) {
    static const int casts[] = {0, 1, 17, 40};
    for (size_t c = 0; c < sizeof casts / sizeof casts[0]; c++) {
        for (unsigned unlocked = 0; unlocked <= EVERYONE; unlocked += 13) {
            fill(unlocked, casts[c]);
            int found = 0;
            const int squares = SelectSlots_Columns(s_slots.spare, s_slots.shown) * SELECT_RING_ROWS;
            for (int i = 0; i < squares; i++) {
                const SelectSquare at = {i / SELECT_RING_ROWS, i % SELECT_RING_ROWS};
                const int place = SelectSlots_PackAt(&s_slots, at), owner = SelectSlots_Owner(at);
                if (place < 0)
                    continue;
                found++;
                Test_Check(stands(place, at.column, at.row), "the square and the character name each other");
                Test_Check(at.column >= SELECT_RING_HOME || (owner >= 0 && (unlocked & bit(owner)) == 0),
                           "in the grid it has the square of a locked character");
            }
            Test_Check(found == casts[c], "the ring holds the whole cast");
        }
    }
}

/** A hidden pack character has no square and leaves no gap, so a cast of one pack closes up into the grid. */
static void check_hidden(void) {
    enum { OTHERS = 30, OWN = 5 };
    memset(s_hidden, true, OTHERS);
    fill(0, OTHERS + OWN);
    Test_Check(s_slots.shown == OWN && SelectSlots_Columns(s_slots.spare, s_slots.shown) == SELECT_RING_HOME, "the grid is enough");
    Test_Check(stands(OTHERS, 0, 0) && stands(OTHERS + 4, 1, 1), "the ones on show start in its first square");
    SelectSquare at = {7, 7};
    Test_Check(!SelectSlots_PackSquare(&s_slots, 0, &at) && at.column == 7, "a hidden one has no square");
    memset(s_hidden, false, sizeof s_hidden);
}

/** Places a category of some characters of the cartridge and a cast close together. */
static void gather(unsigned shown, int packs) {
    bool open[UI_SELECT_ROSTER];
    for (int i = 0; i < UI_SELECT_ROSTER; i++)
        open[i] = (shown & bit(i)) != 0;
    SelectSlots_Gather(&s_slots, open, packs, packs > 0 ? hidden_at : nullptr);
}

/** The square a character of the cartridge has, asked both ways. */
static bool roster_stands(int character, int column, int row) {
    const SelectSquare at = {column, row};
    return SelectSlots_Same(s_slots.own[character], at) && SelectSlots_RosterAt(&s_slots, at) == character;
}

/** One or two of a category stand beside the question mark, and more fill the grid from its first square and then the columns after it. */
static void check_gathered(void) {
    enum { RAPTOR = 15, MITES = 16 };
    gather(bit(RAPTOR) | bit(MITES), 0);
    Test_Check(roster_stands(RAPTOR, 0, 2) && roster_stands(MITES, 2, 2), "two stand on both sides of the question mark");
    Test_Check(s_slots.own[0].column == -1 && SelectSlots_RosterAt(&s_slots, (SelectSquare){-1, -1}) == -1, "the others have no square");
    Test_Check(SelectSlots_Columns(s_slots.spare, s_slots.shown) == SELECT_RING_HOME, "and the grid does not turn");
    gather(0, 1);
    Test_Check(stands(0, 0, 2), "one stands beside it too");
    gather(bit(RAPTOR), 1);
    Test_Check(roster_stands(RAPTOR, 0, 2) && stands(0, 2, 2), "the cast comes after the cartridge");
    gather(bit(RAPTOR) | bit(MITES), 1);
    Test_Check(roster_stands(RAPTOR, 0, 0) && roster_stands(MITES, 1, 0) && stands(0, 2, 0), "three start in the first row");
    gather(0, 18);
    Test_Check(stands(0, 0, 0) && stands(6, 0, 2) && stands(7, 2, 2) && stands(16, 2, 5) && stands(17, 3, 0) &&
                   SelectSlots_Columns(s_slots.spare, s_slots.shown) == 4,
               "a large cast fills the grid around the question mark and goes on after it");
    gather(EVERYONE, 1);
    Test_Check(s_slots.spare == 0 && stands(0, 3, 0), "a whole roster leaves it a column");
    fill(EVERYONE & ~bit(RAPTOR), 0);
    Test_Check(SelectSlots_Same(s_slots.own[RAPTOR], SelectSlots_Own(RAPTOR)), "without a category each has its own square again, also a locked one");
}

/** A place outside the cast has no square, and the largest cast fits. */
static void check_bounds(void) {
    static const int strangers[] = {-1, SELECT_SLOTS_CAST, INT_MAX, INT_MIN};
    fill(EVERYONE, SELECT_SLOTS_CAST);
    SelectSquare at;
    for (size_t i = 0; i < sizeof strangers / sizeof strangers[0]; i++)
        Test_Check(!SelectSlots_PackSquare(&s_slots, strangers[i], &at), "no square for a place the cast has not");
    const int last = SELECT_SLOTS_CAST - 1;
    Test_Check(stands(last, SELECT_RING_HOME + last / SELECT_RING_ROWS, last % SELECT_RING_ROWS), "the last of the largest cast");
}

/** The question mark stands in the middle at every turn, and its row goes round under it in step with the others. */
static void check_question(void) {
    for (int columns = SELECT_RING_HOME; columns <= 9; columns++) {
        for (int sides = 0; sides <= 2; sides++) {
            for (int turn = 0; turn < columns; turn++) {
                const SelectWindow window = SelectRing_Window(columns, sides, turn);
                const SelectWindow next = SelectRing_Window(columns, sides, turn + 1);
                const SelectSquare middle = SelectSlots_At(window, SELECT_RANDOM_COLUMN, SELECT_RANDOM_ROW);
                Test_Check(middle.column == SELECT_RANDOM_COLUMN && middle.row == SELECT_RANDOM_ROW, "the middle is always the question mark");
                int seen = 0;
                for (int slot = window.first; slot < window.first + window.shown; slot++) {
                    const SelectSquare at = SelectSlots_At(window, slot, SELECT_RANDOM_ROW);
                    int found = 0;
                    seen += at.column == SELECT_RANDOM_COLUMN;
                    Test_Check(at.column < 0 || (SelectSlots_Slot(window, at, &found) && found == slot), "a square and its slot name each other");
                    if (window.shown < columns && slot > window.first && slot != SELECT_RANDOM_COLUMN) {
                        const int to = slot - 1 == SELECT_RANDOM_COLUMN ? slot - 2 : slot - 1;
                        const SelectSquare moved = to >= window.first ? SelectSlots_At(next, to, SELECT_RANDOM_ROW) : at;
                        Test_Check(moved.column == at.column, "a step of the ring takes it one place on, past the question mark in one go");
                    }
                }
                Test_Check(seen == 1, "there is one question mark");
                for (int column = 0; column < columns; column++) {
                    const SelectSquare at = {column, SELECT_RANDOM_ROW};
                    const SelectWindow shown = SelectRing_Window(columns, sides, SelectSlots_Reveal(window, at));
                    int slot = 0;
                    Test_Check(SelectSlots_Slot(shown, at, &slot), "a turn brings every character of the row into the window");
                }
            }
        }
    }
}

int main(void) {
    check_question();
    check_own_squares();
    check_whole_roster();
    check_locked_roster();
    check_unlock();
    check_every_unlock();
    check_hidden();
    check_gathered();
    check_bounds();
    return 0;
}
