/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_select_ring.c
 * @brief The ring of columns of character select: its size, the window each shape of screen holds on it, the wrap of both
 *        ends and the turn that brings a column back.
 */
#include <limits.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../screens/select_ring.h"

/** The grid takes three columns and every six pack characters one more, a part of six too. */
static void check_columns(void) {
    static const int packs[] = {0, 1, 6, 7, 24, 25, 65535};
    static const int columns[] = {3, 4, 4, 5, 7, 8, 10926};
    for (size_t i = 0; i < sizeof packs / sizeof packs[0]; i++)
        Test_Check(SelectRing_Columns(packs[i]) == columns[i], "the columns of a cast");
}

/** A page holds one column more on each side for every 68 cells past 306, at 4:3, 16:9, 21:9 and 32:9. */
static void check_sides(void) {
    static const float cells[] = {0.0f, 284.0f, 296.0f, 306.0f, 371.0f, 373.0f, 394.7f, 510.0f, 789.0f, 100000.0f};
    static const int sides[] = {0, 0, 0, 0, 0, 1, 1, 3, 7, SELECT_RING_SIDES_MAX};
    for (size_t i = 0; i < sizeof cells / sizeof cells[0]; i++)
        Test_Check(SelectRing_Sides(cells[i]) == sides[i], "the columns a page has room for");
}

/** A window that holds the ring shows each column once around the grid and never turns. */
static void check_fit(void) {
    for (int columns = 3; columns <= 17; columns++) {
        const SelectWindow window = SelectRing_Window(columns, SELECT_RING_SIDES_MAX, 5);
        bool seen[17] = {0};
        for (int slot = window.first; slot < window.first + window.shown; slot++)
            seen[SelectRing_Column(window, slot)] = true;
        for (int column = 0; column < columns; column++) {
            int slot = 0;
            Test_Check(seen[column] && SelectRing_Slot(window, column, &slot), "every column is shown");
            Test_Check(SelectRing_Reveal(window, column) == 0, "and needs no turn");
        }
        Test_Check(window.shown == columns && window.turn == 0 && window.first <= 0 && window.first + columns >= 3,
                   "with the grid in the window");
    }
}

/** A longer ring shows a window that wraps at both ends, and turns the shorter way to a column past it. */
static void check_turns(void) {
    static const int turns[] = {0, 1, 12, 13, -1, INT_MAX, INT_MIN};
    for (size_t t = 0; t < sizeof turns / sizeof turns[0]; t++) {
        for (int sides = 0; sides <= 3; sides++) {
            const SelectWindow window = SelectRing_Window(13, sides, turns[t]);
            Test_Check(window.turn == SelectRing_Wrap(turns[t], 13) && window.shown == 3 + 2 * sides, "the window turns");
            for (int column = 0; column < 13; column++) {
                int slot = 0;
                const bool in = SelectRing_Slot(window, column, &slot);
                const SelectWindow turned = SelectRing_Window(13, sides, SelectRing_Reveal(window, column));
                Test_Check(SelectRing_Slot(turned, column, &slot), "a turn brings every column into the window");
                Test_Check(!in || turned.turn == window.turn, "a column on the screen turns nothing");
                Test_Check(in || slot == turned.first || slot == turned.first + turned.shown - 1,
                           "a column from past the window comes in at an edge");
            }
        }
    }
    const SelectWindow window = SelectRing_Window(13, 0, 0);
    Test_Check(SelectRing_Reveal(window, 3) == 1, "one past the right edge turns one on");
    Test_Check(SelectRing_Reveal(window, 12) == 12, "one past the left edge turns one back across the end");
}

int main(void) {
    check_columns();
    check_sides();
    check_fit();
    check_turns();
    return 0;
}
