/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The arenas of a match type and the rotation through them. See PORT/ARENA_ROTATION.H.
 */
#include "PORT/ARENA_ROTATION.H"

#include <stddef.h>

#include "COMMON/RESULTSOPTIONSSCREEN.H"
#include "FRONTEND/SETUP/CUP.H"
#include "FRONTEND/SETUP/SETUP.H"
#include "PORT/MODE_OBJECTS.H"
#include "modes/modes.h"

extern struct ResultsOptionEntry g_trialCatalogueStages[];
extern s32 Graphu64_NextRandom(void);
extern void Random_SetSelectedStage(s32 kind, s32 level);

/** The rotation in force. */
static struct {
    ArenaRotation kind;
    int type;
    int next;  /* the place of the next arena of a Gauntlet */
    s32 level; /* the level of the match before, -1 for none */
} s_rotation;

/**
 * Tells whether a match type plays on a level of the cartridge. A type with objects of its own plays on the levels of its own list,
 * where they stand, and every other type needs places to start from alone.
 * @param type The match type.
 * @param level The level.
 * @return True when it does.
 */
static bool level_takes(int type, s32 level) {
    if (!G_ModeNeedsObjects(type)) {
        return true;
    }
    for (int entry = 1; entry < ScenarioSetup_GetCategoryEntryCount(type); entry++) { /* entry 0 of a list is its heading */
        if (ScenarioSetup_ResolveArenaFromSelection(type, entry) == level) {
            return true;
        }
    }
    return false;
}

/* A match type of the cartridge is the mode of a pack arena with its number. */
static_assert((int)MODES_KIND_CAPTURE_THE_FLAG == (int)PACK_MODE_FLAG);
static_assert((int)MODES_KIND_FRAG_TAG == (int)PACK_MODE_TAG);
static_assert((int)MODES_KIND_BLOOD_LUST == (int)PACK_MODE_FRAG);
static_assert((int)MODES_KIND_TEAM_BLOOD_LUST == (int)PACK_MODE_TEAM);

/** Tells whether a pack arena takes a match type. */
static bool pack_takes(const Pack_Arena *arena, int type) {
    return type >= MODES_KIND_FIRST || Pack_ArenaPlays(arena, (Pack_Mode)type);
}

/** Counts the levels of the cartridge a match type plays on. */
static int cartridge_levels(int type) {
    int count = 0;
    for (int stage = 0; stage < TRIAL_CATALOGUE_COUNT; stage++) {
        count += level_takes(type, g_trialCatalogueStages[stage].second);
    }
    return count;
}

const Pack_Arena *Arenas_Pack(int type, int place) {
    if (place < 0) {
        return nullptr;
    }
    int left = place - cartridge_levels(type);
    const Pack_Arena *arena = nullptr;
    for (int i = 0; left >= 0 && (arena = Setup_PackArena(i)) != nullptr; i++) {
        if (pack_takes(arena, type) && left-- == 0) {
            return arena;
        }
    }
    return nullptr;
}

int Arenas_Count(int type) {
    int count = cartridge_levels(type);
    const Pack_Arena *arena = nullptr;
    for (int i = 0; (arena = Setup_PackArena(i)) != nullptr; i++) {
        count += pack_takes(arena, type);
    }
    return count;
}

s32 Arenas_Level(int type, int place) {
    for (int stage = 0, at = place; at >= 0 && stage < TRIAL_CATALOGUE_COUNT; stage++) {
        const s32 level = g_trialCatalogueStages[stage].second;
        if (level_takes(type, level) && at-- == 0) {
            return level;
        }
    }
    const Pack_Arena *arena = Arenas_Pack(type, place);
    return arena != nullptr ? (s32)arena->level : -1;
}

void Rotation_Start(ArenaRotation kind, int type) {
    s_rotation.kind = kind;
    s_rotation.type = type;
    s_rotation.next = 0;
    s_rotation.level = -1;
}

void Rotation_End(void) {
    s_rotation.kind = ROTATION_NONE;
}

bool Rotation_Runs(void) {
    return s_rotation.kind != ROTATION_NONE;
}

bool Rotation_Leads(void) {
    const int count = Rotation_Runs() ? Arenas_Count(s_rotation.type) : 0;
    const bool over = s_rotation.kind == ROTATION_GAUNTLET && s_rotation.next >= count;
    return count > 0 && !over;
}

/**
 * Draws an arena that is not the one of the match before.
 * @param count How many there are, above 0.
 * @return Its place.
 */
static int draw_place(int count) {
    const int place = (int)((u32)Graphu64_NextRandom() % (u32)count);
    if (count == 1 || Arenas_Level(s_rotation.type, place) != s_rotation.level) {
        return place;
    }
    return (place + 1 + (int)((u32)Graphu64_NextRandom() % (u32)(count - 1))) % count;
}

bool Rotation_Next(void) {
    if (!Rotation_Leads()) {
        return false;
    }
    const bool gauntlet = s_rotation.kind == ROTATION_GAUNTLET;
    const int place = gauntlet ? s_rotation.next++ : draw_place(Arenas_Count(s_rotation.type));
    s_rotation.level = Arenas_Level(s_rotation.type, place);
    Random_SetSelectedStage(s_rotation.type, s_rotation.level);
    return true;
}
