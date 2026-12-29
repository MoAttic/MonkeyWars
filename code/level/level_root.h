/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The rows that pack arenas add to the root world sections, and the parsed spawns.json behind them. */
#ifndef LEVEL_ROOT_H
#define LEVEL_ROOT_H

#include <stddef.h>
#include <stdint.h>

#include "level/level_items.h"
#include "motech/pack.h"

enum {
    LEVEL_ROOT_STARTS = 64,   /* the warp lookup of the game lists at most 64 rows of one key */
    LEVEL_ROOT_ITEMS = 256,
    LEVEL_ROOT_LIFTS = 30,    /* the nav graph of the game collects at most 30 platforms */
    LEVEL_ROOT_KILLS = 32,
    LEVEL_ROOT_BASES = 4,     /* the game knows four types of base */
    LEVEL_ROOT_PADS = 32,     /* of each kind */
    LEVEL_ROOT_REGIONS = 21844 /* the most region triangles of one arena */
};

typedef struct LevelSpawnStart { float position[3], yaw; } LevelSpawnStart;                         /* metres, radians */
typedef struct LevelSpawnItem { LevelPickupKind kind; float position[3], seconds; } LevelSpawnItem; /* metres */
typedef struct LevelSpawnKill { float low[3], high[3]; } LevelSpawnKill;                            /* metres */

/** One spawns.json, checked against motech.spawns/1. */
typedef struct LevelSpawns {
    float low[3], high[3];
    LevelSpawnStart starts[LEVEL_ROOT_STARTS];
    uint32_t start_count;
    LevelSpawnItem items[LEVEL_ROOT_ITEMS];
    uint32_t item_count;
    LevelSpawnKill kills[LEVEL_ROOT_KILLS];
    uint32_t kill_count;
    float flag[3], bases[LEVEL_ROOT_BASES][3]; /* metres, for Capture the Flag */
    uint32_t base_count;                       /* 0 for an arena without a flag */
} LevelSpawns;

/** Counts the placed actors of an arena: the start, the items, the lifts, the bases and the flag. */
static inline uint32_t LevelRoot_ActorCount(const LevelSpawns *spawns, uint32_t lifts) {
    return 1 + spawns->item_count + lifts + spawns->base_count + (spawns->base_count ? 1 : 0);
}

/**
 * Reads <directory>/spawns.json. A member outside the schema, a kind "armor", a count over the limits or a flag without a
 * base refuses it.
 * @return MOTECH_OK, or a negative status with the file and the reason in why.
 */
int LevelRoot_Spawns(MoTechVfs *vfs, const char *directory, LevelSpawns *out, char *why, size_t capacity);

/**
 * Counts the definitions that the pack arenas before one level id append, so that LevelRoot_Extend and the actor
 * builder number them alike. Arenas come by level id, each with its items and then its lifts.
 * @param level A pack level id.
 * @return MOTECH_OK with the index of the first definition of the arena, which counts the base definitions too.
 */
int LevelRoot_FirstDefinition(MoTechVfs *vfs, uint32_t level, uint32_t *out, char *why, size_t capacity);

/* Adds the rows of every pack arena to root group 1, 5, 6, 7 or 8. *bytes comes from motech_vfs_read and is given back with
 * motech_vfs_free. The longer copy is from malloc. Without a pack arena both stay as they are. */
int LevelRoot_Extend(MoTechVfs *vfs, int group, void **bytes, size_t *size, char *why, size_t capacity);

/** Gives one past the last level number of the pack arenas, PACK_LEVEL_FIRST with none. */
uint32_t LevelRoot_End(void);

/* Keeps the state the game wrote into root group 6 or 7 when that section is built again with more arenas: each level
 * and the flags of group 6 are copied from old to fresh where their sizes are the same. Other groups stay as they are. */
void LevelRoot_CarryBits(int group, void *old, size_t old_size, void *fresh, size_t size);

#endif
