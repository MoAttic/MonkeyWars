/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The placed actors of a pack arena in the 40 byte rows of section 3, its kill boxes, its pads and its lifts. */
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
    uint32_t items, lifts, kill_count;
    LevelSpawnKill kills[LEVEL_ROOT_KILLS];
    uint32_t teleporter_count, spring_count;
    Pack_Teleporter teleporters[LEVEL_ROOT_PADS];
    Pack_Spring springs[LEVEL_ROOT_PADS];
} Things;

/* One for each pack level number up to the highest registered one. */
static Things *s_things;
static size_t s_things_count;

/* The things of a registered level, null for any other number. */
static const Things *things_of(uint32_t level) {
    return level >= PACK_LEVEL_FIRST && level - PACK_LEVEL_FIRST < s_things_count ? &s_things[level - PACK_LEVEL_FIRST]
                                                                                  : nullptr;
}
static float s_offset[LEVEL_ROOT_LIFTS][3];
static bool s_runs[LEVEL_ROOT_LIFTS];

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
    const uint32_t lifts = source->file->lift_count;
    int status = LevelRoot_Spawns(source->vfs, source->arena->directory, &spawns, why, capacity);
    if (status == MOTECH_OK) {
        status = LevelRoot_FirstDefinition(source->vfs, source->arena->level, &first, why, capacity);
    }
    if (status != MOTECH_OK) return status;
    if (lifts > LEVEL_ROOT_LIFTS || first + spawns.item_count + lifts > UINT16_MAX) {
        return refuse(source, "too many lifts or definitions", MOTECH_ERR_INVALID, why, capacity);
    }
    const uint32_t count = LevelRoot_ActorCount(&spawns, lifts);
    Row *rows = calloc(count, sizeof *rows);
    if (!rows) return refuse(source, "no memory", MOTECH_ERR_NOMEM, why, capacity);
    /* Actor 0 is the start: every fighter is built from it. Its heading is radians in 16 bits of a turn. */
    rows[0] = row(spawns.starts[0].position, 174, 1120, 79, 4);
    rows[0].angle = (int16_t)lrintf(remainderf(spawns.starts[0].yaw, 6.2831853f) * 10430.06f);
    for (uint32_t i = 0; i < spawns.item_count; i++) {
        rows[1 + i] = row(spawns.items[i].position, 274, 1604, (uint16_t)(first + i), 1);
    }
    for (uint32_t i = 0; i < lifts; i++) {
        const uint32_t at = spawns.item_count + i;
        rows[1 + at] = row(source->file->lifts[i].stops[0], 297, 1602, (uint16_t)(first + at), 1);
    }
    put_capture(rows + 1 + spawns.item_count + lifts, &spawns);
    Level_Leaf(actors, rows, sizeof *rows, count, true);
    free(rows);
    if (actors->failed) return refuse(source, "no memory", MOTECH_ERR_NOMEM, why, capacity);
    status = LevelThings_Register(source->arena->level, spawns.item_count, lifts, spawns.kills, spawns.kill_count);
    if (status != MOTECH_OK) return refuse(source, "no memory", status, why, capacity);
    status = LevelThings_RegisterPads(source->arena->level, source->file);
    return status == MOTECH_OK ? status : refuse(source, "too many teleporters or springs", status, why, capacity);
}

int LevelThings_Register(uint32_t level, uint32_t items, uint32_t lifts, const LevelSpawnKill *kills,
                         uint32_t kill_count) {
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
    *things = (Things){.items = items, .lifts = lifts, .kill_count = kill_count};
    if (kill_count) memcpy(things->kills, kills, kill_count * sizeof *kills);
    memset(s_offset, 0, sizeof s_offset);
    memset(s_runs, 0, sizeof s_runs);
    return MOTECH_OK;
}

int LevelThings_RegisterPads(uint32_t level, const Pack_ArenaFile *file) {
    if (!things_of(level) || file->teleporter_count > LEVEL_ROOT_PADS || file->spring_count > LEVEL_ROOT_PADS) {
        return MOTECH_ERR_INVALID;
    }
    Things *things = &s_things[level - PACK_LEVEL_FIRST];
    things->teleporter_count = file->teleporter_count;
    things->spring_count = file->spring_count;
    for (uint32_t i = 0; i < file->teleporter_count; i++) things->teleporters[i] = file->teleporters[i];
    for (uint32_t i = 0; i < file->spring_count; i++) things->springs[i] = file->springs[i];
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

const Pack_Teleporter *LevelThings_TeleporterUnder(uint32_t level, const float feet[3], float above) {
    const Things *things = things_of(level);
    for (uint32_t i = 0; things && i < things->teleporter_count; i++) {
        const Pack_Teleporter *pad = &things->teleporters[i];
        const float high[3] = {pad->high[0], pad->high[1] + above / LEVEL_UNITS_PER_METRE, pad->high[2]};
        if (inside(pad->low, high, feet)) return pad;
    }
    return nullptr;
}

const Pack_Teleporter *LevelThings_TeleporterAt(uint32_t level, const float feet[3]) {
    return LevelThings_TeleporterUnder(level, feet, 0.0f);
}

const Pack_Spring *LevelThings_SpringAt(uint32_t level, const float feet[3]) {
    const Things *things = things_of(level);
    for (uint32_t i = 0; things && i < things->spring_count; i++) {
        if (inside(things->springs[i].low, things->springs[i].high, feet)) return &things->springs[i];
    }
    return nullptr;
}

const Pack_Teleporter *LevelThings_Teleporter(uint32_t level, uint32_t number) {
    const Things *things = things_of(level);
    return things && number < things->teleporter_count ? &things->teleporters[number] : nullptr;
}

const Pack_Spring *LevelThings_Spring(uint32_t level, uint32_t number) {
    const Things *things = things_of(level);
    return things && number < things->spring_count ? &things->springs[number] : nullptr;
}

uint32_t LevelThings_SpringNumber(uint32_t level, const Pack_Spring *spring) {
    uint32_t number = 0;
    while (LevelThings_Spring(level, number) != spring && LevelThings_Spring(level, number)) number++;
    return number;
}

/* The upward speed of a throw from this height, in game units a second. */
static float throw_up(const Pack_Spring *spring, float from, float gravity) {
    const float top = fmaxf(from, spring->landing[1] * LEVEL_UNITS_PER_METRE) + spring->rise * LEVEL_UNITS_PER_METRE;
    return sqrtf(2.0f * gravity * (top - from));
}

/* The seconds until a body that is at this height and rises at this speed falls to the landing, 0 when it is under it for good. */
static float seconds_left(const Pack_Spring *spring, float from, float up, float gravity) {
    const float square = up * up + 2.0f * gravity * (from - spring->landing[1] * LEVEL_UNITS_PER_METRE);
    return square > 0.0f ? fmaxf((up + sqrtf(square)) / gravity, 0.0f) : 0.0f;
}

void LevelThings_Throw(const Pack_Spring *spring, const float feet[3], float gravity, float speed[3]) {
    speed[1] = throw_up(spring, feet[1], gravity);
    LevelThings_Steer(spring, feet, gravity, false, speed);
}

void LevelThings_Steer(const Pack_Spring *spring, const float feet[3], float gravity, bool rises, float speed[3]) {
    static const float catch_up = 2.0f, least_way = 4.0f * LEVEL_UNITS_PER_METRE;
    const float middle[2] = {(spring->low[0] + spring->high[0]) * 0.5f, (spring->low[2] + spring->high[2]) * 0.5f};
    const float away[2] = {spring->landing[0] * LEVEL_UNITS_PER_METRE - feet[0],
                           spring->landing[2] * LEVEL_UNITS_PER_METRE - feet[2]};
    const float from = spring->low[1] * LEVEL_UNITS_PER_METRE, up = throw_up(spring, from, gravity);
    const float whole = seconds_left(spring, from, up, gravity);
    const float way = hypotf(spring->landing[0] - middle[0], spring->landing[2] - middle[1]) * LEVEL_UNITS_PER_METRE;
    const float left = hypotf(away[0], away[1]);
    const float top = from + up * up / (2.0f * gravity);
    /* Before the top of the throw it is on its way up, whatever stopped it. */
    const bool before_top = way > least_way && left > way * (1.0f - up / gravity / whole);
    if (rises && before_top) speed[1] = fmaxf(speed[1], sqrtf(2.0f * gravity * fmaxf(top - feet[1], 0.0f)));
    const float seconds = seconds_left(spring, feet[1], speed[1], gravity);
    /* A throw straight up has no pace, so a fighter who stands beside the middle of its pad sets one. */
    const float most = catch_up * fmaxf(way, least_way) / whole;
    const bool moves = left > 0.0f && seconds > 0.0f;
    const float pace = moves ? fminf(left / seconds, most) : 0.0f;
    speed[0] = moves ? away[0] / left * pace : 0.0f;
    speed[2] = moves ? away[1] / left * pace : 0.0f;
}

uint32_t LevelThings_InPlay(void) {
    const Level *level = Level_InPlay();
    return level ? Level_ArenaOf(level)->level : 0;
}

bool LevelThings_Kills(const float feet[3]) {
    return LevelThings_InBoxes(LevelThings_InPlay(), feet);
}

bool LevelThings_LiftOf(uint32_t actor, uint32_t *lift) {
    const Things *things = things_of(LevelThings_InPlay());
    if (!things) return false;
    const uint32_t first = 1 + things->items;
    if (actor < first || actor - first >= things->lifts) return false;
    *lift = actor - first;
    return true;
}

void LevelThings_LiftSet(uint32_t lift, const float offset[3]) {
    if (lift < LEVEL_ROOT_LIFTS) memcpy(s_offset[lift], offset, sizeof s_offset[lift]);
}

void LevelThings_LiftGet(uint32_t lift, float offset[3]) {
    for (int k = 0; k < 3; k++) offset[k] = lift < LEVEL_ROOT_LIFTS ? s_offset[lift][k] : 0.0f;
}

bool LevelThings_LiftRuns(uint32_t lift, bool runs) {
    if (lift >= LEVEL_ROOT_LIFTS || s_runs[lift] == runs) return false;
    s_runs[lift] = runs;
    return true;
}
