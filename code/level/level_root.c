/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module spawns.json of pack arenas and the rows they add to the root world sections, little endian as the pack. */
#include "level/level_root.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_additive.h"
#include "assets/pack_arena.h"
#include "level/level_build.h"
#include "motech/status.h"
#include "qcommon/com_json.h"

constexpr float TIME_UNITS_PER_SECOND = 15.0f; /* GAME_TIME_UNITS_PER_SECOND, the unit of every actor timer */

enum {
    LIFT_DEFINITION = 151,
    LIFT_BYTES = 120,
    LIFT_MOVES = 0x4000000,    /* the bit of every platform that goes and returns */
    LIFT_RIDDEN = 0x100,       /* PlayerMatrix_UpdateOpeningDelay waits for a rider */
    LIFT_EMPTY = 0x800,        /* PlayerMatrix_UpdateClosingDelay waits until nobody rides */
    LIFT_HALTS = 0x20000,      /* PlayerMatrix_AdvanceClosing stops while somebody rides */
    ITEM_BYTES = 40,
    WARP_BYTES = 20
};

/* The values of one lift definition, in game units. */
typedef struct Lift {
    float radius, width, height, depth, centre[3], rise, swing, angle, trip, rest[2];
    uint32_t moves;
    uint8_t even; /* 1 for one speed all the way, 0 to start and stop softly */
} Lift;

typedef struct Arena {
    LevelSpawns spawns;
    Lift lifts[LEVEL_ROOT_LIFTS];
    uint32_t lift_count;
} Arena;

/* The parsed arenas by their place after PACK_LEVEL_FIRST, grown as they are asked for. */
static Arena **s_arenas;
static size_t s_arena_slots;
static const MoTechVfs *s_vfs;
static uint64_t s_generation;

uint32_t LevelRoot_End(void) {
    uint32_t level = PACK_LEVEL_FIRST;
    while (level <= PACK_LEVEL_LAST && Pack_ArenaByLevel(level)) level++;
    return level;
}

static int refuse(char *why, size_t capacity, const char *where, const char *reason) {
    (void)snprintf(why, capacity, "%s: %s", where, reason);
    return MOTECH_ERR_INVALID;
}

/* True when the value is an object whose members are all in the list of names, each name followed by a space. */
static bool only(const Com_Json *object, const char *names) {
    if (!Com_JsonIsObject(object)) return false;
    for (size_t i = 0; i < Com_JsonSize(object); i++) {
        char key[32];
        const int length = snprintf(key, sizeof key, "%s ", Com_JsonKeyAt(object, i, nullptr));
        if (length >= (int)sizeof key || !strstr(names, key)) return false;
    }
    return true;
}

static bool number(const Com_Json *value, float *out) {
    if (!Com_JsonIsNumber(value)) return false;
    *out = (float)Com_JsonGetNumber(value);
    return isfinite(*out);
}

static bool vec3(const Com_Json *value, float out[3]) {
    if (!Com_JsonIsArray(value) || Com_JsonSize(value) != 3) return false;
    for (size_t i = 0; i < 3; i++) {
        if (!number(Com_JsonAt(value, i), &out[i])) return false;
    }
    return true;
}

static bool box(const Com_Json *value, float low[3], float high[3]) {
    return only(value, "low high ") && vec3(Com_JsonMember(value, "low"), low) &&
           vec3(Com_JsonMember(value, "high"), high) && low[0] <= high[0] && low[1] <= high[1] && low[2] <= high[2];
}

/* Reads the flag and the bases of Capture the Flag. An arena has both or none. */
static const char *capture_read(const Com_Json *root, LevelSpawns *out) {
    const Com_Json *flag = Com_JsonMember(root, "flag");
    const Com_Json *bases = Com_JsonMember(root, "bases");
    if (!flag && !bases) return nullptr;
    if (!flag || !bases) return "a flag needs bases and bases need a flag";
    if (!only(flag, "position ") || !vec3(Com_JsonMember(flag, "position"), out->flag)) return "bad flag";
    const size_t count = Com_JsonSize(bases);
    if (!Com_JsonIsArray(bases) || count < 1 || count > LEVEL_ROOT_BASES) return "needs 1 to 4 bases";
    for (size_t i = 0; i < count; i++) {
        const Com_Json *row = Com_JsonAt(bases, i);
        if (!only(row, "position ") || !vec3(Com_JsonMember(row, "position"), out->bases[i])) return "bad base";
    }
    out->base_count = (uint32_t)count;
    return nullptr;
}

/* Fills out from a parsed document and returns null, or returns what is wrong with it. */
static const char *spawns_read(const Com_Json *root, LevelSpawns *out) {
    static const char *const kinds[] = {"health", "ammo", "weapon"}; /* in the order of LevelPickupKind */
    if (!only(root, "schema bounds starts items kill flag bases ")) return "is no object of motech.spawns/1";
    const char *schema = Com_JsonGetString(Com_JsonMember(root, "schema"), nullptr);
    if (!schema || strcmp(schema, "motech.spawns/1") != 0) return "the schema is not motech.spawns/1";
    if (!box(Com_JsonMember(root, "bounds"), out->low, out->high)) return "bad bounds";
    const Com_Json *starts = Com_JsonMember(root, "starts");
    const Com_Json *items = Com_JsonMember(root, "items");
    const Com_Json *kills = Com_JsonMember(root, "kill");
    if (!Com_JsonIsArray(starts) || !Com_JsonIsArray(items) || !Com_JsonIsArray(kills)) return "a list is missing";
    if (Com_JsonSize(starts) < 6 || Com_JsonSize(starts) > LEVEL_ROOT_STARTS) return "needs 6 to 64 starts";
    if (Com_JsonSize(items) > LEVEL_ROOT_ITEMS) return "more than 256 items";
    if (Com_JsonSize(kills) > LEVEL_ROOT_KILLS) return "more than 32 kill boxes";
    out->start_count = (uint32_t)Com_JsonSize(starts);
    out->item_count = (uint32_t)Com_JsonSize(items);
    out->kill_count = (uint32_t)Com_JsonSize(kills);
    for (uint32_t i = 0; i < out->start_count; i++) {
        const Com_Json *row = Com_JsonAt(starts, i);
        if (!only(row, "position yaw ") || !vec3(Com_JsonMember(row, "position"), out->starts[i].position) ||
            !number(Com_JsonMember(row, "yaw"), &out->starts[i].yaw)) {
            return "bad start";
        }
    }
    for (uint32_t i = 0; i < out->item_count; i++) {
        const Com_Json *row = Com_JsonAt(items, i);
        LevelSpawnItem *item = &out->items[i];
        const char *kind = Com_JsonGetString(Com_JsonMember(row, "kind"), nullptr);
        if (!only(row, "kind name position seconds ") || !kind ||
            !vec3(Com_JsonMember(row, "position"), item->position) ||
            !number(Com_JsonMember(row, "seconds"), &item->seconds) || item->seconds < 0) {
            return "bad item";
        }
        size_t k = 0;
        while (k < 3 && strcmp(kind, kinds[k]) != 0) k++;
        if (k == 3) return "an item kind that this game has no item for";
        item->kind = (LevelPickupKind)k;
    }
    for (uint32_t i = 0; i < out->kill_count; i++) {
        if (!box(Com_JsonAt(kills, i), out->kills[i].low, out->kills[i].high)) return "bad kill box";
    }
    return capture_read(root, out);
}

int LevelRoot_Spawns(MoTechVfs *vfs, const char *directory, LevelSpawns *out, char *why, size_t capacity) {
    char path[192];
    void *text = nullptr;
    size_t size = 0;
    (void)snprintf(path, sizeof path, "%s/spawns.json", directory);
    const int status = motech_vfs_read(vfs, path, &text, &size);
    if (status != MOTECH_OK) {
        refuse(why, capacity, path, "does not read");
        return status;
    }
    Com_Json *root = Com_JsonParse(text, size);
    motech_vfs_free(text);
    *out = (LevelSpawns){0};
    const char *fault = root ? spawns_read(root, out) : "is not JSON";
    Com_JsonFree(root);
    return fault ? refuse(why, capacity, path, fault) : MOTECH_OK;
}

/* The definition values of one lift. The deck is the box of the mesh under the first stop. */
static bool lift_values(const Pack_Lift *lift, Lift *out) {
    float low[3], high[3], way[3];
    if (lift->mesh.vert_count == 0 || !(lift->speed > 0)) return false;
    memcpy(low, lift->mesh.verts[0], sizeof low);
    memcpy(high, low, sizeof high);
    for (uint32_t i = 1; i < lift->mesh.vert_count; i++) {
        for (int k = 0; k < 3; k++) {
            low[k] = fminf(low[k], lift->mesh.verts[i][k]);
            high[k] = fmaxf(high[k], lift->mesh.verts[i][k]);
        }
    }
    for (int k = 0; k < 3; k++) way[k] = lift->stops[1][k] - lift->stops[0][k];
    const float length = sqrtf(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
    out->width = (high[0] - low[0]) * LEVEL_UNITS_PER_METRE;
    out->height = (lift->stops[0][1] - low[1]) * LEVEL_UNITS_PER_METRE;
    out->depth = (high[2] - low[2]) * LEVEL_UNITS_PER_METRE;
    out->radius = fmaxf(out->width, out->depth) * 0.5f;
    out->centre[0] = ((low[0] + high[0]) * 0.5f - lift->stops[0][0]) * LEVEL_UNITS_PER_METRE;
    out->centre[1] = -out->height;
    out->centre[2] = ((low[2] + high[2]) * 0.5f - lift->stops[0][2]) * LEVEL_UNITS_PER_METRE;
    out->rise = way[1] * LEVEL_UNITS_PER_METRE;
    out->swing = hypotf(way[0], way[2]) * LEVEL_UNITS_PER_METRE;
    out->angle = atan2f(way[0], way[2]);
    out->trip = length / lift->speed * TIME_UNITS_PER_SECOND;
    out->rest[0] = lift->rest[0] * TIME_UNITS_PER_SECOND;
    out->rest[1] = lift->rest[1] * TIME_UNITS_PER_SECOND;
    out->moves = (uint32_t)LIFT_MOVES;
    if (lift->ridden) out->moves |= (uint32_t)LIFT_RIDDEN;
    if (lift->empty) out->moves |= (uint32_t)LIFT_EMPTY | (uint32_t)LIFT_HALTS;
    out->even = lift->ridden ? 0 : 1; /* as the platforms of the cartridges have it */
    return length > 0 && out->width > 0 && out->height > 0 && out->depth > 0;
}

/* Says why the game cannot play an arena: a list longer than its tables hold, or a mode list that does not go with the flag.
 * Gives null for a sound one. */
static const char *arena_fault(const Pack_Arena *info, const LevelSpawns *spawns, const Pack_ArenaFile *file) {
    const bool lists_flag = (info->modes & 1U << PACK_MODE_FLAG) != 0;
    if (lists_flag && spawns->base_count == 0) return "lists the mode flag and spawns.json places no flag";
    if (!lists_flag && spawns->base_count > 0) return "places a flag and does not list the mode flag";
    if (file->lift_count > LEVEL_ROOT_LIFTS) return "more than 30 lifts";
    const bool many_pads = file->teleporter_count > LEVEL_ROOT_PADS || file->spring_count > LEVEL_ROOT_PADS;
    return many_pads ? "more than 32 teleporters or springs" : nullptr;
}

/* The parsed arena of one level, read once for each state of the vfs. An arena that does not read is hidden with its reason
 * and stands as one with no item, no lift and no start, so the numbers of the others stay. */
static int arena_of(MoTechVfs *vfs, const Pack_Arena *info, Arena **out, char *why, size_t capacity) {
    const uint32_t slot = info->level - PACK_LEVEL_FIRST;
    if (vfs != s_vfs || motech_vfs_generation(vfs) != s_generation) {
        for (size_t i = 0; i < s_arena_slots; i++) {
            free(s_arenas[i]);
            s_arenas[i] = nullptr;
        }
        s_vfs = vfs;
        s_generation = motech_vfs_generation(vfs);
    }
    if (slot >= s_arena_slots) {
        Arena **grown = (Arena **)realloc((void *)s_arenas, ((size_t)slot + 1) * sizeof *grown);
        if (!grown) {
            refuse(why, capacity, info->name, "no memory");
            return MOTECH_ERR_NOMEM;
        }
        while (s_arena_slots <= slot) grown[s_arena_slots++] = nullptr;
        s_arenas = grown;
    }
    *out = s_arenas[slot];
    if (*out) return MOTECH_OK;
    Arena *arena = calloc(1, sizeof *arena);
    if (!arena) {
        refuse(why, capacity, info->name, "no memory");
        return MOTECH_ERR_NOMEM;
    }
    Pack_ArenaFile file = {0};
    int status = LevelRoot_Spawns(vfs, info->directory, &arena->spawns, why, capacity);
    if (status == MOTECH_OK) status = Pack_ArenaLoad(vfs, info->directory, &file, why, capacity);
    if (status == MOTECH_OK) {
        arena->lift_count = file.lift_count;
        const char *reason = arena_fault(info, &arena->spawns, &file);
        if (reason) status = refuse(why, capacity, info->name, reason);
        for (uint32_t i = 0; status == MOTECH_OK && i < file.lift_count; i++) {
            if (!lift_values(&file.lifts[i], &arena->lifts[i])) {
                status = refuse(why, capacity, info->name, "a lift with no way, no speed or no box");
            }
        }
        Pack_ArenaFree(&file);
    }
    if (status == MOTECH_ERR_NOMEM) {
        free(arena);
        return status;
    }
    if (status != MOTECH_OK) {
        Pack_EntryHide(info->pack, PACK_LIST_ARENAS, info->id, why);
        memset(arena, 0, sizeof *arena);
    }
    *out = s_arenas[slot] = arena;
    return MOTECH_OK;
}

/* Splits a directory into its children, at most limit of them. Returns the count, or -1 for a damaged one. */
static int split(const uint8_t *data, size_t size, LevelBytes *children, uint32_t limit) {
    uint32_t count, from, to;
    if (size < 8) return -1;
    memcpy(&count, data, sizeof count);
    if (count > limit || 8 + 4 * (size_t)count > size) return -1;
    for (uint32_t i = 0; i < count; i++) {
        memcpy(&from, data + 4 + 4 * (size_t)i, sizeof from);
        memcpy(&to, data + 8 + 4 * (size_t)i, sizeof to);
        if (from > to || to > size) return -1;
        children[i] = (LevelBytes){.data = (uint8_t *)data + from, .size = to - from};
    }
    return (int)count;
}

static void put_floats(uint8_t *definition, size_t at, const float *values, size_t count) {
    memcpy(definition + at, values, count * sizeof *values);
}

/* Group 1: the definitions of each arena after those of the base, items first and then lifts. */
static const char *add_definitions(MoTechVfs *vfs, const uint8_t *data, size_t size, LevelBytes *out, char *why,
                                   size_t capacity) {
    enum { LIMIT = 4096 };
    const uint32_t end = LevelRoot_End();
    const size_t added = (size_t)(end - PACK_LEVEL_FIRST) * (LEVEL_ROOT_ITEMS + LEVEL_ROOT_LIFTS);
    LevelBytes *children = calloc(LIMIT + added, sizeof *children);
    if (!children) return "no memory";
    const int base = split(data, size, children, LIMIT);
    const char *fault = base <= LIFT_DEFINITION || children[LIFT_DEFINITION].size < LIFT_BYTES ? "is damaged" : nullptr;
    uint32_t count = fault ? 0 : (uint32_t)base;
    for (uint32_t level = PACK_LEVEL_FIRST; !fault && level < end; level++) {
        const Pack_Arena *info = Pack_ArenaByLevel(level);
        Arena *arena = nullptr;
        uint32_t turns[3] = {0};
        if (arena_of(vfs, info, &arena, why, capacity) != MOTECH_OK) {
            fault = why;
            break;
        }
        for (uint32_t i = 0; !fault && i < arena->spawns.item_count + arena->lift_count; i++) {
            const bool is_item = i < arena->spawns.item_count;
            const LevelSpawnItem *item = is_item ? &arena->spawns.items[i] : nullptr;
            uint32_t from = LIFT_DEFINITION;
            if (is_item) from = LevelPickup_Of(item->kind, turns[item->kind]++).definition;
            const size_t bytes = children[from].size;
            uint8_t *copy = bytes >= ITEM_BYTES ? malloc(bytes) : nullptr;
            if (!copy) {
                fault = "a base definition is short or memory is gone";
                break;
            }
            memcpy(copy, children[from].data, bytes);
            if (is_item) {
                /* The shortest and the longest wait before the item comes back. */
                const float wait = item->seconds * TIME_UNITS_PER_SECOND;
                put_floats(copy, 32, &wait, 1);
                put_floats(copy, 36, &wait, 1);
            } else {
                const Lift *lift = &arena->lifts[i - arena->spawns.item_count];
                put_floats(copy, 0x1C, &lift->radius, 1);
                put_floats(copy, 0x20, &lift->width, 1);
                put_floats(copy, 0x24, &lift->height, 1);
                put_floats(copy, 0x28, &lift->depth, 1);
                put_floats(copy, 0x2C, lift->centre, 3);
                memcpy(copy + 0x38, &lift->moves, sizeof lift->moves);
                copy[0x3D] = lift->even;
                put_floats(copy, 0x40, &lift->rise, 1);
                put_floats(copy, 0x44, &lift->swing, 1);
                put_floats(copy, 0x48, &lift->angle, 1);
                put_floats(copy, 0x4C, &lift->trip, 1);
                put_floats(copy, 0x60, lift->rest, 2);
            }
            children[count++] = (LevelBytes){.data = copy, .size = bytes};
        }
    }
    if (!fault) Level_Directory(out, children, count);
    for (uint32_t i = base > 0 ? (uint32_t)base : 0; i < count; i++) free(children[i].data);
    free(children);
    return fault;
}

/* One bit set: the count of bits, then the bits, at least 8 bytes of them. */
static void bit_set(LevelBytes *out, uint32_t bits, bool ones_after_first) {
    const uint32_t header[2] = {bits, 0};
    uint8_t mask[(LEVEL_ROOT_REGIONS + 63) / 64 * 8] = {0};
    for (uint32_t i = 1; ones_after_first && i < bits; i++) mask[i / 8] |= (uint8_t)(1u << (i % 8));
    const LevelBytes parts[2] = {{.data = (uint8_t *)header, .size = sizeof header},
                                 {.data = mask, .size = bits ? (bits + 63) / 64 * 8 : 8}};
    Level_Directory(out, parts, 2);
}

/* Groups 6 and 7 hold one directory of bit sets for each level id as their first child. Group 6 has 3 sets a level,
 * actors, instances and triggers. Group 7 has 1 set, one bit for each region triangle. */
static const char *add_bit_sets(MoTechVfs *vfs, int group, const uint8_t *data, size_t size, LevelBytes *out,
                                char *why, size_t capacity) {
    LevelBytes top[2] = {0}, grown = {0};
    const uint32_t children = group == 6 ? 2 : 1;
    const uint32_t sets = group == 6 ? 3 : 1;
    const uint32_t end = LevelRoot_End();
    if (split(data, size, top, 2) != (int)children) return "is damaged";
    LevelBytes *levels = calloc(end, sizeof *levels);
    if (!levels) return "no memory";
    const int base = split(top[0].data, top[0].size, levels, PACK_LEVEL_FIRST);
    if (base < 0) {
        free(levels);
        return "is damaged";
    }
    const char *fault = nullptr;
    for (uint32_t level = (uint32_t)base; !fault && level < end; level++) {
        const Pack_Arena *info = Pack_ArenaByLevel(level);
        Arena *arena = nullptr;
        LevelBytes set[3] = {0};
        if (info && arena_of(vfs, info, &arena, why, capacity) != MOTECH_OK) {
            fault = why;
            break;
        }
        for (uint32_t i = 0; i < sets; i++) {
            uint32_t bits = 0;
            if (arena && group == 7) bits = LEVEL_ROOT_REGIONS;
            if (arena && group == 6 && i == 0) bits = LevelRoot_ActorCount(&arena->spawns, arena->lift_count);
            bit_set(&set[i], bits, group == 6 && i == 0);
        }
        Level_Directory(&levels[level], set, sets);
        for (uint32_t i = 0; i < sets; i++) {
            if (set[i].failed) levels[level].failed = true;
            Level_BytesFree(&set[i]);
        }
        if (levels[level].failed) fault = "no memory";
    }
    if (!fault) {
        Level_Directory(&grown, levels, end);
        const LevelBytes parts[2] = {grown, children == 2 ? top[1] : (LevelBytes){0}};
        Level_Directory(out, parts, children);
        if (grown.failed) fault = "no memory";
        Level_BytesFree(&grown);
    }
    for (uint32_t level = (uint32_t)base; level < end; level++) Level_BytesFree(&levels[level]);
    free(levels);
    return fault;
}

/* Group 8: a leaf of sorted keys and a leaf of warp rows. The starts of an arena share its scene key. */
static const char *add_warps(MoTechVfs *vfs, const uint8_t *data, size_t size, LevelBytes *out, char *why,
                             size_t capacity) {
    LevelBytes top[2] = {0}, leaf[2] = {0};
    if (split(data, size, top, 2) != 2 || top[0].size < 8 || top[1].size < 8) return "is damaged";
    uint32_t count, row_count;
    memcpy(&count, top[0].data + 4, sizeof count);
    memcpy(&row_count, top[1].data + 4, sizeof row_count);
    if (count != row_count || 8 + 4 * (size_t)count > top[0].size || 8 + (size_t)WARP_BYTES * count > top[1].size) {
        return "is damaged";
    }
    const uint32_t last = LevelRoot_End();
    const size_t limit = count + (size_t)(last - PACK_LEVEL_FIRST) * LEVEL_ROOT_STARTS;
    int32_t *keys = malloc(limit * sizeof *keys);
    uint8_t *rows = malloc(limit * WARP_BYTES);
    const char *fault = keys && rows ? nullptr : "no memory";
    uint32_t taken = 0, total = 0;
    for (uint32_t level = PACK_LEVEL_FIRST; !fault && level <= last; level++) {
        const bool end = level == last;
        const Pack_Arena *info = end ? nullptr : Pack_ArenaByLevel(level);
        const int32_t key = (int32_t)level * 10 + 3010;
        Arena *arena = nullptr;
        for (; taken < count; taken++, total++) {
            memcpy(&keys[total], top[0].data + 8 + 4 * (size_t)taken, sizeof *keys);
            if (!end && keys[total] > key) break;
            memcpy(rows + (size_t)WARP_BYTES * total, top[1].data + 8 + (size_t)WARP_BYTES * taken, WARP_BYTES);
        }
        if (end) break;
        if (arena_of(vfs, info, &arena, why, capacity) != MOTECH_OK) {
            fault = why;
            break;
        }
        for (uint32_t i = 0; i < arena->spawns.start_count; i++, total++) {
            const LevelSpawnStart *start = &arena->spawns.starts[i];
            float place[4];
            /* No region, as warps of the base game have it: the movement code finds the floor. */
            const int16_t tail[2] = {(int16_t)level, -1};
            for (int k = 0; k < 3; k++) place[k] = start->position[k] * LEVEL_UNITS_PER_METRE;
            place[3] = start->yaw;
            keys[total] = key;
            memcpy(rows + (size_t)WARP_BYTES * total, place, sizeof place);
            memcpy(rows + (size_t)WARP_BYTES * total + sizeof place, tail, sizeof tail);
        }
    }
    if (!fault) {
        Level_Leaf(&leaf[0], keys, sizeof *keys, total, false);
        Level_Leaf(&leaf[1], rows, WARP_BYTES, total, false);
        Level_Directory(out, leaf, 2);
        if (leaf[0].failed || leaf[1].failed) fault = "no memory";
    }
    Level_BytesFree(&leaf[0]);
    Level_BytesFree(&leaf[1]);
    free(keys);
    free(rows);
    return fault;
}

int LevelRoot_FirstDefinition(MoTechVfs *vfs, uint32_t level, uint32_t *out, char *why, size_t capacity) {
    static const char path[] = "data/world/scene_geometry.bin";
    void *data = nullptr;
    size_t size = 0;
    const int status = motech_vfs_read(vfs, path, &data, &size);
    if (status != MOTECH_OK || size < sizeof *out) {
        motech_vfs_free(data);
        return refuse(why, capacity, path, "does not read");
    }
    memcpy(out, data, sizeof *out);
    motech_vfs_free(data);
    for (uint32_t before = PACK_LEVEL_FIRST; before < level; before++) {
        const Pack_Arena *info = Pack_ArenaByLevel(before);
        Arena *arena = nullptr;
        if (!info) continue;
        const int read = arena_of(vfs, info, &arena, why, capacity);
        if (read != MOTECH_OK) return read;
        *out += arena->spawns.item_count + arena->lift_count;
    }
    return MOTECH_OK;
}

/* Copies a child over its place in the longer section when the two have one size. */
static void carry(const LevelBytes *from, const LevelBytes *to) {
    if (from->size == to->size) memcpy(to->data, from->data, from->size);
}

void LevelRoot_CarryBits(int group, void *old, size_t old_size, void *fresh, size_t size) {
    const int children = group == 6 ? 2 : 1;
    const uint32_t end = LevelRoot_End();
    LevelBytes from[2] = {0}, to[2] = {0};
    const bool bit_group = group == 6 || group == 7;
    if (!bit_group || split(old, old_size, from, 2) != children || split(fresh, size, to, 2) != children)
        return;
    LevelBytes *levels = calloc(2u * (size_t)end, sizeof *levels);
    if (!levels) return;
    const int held = split(from[0].data, from[0].size, levels, end);
    const int longer = split(to[0].data, to[0].size, levels + end, end);
    for (int i = 0; i < held && i < longer; i++) carry(&levels[i], &levels[end + (uint32_t)i]);
    if (children == 2) carry(&from[1], &to[1]);
    free(levels);
}

int LevelRoot_Extend(MoTechVfs *vfs, int group, void **bytes, size_t *size, char *why, size_t capacity) {
    const uint32_t end = LevelRoot_End();
    if (end == PACK_LEVEL_FIRST || (group != 1 && (group < 5 || group > 8))) return MOTECH_OK;
    LevelBytes out = {0};
    char inner[256] = "";
    const char *fault;
    if (group == 1) {
        fault = add_definitions(vfs, *bytes, *size, &out, inner, sizeof inner);
    } else if (group == 5) {
        LevelBytes *levels = calloc(end, sizeof *levels);
        if (!levels)
            fault = "no memory";
        else
            fault = split(*bytes, *size, levels, PACK_LEVEL_FIRST) < 0 ? "is damaged" : nullptr;
        if (!fault) Level_Directory(&out, levels, end);
        free(levels);
    } else if (group == 8) {
        fault = add_warps(vfs, *bytes, *size, &out, inner, sizeof inner);
    } else {
        fault = add_bit_sets(vfs, group, *bytes, *size, &out, inner, sizeof inner);
    }
    if (!fault && out.failed) fault = "no memory";
    if (fault) {
        char where[32];
        Level_BytesFree(&out);
        (void)snprintf(where, sizeof where, "root group %d", group);
        return refuse(why, capacity, where, fault);
    }
    motech_vfs_free(*bytes);
    *bytes = out.data;
    *size = out.size;
    return MOTECH_OK;
}
