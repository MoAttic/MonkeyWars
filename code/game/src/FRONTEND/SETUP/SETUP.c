/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Arena category and entry state of the scenario and arena setup screen (screen 20), and its launch into a match.
 */
#include <ctype.h>
#include <stdio.h>

#include "../MATCH/MATCH_INTERNAL.h"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "assets/pack_additive.h"
#include "PORT/MENU_SOUND.H"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/ui_screen.h"

extern int ScenarioSetup_GetCategoryEntryCount(int index);
extern int ScenarioSetup_CategoryToList(int category);
extern s32 ScenarioSetup_ResolveArenaFromSelection(s32 gameMode, s32 arenaSelection);
extern void ScenarioSetup_ClearFlagBits(void);
extern void ScenarioSetup_SetCupCategory(s32 value);
extern void ScenarioSetup_SetCupStageCount(s32 value);
extern s32 ScenarioSetup_StartRandomCupStage(void);
extern void Random_SetSelectedStage(s32 kind, s32 level);
extern void Scene_CopyLevelName(Shared_World *world, s32 level, void *name, s32 capacity);

/** The cup category of a match that plays one arena and no cup. */
static constexpr s32 SETUP_NO_CUP = -1;

/** The match type a pack arena plays, the list of Blood Lust. */
static constexpr s32 SETUP_PACK_LIST = 2;

/**
 * Gives a pack arena, in the order of the packs and of the arenas of each. A hidden arena is left out.
 * @param index From 0.
 * @return The arena, nullptr outside the list.
 */
const Pack_Arena *Setup_PackArena(int index) {
    for (size_t i = 0; index >= 0 && i < Pack_AdditiveCount(); i++) {
        const Pack_Additive *pack = Pack_AdditiveAt(i);
        for (size_t a = 0; a < pack->arena_count; a++) {
            if (!pack->arenas[a].hidden && index-- == 0) {
                return &pack->arenas[a];
            }
        }
    }
    return nullptr;
}

/**
 * Names the entry the state holds: entry 0 is the cartridge's GAUNTLET, a cup of random stages, and any other entry is the
 * name of its level, or the title of its pack arena, in capitals.
 * @param match Shared setup state.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a level with no name.
 */
static int setup_name_entry(MatchState *match) {
    if (match->category == MATCH_CATEGORY_PACK) {
        const Pack_Arena *arena = Setup_PackArena(match->selection - 1);
        if (!arena) {
            return MOTECH_ERR_NOT_FOUND;
        }
        Com_Text(match->arena, sizeof match->arena, "%s", arena->title);
        for (char *at = match->arena; *at != '\0'; at++) {
            *at = (char)toupper((unsigned char)*at);
        }
        return MOTECH_OK;
    }
    if (match->selection == 0) {
        Com_Text(match->arena, sizeof match->arena, "GAUNTLET");
        return MOTECH_OK;
    }
    const s32 level = ScenarioSetup_ResolveArenaFromSelection(ScenarioSetup_CategoryToList(match->category), match->selection);
    char name[MATCH_ARENA_NAME_CAPACITY] = "";
    Scene_CopyLevelName(&g_world, level, name, (s32)sizeof name - 1);
    if (name[0] == '\0') {
        return MOTECH_ERR_NOT_FOUND;
    }
    for (size_t i = 0; i < sizeof name; i++) {
        match->arena[i] = (char)toupper((unsigned char)name[i]);
    }
    return MOTECH_OK;
}

/**
 * Reads the entry count of the category the state names, and the name of its entry.
 * @param match Shared setup state.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a category with no arenas, or MOTECH_ERR_NOT_FOUND for a level with no name.
 */
static int setup_load_entries(MatchState *match) {
    match->category_count = MATCH_CATEGORY_COUNT;
    match->packs = 0;
    while (Setup_PackArena(match->packs)) {
        match->packs++;
    }
    match->plan[0] = '\0';
    match->selection_count = match->category == MATCH_CATEGORY_PACK
                                 ? match->packs + 1
                                 : ScenarioSetup_GetCategoryEntryCount(ScenarioSetup_CategoryToList(match->category));
    if (match->selection_count <= 0) {
        return MOTECH_ERR_INVALID;
    }
    return setup_name_entry(match);
}

/**
 * Reads the arena catalogue sizes into the shared state and plays the open cue once per visit.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
int Setup_Prepare(void) {
    MatchState *match = Match_StateGet();

    if (match->category_count != 0) {
        return MOTECH_OK;
    }
    match->category = 0;
    match->selection = 0;
    int status = setup_load_entries(match);
    if (status != MOTECH_OK) {
        return status;
    }
    (void)G_MenuSound(MENU_ACT_CONFIRM, nullptr);
    return MOTECH_OK;
}

/** Forgets the arena catalogue sizes so the next visit prepares them again. */
void Setup_Release(void) {
    MatchState *match = Match_StateGet();

    match->category_count = 0;
    match->selection_count = 0;
}

int Setup_Choose(int row) {
    MatchState *match = Match_StateGet();

    if (row < MATCH_ROW_ENTRY) {
        return MOTECH_ERR_NOT_FOUND;
    }
    int category = (row - MATCH_ROW_ENTRY) / MATCH_ENTRY_STRIDE;
    int entry = (row - MATCH_ROW_ENTRY) % MATCH_ENTRY_STRIDE;

    if (row >= MATCH_ROW_PACK) {
        if (!Setup_PackArena(row - MATCH_ROW_PACK)) {
            return MOTECH_ERR_NOT_FOUND;
        }
        category = MATCH_CATEGORY_PACK;
        entry = row - MATCH_ROW_PACK + 1;
    } else if (category >= MATCH_CATEGORY_COUNT ||
               entry >= ScenarioSetup_GetCategoryEntryCount(ScenarioSetup_CategoryToList(category))) {
        return MOTECH_ERR_NOT_FOUND;
    }
    match->category = category;
    match->selection = entry;
    const int status = setup_load_entries(match);
    return status != MOTECH_OK ? status : UI_ScreenRefresh(MATCH_SCREEN_SCENARIO);
}

int Setup_Confirm(void) {
    const MatchState *match = Match_StateGet();

    if (match->selection_count <= 0) {
        return MOTECH_ERR_INVALID;
    }
    ScenarioSetup_ClearFlagBits();
    if (match->category == MATCH_CATEGORY_PACK) {
        const Pack_Arena *arena = Setup_PackArena(match->selection - 1);
        if (!arena) {
            return MOTECH_ERR_INVALID;
        }
        ScenarioSetup_SetCupCategory(SETUP_NO_CUP);
        ScenarioSetup_SetCupStageCount(match->selection);
        Random_SetSelectedStage(SETUP_PACK_LIST, (s32)arena->level);
        return MOTECH_OK;
    }
    const int list = ScenarioSetup_CategoryToList(match->category);
    if (match->selection == 0) {
        ScenarioSetup_SetCupCategory(list);
        ScenarioSetup_SetCupStageCount(0);
        return ScenarioSetup_StartRandomCupStage() != 0 ? MOTECH_OK : MOTECH_ERR_INVALID;
    }
    ScenarioSetup_SetCupCategory(SETUP_NO_CUP);
    ScenarioSetup_SetCupStageCount(match->selection);
    Random_SetSelectedStage(list, ScenarioSetup_ResolveArenaFromSelection(list, match->selection));
    return MOTECH_OK;
}
