/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_select_category.c
 * @brief The categories the strap of character select turns through: their words, their order and those nobody is in.
 */
#include <stddef.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../screens/select_category.h"

/** The categories somebody is in, one bit for each. */
static unsigned s_filled;

/**
 * Tells whether somebody is in a category.
 * @param category The category, never the one of everybody.
 * @return True for one of s_filled.
 */
static bool has(SelectCategory category) {
    Test_Check(category != SELECT_CATEGORY_ALL, "everybody is always there and is not asked for");
    return (s_filled >> (unsigned)category & 1U) != 0;
}

/** Each category has its words in capitals. */
static void check_labels(void) {
    static const char *const labels[SELECT_CATEGORIES] = {"ALL", "RAGE WARS", "MELEE ONLY", "MODS"};
    for (int i = 0; i < SELECT_CATEGORIES; i++) {
        Test_Check(strcmp(SelectCategory_Label((SelectCategory)i), labels[i]) == 0, "the strap has the words of the category");
    }
    Test_Check((SelectCategory){0} == SELECT_CATEGORY_ALL, "a new visit shows everybody");
}

/** From every category and whatever the others hold, a press goes to the next one with somebody and after the last one to everybody. */
static void check_turns(void) {
    for (s_filled = 0; s_filled < 1U << (unsigned)SELECT_CATEGORIES; s_filled += 2) {
        SelectCategory at = SELECT_CATEGORY_ALL;
        unsigned seen = 0;
        for (int press = 0; press < SELECT_CATEGORIES; press++) {
            const SelectCategory next = SelectCategory_Next(at, has);
            Test_Check(next == SELECT_CATEGORY_ALL || (next > at && has(next)), "a press never stops on an empty category");
            if (next == SELECT_CATEGORY_ALL) {
                break;
            }
            seen |= 1U << (unsigned)next;
            at = next;
        }
        Test_Check(seen == s_filled && SelectCategory_Next(at, has) == SELECT_CATEGORY_ALL, "a round shows each other one and ends on everybody");
    }
}

/** The cartridge keeps its grid, and a category of a few stands close together. */
static void check_gathers(void) {
    Test_Check(!SelectCategory_Gathers(SELECT_CATEGORY_ALL) && !SelectCategory_Gathers(SELECT_CATEGORY_RAGE_WARS), "the grid of the cartridge stays");
    Test_Check(SelectCategory_Gathers(SELECT_CATEGORY_MELEE_ONLY) && SelectCategory_Gathers(SELECT_CATEGORY_MODS), "the others close up");
}

/**
 * Runs the checks of the categories.
 * @return 0 when every check passed.
 */
int main(void) {
    check_labels();
    check_turns();
    check_gathers();
    return 0;
}
