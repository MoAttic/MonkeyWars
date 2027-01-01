/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The mode, the teams and the arena of Create Match (screens 20 and 20048), and the launch of the choice into a match.
 */
#include <ctype.h>
#include <string.h>

#include "../MATCH/MATCH_INTERNAL.h"
#include "COMMON/WORLD.H"
#include "FRONTEND/SETUP/SETUP.H"
#include "PORT/ACHIEVEMENTS.H"
#include "PORT/ARENA_ROTATION.H"
#include "TYPES.H"
#include "assets/pack_additive.h"
#include "modes/modes.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/ui_screen.h"

extern void Random_SetSelectedStage(s32 kind, s32 level);
extern void Scene_CopyLevelName(Shared_World *world, s32 level, void *name, s32 capacity);

/** The models of the modes of the cartridge, in the order its archive has them. */
enum { MODEL_BLOOD_LUST, MODEL_TEAM_BLOOD_LUST, MODEL_FRAG_TAG, MODEL_CAPTURE_THE_FLAG };
/** The modes of the cartridge stand before the registered ones. */
enum { PLACE_BLOOD_LUST, PLACE_FRAG_TAG, PLACE_CAPTURE_THE_FLAG, PLACE_MORE };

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
 * Finds a registered mode that plays on every arena with places to start from.
 * @param place Its place among them, from 0.
 * @param teams Whether teams are wanted.
 * @param out Receives the mode.
 * @return True for a mode, false past the last one.
 */
static bool mode_more(int place, bool teams, MatchMode *out) {
    const MoTechGameModes *modes = Modes_All();
    for (uint32_t i = 0; i < modes->count; i++) {
        const MoTechGameModeDef *mode = modes->defs[i];
        if (!Modes_PlaysAnywhere(mode) || place-- > 0) {
            continue;
        }
        const bool sides = (mode->traits & MOTECH_GAME_TRAIT_TEAMS) != 0;
        *out = (MatchMode){.type = MODES_KIND_FIRST + (int)i, .title = mode->title, .goal = mode->title, .model = -1,
                           .sides = sides && teams, .fixed = !sides};
        return true;
    }
    return false;
}

/**
 * Finds a mode of the mode page. The monkey of Frag Tag has no team, and the flag is carried for one.
 * @param place Its place, from 0.
 * @param teams Whether teams are wanted.
 * @param out Receives the mode.
 * @return True for a mode, false past the last one.
 */
static bool mode_at(int place, bool teams, MatchMode *out) {
    static const MatchMode own[PLACE_MORE] = {
        [PLACE_BLOOD_LUST] = {MODES_KIND_BLOOD_LUST, "mode_blood_lust", "mode_blood_lust", MODEL_BLOOD_LUST, false, false},
        [PLACE_FRAG_TAG] = {MODES_KIND_FRAG_TAG, "mode_frag_tag", "mode_frag_tag", MODEL_FRAG_TAG, false, true},
        [PLACE_CAPTURE_THE_FLAG] = {MODES_KIND_CAPTURE_THE_FLAG, "mode_capture_the_flag", "mode_capture_the_flag",
                                    MODEL_CAPTURE_THE_FLAG, true, true}};
    static const MatchMode hunt = {MODES_KIND_TEAM_BLOOD_LUST, "mode_blood_lust", "mode_team_blood_lust", MODEL_TEAM_BLOOD_LUST, true,
                                   false};
    if (place < 0) {
        return false;
    }
    if (place >= PLACE_MORE) {
        return mode_more(place - PLACE_MORE, teams, out);
    }
    *out = place == PLACE_BLOOD_LUST && teams ? hunt : own[place];
    return true;
}

/** Turns a name into capitals. */
static void capitals(char *name) {
    for (; *name != '\0'; name++) {
        *name = (char)toupper((unsigned char)*name);
    }
}

/**
 * Names an arena in capitals: by the name of its level, or by the title a pack gave it.
 * @param type The match type.
 * @param place Its place among the arenas of the type.
 * @param out Receives the name.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for no such arena or a level with no name.
 */
static int name_arena(int type, int place, char out[MATCH_ARENA_NAME_CAPACITY]) {
    const Pack_Arena *arena = Arenas_Pack(type, place);
    char name[MATCH_ARENA_NAME_CAPACITY] = "";
    if (arena != nullptr) {
        Com_Text(name, sizeof name, "%s", arena->title);
    } else if (place < Arenas_Count(type)) {
        Scene_CopyLevelName(&g_world, Arenas_Level(type, place), name, (s32)sizeof name - 1);
    }
    if (name[0] == '\0') {
        return MOTECH_ERR_NOT_FOUND;
    }
    capitals(name);
    Com_Text(out, MATCH_ARENA_NAME_CAPACITY, "%s", name);
    return MOTECH_OK;
}

const char *G_MatchArenaName(int place) {
    static char name[MATCH_ARENA_NAME_CAPACITY];
    if (name_arena(Match_StateGet()->mode.type, place, name) != MOTECH_OK) {
        name[0] = '\0';
    }
    return name;
}

/**
 * Sets the state to an entry of the mode in force and names it.
 * @param match The state.
 * @param entry The entry.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a level with no name.
 */
static int show_entry(MatchState *match, int entry) {
    const int type = match->mode.type, place = entry - MATCH_ENTRY_ARENA;
    match->entry = entry;
    match->plan[0] = '\0';
    match->packed = Arenas_Pack(type, place) != nullptr;
    match->level = match->packed ? -1 : (int)Arenas_Level(type, place);
    if (place < 0) {
        Com_Text(match->arena, sizeof match->arena, "%s", entry == MATCH_ENTRY_RANDOM ? "RANDOM" : "GAUNTLET");
        return MOTECH_OK;
    }
    return name_arena(type, place, match->arena);
}

/**
 * Finds the entry that stands for a level in the mode in force.
 * @param match The state.
 * @param level The level number of the arena before.
 * @return The entry, or the question mark where the mode does not play on the level.
 */
static int entry_of(const MatchState *match, s32 level) {
    for (int place = 0; place < match->arenas; place++) {
        if (Arenas_Level(match->mode.type, place) == level) {
            return MATCH_ENTRY_ARENA + place;
        }
    }
    return MATCH_ENTRY_RANDOM;
}

/**
 * Sets the state to a mode. RANDOM and GAUNTLET stand in every mode, and so does an arena both modes play on.
 * @param match The state, whose arena is the one of the mode before.
 * @param place The place of the mode.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no such mode or a mode with no arena, or MOTECH_ERR_NOT_FOUND for a level with no name.
 */
static int take_mode(MatchState *match, int place) {
    const s32 before = Arenas_Level(match->mode.type, match->entry - MATCH_ENTRY_ARENA);
    if (!mode_at(place, match->teams_wanted, &match->mode)) {
        return MOTECH_ERR_INVALID;
    }
    match->mode_place = place;
    match->arenas = Arenas_Count(match->mode.type);
    if (match->arenas <= 0) {
        return MOTECH_ERR_INVALID;
    }
    return show_entry(match, match->entry < MATCH_ENTRY_ARENA ? match->entry : entry_of(match, before));
}

/** Sets the state to Blood Lust on the question mark and counts the modes. */
static int start_setup(MatchState *match) {
    MatchMode mode;
    match->teams_wanted = false;
    match->mode = (MatchMode){.type = MODES_KIND_BLOOD_LUST};
    match->entry = MATCH_ENTRY_RANDOM;
    const int status = take_mode(match, PLACE_BLOOD_LUST);
    if (status != MOTECH_OK) {
        return status;
    }
    while (mode_at(match->mode_count, false, &mode)) {
        match->mode_count++;
    }
    return MOTECH_OK;
}

int Setup_Prepare(void) {
    static constexpr int FIRST_PLAYER = 0;
    MatchState *match = Match_StateGet();
    const int status = match->mode_count != 0 ? MOTECH_OK : start_setup(match);
    if (status == MOTECH_OK) {
        Awards_ModeRecord(FIRST_PLAYER, match->mode.type, &match->record);
    }
    return status;
}

void Setup_Release(void) {
    Match_StateGet()->mode_count = 0;
}

/**
 * Finds the mode of a match type among those of the mode page.
 * @param match The state, which counts the modes and says whether teams are wanted.
 * @param type The match type.
 * @return Its place, or -1 for none.
 */
static int place_of(const MatchState *match, int type) {
    MatchMode mode;
    for (int place = 0; place < match->mode_count; place++) {
        if (mode_at(place, match->teams_wanted, &mode) && mode.type == type) {
            return place;
        }
    }
    return -1;
}

int Setup_Return(int type, int level) {
    MatchState *match = Match_StateGet();
    const bool teams = match->teams_wanted; /* as the match was set up, for a mode that plays both ways */
    Setup_Release();
    const int started = start_setup(match);
    if (started != MOTECH_OK) {
        return started;
    }
    match->teams_wanted = teams;
    int place = place_of(match, type);
    if (place < 0) {
        match->teams_wanted = !teams;
        place = place_of(match, type);
    }
    if (place < 0) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const int taken = take_mode(match, place);
    return taken != MOTECH_OK ? taken : show_entry(match, entry_of(match, level));
}

int Setup_TurnMode(int delta) {
    MatchState *match = Match_StateGet();
    if (match->mode_count <= 0) {
        return MOTECH_ERR_INVALID;
    }
    const int way = delta < 0 ? match->mode_count - 1 : 1;
    const int status = take_mode(match, (match->mode_place + way) % match->mode_count);
    return status != MOTECH_OK ? status : UI_ScreenRefresh(MATCH_SCREEN_MODE);
}

int Setup_TurnSides(void) {
    MatchState *match = Match_StateGet();
    if (match->mode.fixed) {
        return MOTECH_OK;
    }
    match->teams_wanted = !match->mode.sides;
    const int status = take_mode(match, match->mode_place);
    return status != MOTECH_OK ? status : UI_ScreenRefresh(MATCH_SCREEN_MODE);
}

int Setup_Choose(int row) {
    MatchState *match = Match_StateGet();
    if (row < MATCH_ROW_ENTRY || row - MATCH_ROW_ENTRY >= MATCH_ENTRY_ARENA + match->arenas) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const int status = show_entry(match, row - MATCH_ROW_ENTRY);
    return status != MOTECH_OK ? status : UI_ScreenRefresh(MATCH_SCREEN_MAPS);
}

int Setup_Confirm(void) {
    const MatchState *match = Match_StateGet();
    if (match->mode_count <= 0) {
        return MOTECH_ERR_INVALID;
    }
    if (match->entry < MATCH_ENTRY_ARENA) {
        Rotation_Start(match->entry == MATCH_ENTRY_RANDOM ? ROTATION_RANDOM : ROTATION_GAUNTLET, match->mode.type);
        return Rotation_Next() ? MOTECH_OK : MOTECH_ERR_INVALID;
    }
    const s32 level = Arenas_Level(match->mode.type, match->entry - MATCH_ENTRY_ARENA);
    if (level < 0) {
        return MOTECH_ERR_INVALID;
    }
    Rotation_End();
    Random_SetSelectedStage(match->mode.type, level);
    return MOTECH_OK;
}
