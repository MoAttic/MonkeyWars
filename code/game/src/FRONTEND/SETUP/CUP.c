/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The arena lists of the cartridge, one for each of its match types.
 */
#include "COMMON/CONTROL.H"
#include "COMMON/SELF.H"
#include "TYPES.H"
#include "COMMON/MENU_OPTIONS_AND_RESULTS.H"
#include "FRONTEND/SETUP/CUP.H"

/** One arena of the catalogue: the screen key, an alternate key, a reserved word and the arena value. */
struct ArenaCatalogueEntry {
    int key, other, reserved, value;
};

extern struct ArenaCatalogueEntry g_scenarioCatalogueWidgetPairs[];
extern s32 g_scenarioArenaSelectionTable[];

/** Arenas the catalogue holds. */
static constexpr int CUP_ARENA_COUNT = 40;

/**
 * Looks up the arena table of one cup category.
 * @param cup Cup category 0 to 3.
 * @return The table, or null for another value.
 */
static const s32 *cup_table(s32 cup) {
    switch (cup) {
    case 0:
        return g_cupCategoryZeroArenaControls;
    case 1:
        return g_cupCategoryOneArenaControls;
    case 2:
        return g_cupCategoryTwoArenaControls;
    case 3:
        return g_cupCategoryThreeArenaControls;
    default:
        return nullptr;
    }
}

/**
 * Counts the entries of an arena list.
 * @param index List index: 0 gives 5, 1 gives 7, 2 gives 17, 3 gives 11.
 * @return Entry count, 0 for another index.
 */
int ScenarioSetup_GetCategoryEntryCount(int index) {
    switch (index) {
    case 0:
        return 5;
    case 1:
        return 7;
    case 2:
        return 17;
    case 3:
        return 11;
    default:
        return 0;
    }
}

/**
 * Finds the catalogue slot of a screen key.
 * @param key Screen key from an arena table.
 * @return Catalogue index, or -1 when the key is not in the catalogue.
 */
static int cup_find_key(s32 key) {
    for (int i = 0; i < CUP_ARENA_COUNT; i++) {
        if (g_scenarioCatalogueWidgetPairs[i].key == key) {
            return i;
        }
    }
    return -1;
}

/**
 * Resolves the arena a list entry names.
 * @param gameMode Cup category 0 to 3.
 * @param arenaSelection Entry of the list, 0 reads as 1.
 * @return Arena id, 0 for an unknown category or entry.
 */
s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection) {
    const s32 *table = cup_table(gameMode);
    int slot;

    if (table == nullptr || arenaSelection < 0 || arenaSelection >= ScenarioSetup_GetCategoryEntryCount(gameMode)) {
        return 0;
    }
    slot = cup_find_key(table[arenaSelection == 0 ? 1 : arenaSelection]);
    return slot < 0 ? 0 : g_scenarioArenaSelectionTable[(size_t)slot * 4u];
}
