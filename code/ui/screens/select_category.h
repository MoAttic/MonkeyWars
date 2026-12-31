/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The categories of fighters the options input turns character select through. One that has nobody to choose is passed over.
 */
#ifndef UI_SELECT_CATEGORY_H
#define UI_SELECT_CATEGORY_H

#include <stdbool.h>

/** Whose portraits character select shows, in the order the strap turns. A new visit starts from all zeros, which is everybody. */
typedef enum SelectCategory {
    SELECT_CATEGORY_ALL,
    SELECT_CATEGORY_RAGE_WARS,  /* the characters of the cartridge */
    SELECT_CATEGORY_MELEE_ONLY, /* those with no gun of their own */
    SELECT_CATEGORY_MODS        /* the characters of the packs */
} SelectCategory;

/** The categories. */
constexpr int SELECT_CATEGORIES = SELECT_CATEGORY_MODS + 1;

/** Finds the words of a category on the strap. */
static inline const char *SelectCategory_Label(SelectCategory category) {
    switch (category) {
    case SELECT_CATEGORY_RAGE_WARS:
        return "RAGE WARS";
    case SELECT_CATEGORY_MELEE_ONLY:
        return "MELEE ONLY";
    case SELECT_CATEGORY_MODS:
        return "MODS";
    case SELECT_CATEGORY_ALL:
        break;
    }
    return "ALL";
}

/**
 * Finds the category a press of the strap turns to.
 * @param from The one in force.
 * @param has Tells whether somebody of a category may be chosen. Everybody is not asked for.
 * @return The next one that has somebody, everybody after the last one.
 */
static inline SelectCategory SelectCategory_Next(SelectCategory from, bool (*has)(SelectCategory category)) {
    for (int next = (int)from + 1; next < SELECT_CATEGORIES; next++) {
        if (has((SelectCategory)next)) {
            return (SelectCategory)next;
        }
    }
    return SELECT_CATEGORY_ALL;
}

/** Tells whether the few fighters of a category stand close together, not each in its own square of the grid of the cartridge. */
static inline bool SelectCategory_Gathers(SelectCategory category) {
    return category == SELECT_CATEGORY_MELEE_ONLY || category == SELECT_CATEGORY_MODS;
}

#endif
