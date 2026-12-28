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
#include "modes/modes.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/screens/mode_words.h"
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

/**
 * Gives a pack arena, in the order of the packs and of the arenas of each. A hidden arena is left out, and so is one that
 * lists no mode a menu can start.
 * @param index From 0.
 * @return The arena, nullptr outside the list.
 */
const Pack_Arena *Setup_PackArena(int index) {
    for (size_t i = 0; index >= 0 && i < Pack_AdditiveCount(); i++) {
        const Pack_Additive *pack = Pack_AdditiveAt(i);
        for (size_t a = 0; a < pack->arena_count; a++) {
            const bool offered = !pack->arenas[a].hidden && (pack->arenas[a].modes & PACK_MODES_OFFERED) != 0;
            if (offered && index-- == 0) {
                return &pack->arenas[a];
            }
        }
    }
    return nullptr;
}

/**
 * Lists the modes of the pack arena the state names: those of the cartridge that the arena lists, then every mode that needs
 * nothing but places to start from. An arena of the cartridge has no such list, since its column is its mode.
 * @param match Shared setup state.
 */
static void setup_load_kinds(MatchState *match) {
    static const Pack_Mode order[] = {PACK_MODE_FRAG, PACK_MODE_TEAM, PACK_MODE_TAG, PACK_MODE_FLAG};
    const Pack_Arena *arena = match->category == MATCH_CATEGORY_PACK ? Setup_PackArena(match->selection - 1) : nullptr;
    const MoTechGameModes *modes = Modes_All();

    match->kind_count = 0;
    match->kind_chosen = 0;
    for (size_t i = 0; arena && i < sizeof order / sizeof order[0]; i++) {
        if (Pack_ArenaPlays(arena, order[i])) {
            match->kind[match->kind_count++] = (MatchKind){(int)order[i], ModeTypeTitle((int)order[i])};
        }
    }
    for (uint32_t i = 0; arena && i < modes->count; i++) {
        if (Modes_PlaysAnywhere(modes->defs[i])) {
            match->kind[match->kind_count++] = (MatchKind){MODES_KIND_FIRST + (int)i, modes->defs[i]->title};
        }
    }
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
 * Reads the entry count of the category the state names, the modes of its entry and the name of it.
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
    setup_load_kinds(match);
    match->selection_count = match->category == MATCH_CATEGORY_PACK
                                 ? match->packs + 1
                                 : ScenarioSetup_GetCategoryEntryCount(ScenarioSetup_CategoryToList(match->category));
    if (match->selection_count <= 0) {
        return MOTECH_ERR_INVALID;
    }
    return setup_name_entry(match);
}

/**
 * Reads the arena catalogue sizes into the shared state once per visit.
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

int Setup_ChooseKind(int row) {
    MatchState *match = Match_StateGet();
    const int place = row - MATCH_ROW_KIND;

    if (place < 0 || place >= match->kind_count) {
        return MOTECH_ERR_NOT_FOUND;
    }
    match->kind_chosen = place;
    return UI_ScreenRefresh(MATCH_SCREEN_MODES);
}

int Setup_Confirm(void) {
    const MatchState *match = Match_StateGet();

    if (match->selection_count <= 0) {
        return MOTECH_ERR_INVALID;
    }
    ScenarioSetup_ClearFlagBits();
    if (match->category == MATCH_CATEGORY_PACK) {
        const Pack_Arena *arena = Setup_PackArena(match->selection - 1);
        if (!arena || match->kind_chosen >= match->kind_count) {
            return MOTECH_ERR_INVALID;
        }
        ScenarioSetup_SetCupCategory(SETUP_NO_CUP);
        ScenarioSetup_SetCupStageCount(match->selection);
        Random_SetSelectedStage(match->kind[match->kind_chosen].type, (s32)arena->level);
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
