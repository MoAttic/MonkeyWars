/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Arena lists, cup progress and cup stage draws of the scenario setup.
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
extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Defs_SetBitValue(void *, s32, s32);
extern void Random_SetSelectedStage(s32, s32);

/** Arenas the catalogue holds. */
static constexpr int CUP_ARENA_COUNT = 40;

/** Draws a cup stage may take before the draw gives up on a fresh one. */
static constexpr int CUP_MAX_DRAWS = 15001;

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
 * Maps a setup category to its arena list.
 * @param category Setup category.
 * @return List index, 0 for an unknown category.
 */
int ScenarioSetup_CategoryToList(int category) {
    switch (category) {
    case 2:
        return 1;
    case 1:
        return 3;
    case 0:
        return 2;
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

/**
 * Stores the cup category the match plays, -1 for none.
 * @param value Cup category.
 */
void ScenarioSetup_SetCupCategory(s32 value) {
    g_scenarioCupProgress.index = value;
}

/**
 * Stores how many stages of the cup were played.
 * @param value Stage count.
 */
void ScenarioSetup_SetCupStageCount(s32 value) {
    g_scenarioCupProgress.stages = value;
}

/**
 * Tells whether a cup is selected.
 * @return 1 when the cup category is not -1.
 */
s32 ScenarioSetup_IsCupSelected(void) {
    return g_scenarioCupProgress.index != -1;
}

/**
 * Counts the stages of a cup.
 * @param cup Cup category.
 * @return Stage count, 0 for an unknown category.
 */
static s32 cup_stages(s32 cup) {
    return ScenarioSetup_GetCategoryEntryCount(cup);
}

/**
 * Tells whether the cup is over. No cup selected counts as over.
 * @return 1 when every stage was played or no cup is selected.
 */
s32 ScenarioSetup_IsCupComplete(void) {
    if (g_scenarioCupProgress.index < 0) {
        return 1;
    }
    return g_scenarioCupProgress.stages >= cup_stages(g_scenarioCupProgress.index) - 1;
}

/** Clears the played stage bits of the cup. */
void ScenarioSetup_ClearFlagBits(void) {
    for (int i = 0; i < CUP_ARENA_COUNT; i++) {
        Defs_SetBitValue(g_scenarioCupProgress.played, i, 0);
    }
}

/**
 * Starts the next stage of the cup at a random stage it has not played.
 * @return 1 when a stage started, 0 when the cup is over.
 */
s32 ScenarioSetup_StartRandomCupStage(void) {
    const s32 cup = g_scenarioCupProgress.index;
    const s32 size = cup_stages(cup) - 1;
    const s32 *table = cup_table(cup);
    s32 stage = 0;
    int slot;

    if (table == nullptr || ScenarioSetup_IsCupComplete() != 0) {
        return 0;
    }
    for (int draws = 0; draws < CUP_MAX_DRAWS; draws++) {
        stage = Graphu64_NextRandom() % size + 1;
        if (Defs_TestBit(g_scenarioCupProgress.played, stage) == 0) {
            Defs_SetBitValue(g_scenarioCupProgress.played, stage, 1);
            break;
        }
    }
    g_scenarioCupProgress.stages++;
    slot = cup_find_key(table[stage]);
    Random_SetSelectedStage(cup, slot < 0 ? 0 : g_scenarioCatalogueWidgetPairs[slot].value);
    return 1;
}
