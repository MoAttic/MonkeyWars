/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The placed actors of a pack arena in the 40 byte rows of section 3, and its kill boxes. */
#include "level/level_things.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_additive.h"
#include "assets/pack_arena.h"
#include "motech/status.h"

/* One placed actor as LevelPlacedActorRecord reads it. */
typedef struct Row {
    uint32_t id;
    float position[3], scale[3];
    uint16_t object, type, region, definition;
    int16_t angle;
    uint8_t flags, owner;
} Row;
static_assert(sizeof(Row) == 40, "placed actor row");

typedef struct Things {
    uint32_t items, kill_count;
    LevelSpawnKill kills[LEVEL_ROOT_KILLS];
} Things;

/* One for each pack level number up to the highest registered one. */
static Things *s_things;
static size_t s_things_count;

/* The things of a registered level, null for any other number. */
static const Things *things_of(uint32_t level) {
    return level >= PACK_LEVEL_FIRST && level - PACK_LEVEL_FIRST < s_things_count ? &s_things[level - PACK_LEVEL_FIRST]
                                                                                  : nullptr;
}

int LevelThings_Bounds(MoTechVfs *vfs, const char *directory, float low[3], float high[3], char *why, size_t capacity) {
    LevelSpawns spawns;
    const int status = LevelRoot_Spawns(vfs, directory, &spawns, why, capacity);
    if (status == MOTECH_OK) {
        memcpy(low, spawns.low, sizeof spawns.low);
        memcpy(high, spawns.high, sizeof spawns.high);
    }
    return status;
}

/* A row of the base form: half scale, no region, no owner. The position comes in metres. The scale sizes no fighter and no item
 * on screen: a fighter takes that of its definition, and the item an unseen spawner hands out grows to one size in every level. */
static Row row(const float position[3], uint16_t object, uint16_t type, uint16_t definition, uint8_t flags) {
    Row out = {.id = UINT32_MAX, .scale = {0.5f, 0.5f, 0.5f}, .object = object, .type = type, .region = UINT16_MAX,
               .definition = definition, .flags = flags, .owner = UINT8_MAX};
    for (int k = 0; k < 3; k++) out.position[k] = position[k] * LEVEL_UNITS_PER_METRE;
    return out;
}

/* Writes the bases, then the flag. The game looks for bases until it meets the flag, so the flag is the last actor. */
static void put_capture(Row *rows, const LevelSpawns *spawns) {
    for (uint32_t i = 0; i < spawns->base_count; i++) {
        rows[i] = row(spawns->bases[i], (uint16_t)(LEVEL_BASE_OBJECT + i), (uint16_t)(LEVEL_BASE_TYPE + i),
                      LEVEL_BASE_DEFINITION, 5);
    }
    if (spawns->base_count) {
        rows[spawns->base_count] = row(spawns->flag, LEVEL_FLAG_OBJECT, LEVEL_FLAG_TYPE, LEVEL_FLAG_DEFINITION, 1);
    }
}

/* Writes the one line of a refusal and hands the status back. */
static int refuse(const LevelSource *source, const char *reason, int status, char *why, size_t capacity) {
    if (snprintf(why, capacity, "%s: %s", source->arena->name, reason) < 0 && capacity) why[0] = '\0';
    return status;
}

int LevelThings_Build(const LevelSource *source, LevelBytes *actors, char *why, size_t capacity) {
    LevelSpawns spawns;
    uint32_t first = 0;
    int status = LevelRoot_Spawns(source->vfs, source->arena->directory, &spawns, why, capacity);
    if (status == MOTECH_OK) {
        status = LevelRoot_FirstDefinition(source->vfs, source->arena->level, &first, why, capacity);
    }
    if (status != MOTECH_OK) return status;
    if (first + spawns.item_count > UINT16_MAX) {
        return refuse(source, "too many definitions", MOTECH_ERR_INVALID, why, capacity);
    }
    const uint32_t count = LevelRoot_ActorCount(&spawns);
    Row *rows = calloc(count, sizeof *rows);
    if (!rows) return refuse(source, "no memory", MOTECH_ERR_NOMEM, why, capacity);
    /* Actor 0 is the start: every fighter is built from it. Its heading is radians in 16 bits of a turn. */
    rows[0] = row(spawns.starts[0].position, 174, 1120, 79, 4);
    rows[0].angle = (int16_t)lrintf(remainderf(spawns.starts[0].yaw, 6.2831853f) * 10430.06f);
    for (uint32_t i = 0; i < spawns.item_count; i++) {
        rows[1 + i] = row(spawns.items[i].position, 274, 1604, (uint16_t)(first + i), 1);
    }
    put_capture(rows + 1 + spawns.item_count, &spawns);
    Level_Leaf(actors, rows, sizeof *rows, count, true);
    free(rows);
    if (actors->failed) return refuse(source, "no memory", MOTECH_ERR_NOMEM, why, capacity);
    status = LevelThings_Register(source->arena->level, spawns.item_count, spawns.kills, spawns.kill_count);
    return status == MOTECH_OK ? status : refuse(source, "no memory", status, why, capacity);
}

int LevelThings_Register(uint32_t level, uint32_t items, const LevelSpawnKill *kills, uint32_t kill_count) {
    if (level < PACK_LEVEL_FIRST || level > PACK_LEVEL_LAST) return MOTECH_ERR_INVALID;
    const size_t slot = level - PACK_LEVEL_FIRST;
    if (slot >= s_things_count) {
        Things *grown = realloc(s_things, (slot + 1) * sizeof *grown);
        if (!grown) return MOTECH_ERR_NOMEM;
        memset(grown + s_things_count, 0, (slot + 1 - s_things_count) * sizeof *grown);
        s_things = grown;
        s_things_count = slot + 1;
    }
    Things *things = &s_things[slot];
    *things = (Things){.items = items, .kill_count = kill_count};
    if (kill_count) memcpy(things->kills, kills, kill_count * sizeof *kills);
    return MOTECH_OK;
}

/* True when the feet, in game units, are inside a box in metres. */
static bool inside(const float low[3], const float high[3], const float feet[3]) {
    for (int k = 0; k < 3; k++) {
        if (!(feet[k] >= low[k] * LEVEL_UNITS_PER_METRE && feet[k] <= high[k] * LEVEL_UNITS_PER_METRE)) return false;
    }
    return true;
}

bool LevelThings_InBoxes(uint32_t level, const float feet[3]) {
    const Things *things = things_of(level);
    if (!things) return false;
    for (uint32_t i = 0; i < things->kill_count; i++) {
        if (inside(things->kills[i].low, things->kills[i].high, feet)) return true;
    }
    return false;
}

uint32_t LevelThings_InPlay(void) {
    const Level *level = Level_InPlay();
    return level ? Level_ArenaOf(level)->level : 0;
}

bool LevelThings_Kills(const float feet[3]) {
    return LevelThings_InBoxes(LevelThings_InPlay(), feet);
}

