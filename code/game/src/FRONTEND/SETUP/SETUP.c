/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Arena category and entry state of the scenario and arena setup screen (screen 20), and its launch into a match.
 */
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "../MATCH/MATCH_INTERNAL.h"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "assets/pack_additive.h"
#include "modes/modes.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/screens/mode_words.h"
#include "ui/ui_screen.h"
#include "FRONTEND/SETUP/SETUP.H"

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
 * Finds a mode that plays on every map with places to start from. One that takes teams follows itself a second time with them.
 * @param place Its place among them, from 0.
 * @return The mode, with no title past the last one.
 */
static MatchKind setup_extra(int place) {
    const MoTechGameModes *modes = Modes_All();
    for (uint32_t i = 0; i < modes->count; i++) {
        const MoTechGameModeDef *mode = modes->defs[i];
        const int ways = (mode->traits & MOTECH_GAME_TRAIT_TEAMS) != 0 ? 2 : 1;
        if (!Modes_PlaysAnywhere(mode)) {
            continue;
        }
        if (place < ways) {
            return (MatchKind){MODES_KIND_FIRST + (int)i, mode->title, place == 1};
        }
        place -= ways;
    }
    return (MatchKind){0};
}

/**
 * Lists the modes of the pack arena the state names: those of the cartridge that the arena lists, then every mode that needs
 * nothing but places to start from. An arena of the cartridge has no such list, since its column is its mode.
 * @param match Shared setup state.
 */
static void setup_load_kinds(MatchState *match) {
    static const Pack_Mode order[] = {PACK_MODE_FRAG, PACK_MODE_TEAM, PACK_MODE_TAG, PACK_MODE_FLAG};
    const Pack_Arena *arena = match->category == MATCH_CATEGORY_PACK ? Setup_PackArena(match->selection - 1) : nullptr;

    match->kind_count = 0;
    match->kind_chosen = 0;
    for (size_t i = 0; arena && i < sizeof order / sizeof order[0]; i++) {
        if (Pack_ArenaPlays(arena, order[i])) {
            const bool sides = order[i] == PACK_MODE_TEAM || order[i] == PACK_MODE_FLAG;
            match->kind[match->kind_count++] = (MatchKind){(int)order[i], ModeTypeTitle((int)order[i]), sides};
        }
    }
    for (int place = 0; arena && setup_extra(place).title; place++) {
        match->kind[match->kind_count++] = setup_extra(place);
    }
}

/** Turns a name into capitals. */
static void capitals(char *name) {
    for (; *name != '\0'; name++) {
        *name = (char)toupper((unsigned char)*name);
    }
}

/**
 * Names an entry of the category the state holds: entry 0 is the cartridge's GAUNTLET, a cup of random stages, and any other entry
 * is the name of its level, or the title of its pack arena, in capitals.
 * @param match Shared setup state.
 * @param entry The entry.
 * @param out Receives the name.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a level with no name.
 */
static int setup_name_entry(const MatchState *match, int entry, char out[MATCH_ARENA_NAME_CAPACITY]) {
    if (match->category == MATCH_CATEGORY_PACK) {
        const Pack_Arena *arena = Setup_PackArena(entry - 1);
        if (!arena) {
            return MOTECH_ERR_NOT_FOUND;
        }
        Com_Text(out, MATCH_ARENA_NAME_CAPACITY, "%s", arena->title);
        capitals(out);
        return MOTECH_OK;
    }
    if (entry == 0) {
        Com_Text(out, MATCH_ARENA_NAME_CAPACITY, "GAUNTLET");
        return MOTECH_OK;
    }
    const s32 level = ScenarioSetup_ResolveArenaFromSelection(ScenarioSetup_CategoryToList(match->category), entry);
    char name[MATCH_ARENA_NAME_CAPACITY] = "";
    Scene_CopyLevelName(&g_world, level, name, (s32)sizeof name - 1);
    if (name[0] == '\0') {
        return MOTECH_ERR_NOT_FOUND;
    }
    capitals(name);
    Com_Text(out, MATCH_ARENA_NAME_CAPACITY, "%s", name);
    return MOTECH_OK;
}

/**
 * Names the maps the page lists: every entry of a category of the cartridge, without its Gauntlet for a mode past the four, and of
 * the pack arenas as many as the page has room for, the chosen one among them.
 * @param match Shared setup state, its entry count read.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a level with no name.
 */
static int setup_list_maps(MatchState *match) {
    const bool pack = match->category == MATCH_CATEGORY_PACK;
    const int start = pack || match->extra.title ? 1 : 0;
    const int chosen = match->selection > start ? match->selection - start : 0;
    match->map_first = start + chosen / MATCH_MAPS_SHOWN * MATCH_MAPS_SHOWN;
    match->map_end = match->selection_count;
    match->map_count = 0;
    for (int entry = match->map_first; entry < match->map_end && match->map_count < MATCH_MAPS_SHOWN; entry++) {
        const int status = setup_name_entry(match, entry, match->map[match->map_count]);
        if (status != MOTECH_OK) {
            return status;
        }
        match->map_count++;
    }
    return MOTECH_OK;
}

/**
 * Reads the entry count of the category the state names, the modes of its entry, the name of it and those of the maps on show.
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
    const int status = setup_name_entry(match, match->selection, match->arena);
    return status != MOTECH_OK ? status : setup_list_maps(match);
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
    match->extra = (MatchKind){0};
    memset(match->last, 0, sizeof match->last);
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

/**
 * Sets the match to an entry, names it and its list and refreshes the page.
 * @param match Shared setup state.
 * @param category The category.
 * @param entry An entry of it.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a level with no name, or the refusal of the refresh.
 */
static int setup_go(MatchState *match, int category, int entry) {
    match->category = category;
    match->selection = entry;
    match->last[category] = entry;
    const int status = setup_load_entries(match);
    return status != MOTECH_OK ? status : UI_ScreenRefresh(MATCH_SCREEN_SCENARIO);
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
    if (category != 0 || entry == 0) {
        match->extra = (MatchKind){0}; /* a mode past the four plays on the maps of the first head alone, and no Gauntlet */
    }
    return setup_go(match, category, entry);
}

/**
 * Sets the match to a mode of the map page: the four heads, the modes past them and the pack arenas, in the order the page turns
 * through. The map the mode was left on stands again.
 * @param match Shared setup state.
 * @param place The place of the mode.
 * @param extras How many modes stand past the four.
 * @return MOTECH_OK or a negative MoTechStatus code.
 */
static int setup_set_mode(MatchState *match, int place, int extras) {
    const bool pack = place >= MATCH_CATEGORY_COUNT + extras;
    const bool own = place < MATCH_CATEGORY_COUNT;
    int category = own ? place : 0; /* a mode past the four plays on the maps of the first head */
    if (pack) {
        category = MATCH_CATEGORY_PACK;
    }
    const int last = match->last[category];
    match->extra = own || pack ? (MatchKind){0} : setup_extra(place - MATCH_CATEGORY_COUNT);
    return setup_go(match, category, last == 0 && !own ? 1 : last);
}

int Setup_TurnMode(int delta) {
    MatchState *match = Match_StateGet();
    int extras = 0, place = match->category;
    while (setup_extra(extras).title) {
        const MatchKind extra = setup_extra(extras);
        if (match->extra.title && extra.type == match->extra.type && extra.sides == match->extra.sides) {
            place = MATCH_CATEGORY_COUNT + extras;
        }
        extras++;
    }
    if (match->category == MATCH_CATEGORY_PACK) {
        place = MATCH_CATEGORY_COUNT + extras;
    }
    const int count = MATCH_CATEGORY_COUNT + extras + (match->packs > 0 ? 1 : 0);
    return setup_set_mode(match, (place + (delta < 0 ? count - 1 : 1)) % count, extras);
}

int Setup_ChooseHead(int row) {
    MatchState *match = Match_StateGet();
    const int category = row - MATCH_ROW_HEAD;
    const int last = match->packs > 0 ? MATCH_CATEGORY_PACK : MATCH_CATEGORY_COUNT - 1;
    if (category < 0 || category > last) {
        return MOTECH_ERR_NOT_FOUND;
    }
    if (category == MATCH_CATEGORY_PACK) {
        return setup_set_mode(match, MATCH_CATEGORY_COUNT, 0);
    }
    return setup_set_mode(match, category, 0);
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
    Random_SetSelectedStage(match->extra.title ? match->extra.type : list,
                            ScenarioSetup_ResolveArenaFromSelection(list, match->selection));
    return MOTECH_OK;
}
