/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The placed actors of a pack arena, and its kill boxes. */
#ifndef LEVEL_THINGS_H
#define LEVEL_THINGS_H

#include <stddef.h>
#include <stdint.h>

#include "level/level_build.h"
#include "level/level_root.h"

/** Reads the bounds of spawns.json, in metres. */
int LevelThings_Bounds(MoTechVfs *vfs, const char *directory, float low[3], float high[3], char *why, size_t capacity);
/** Writes section 3: the start, the items, the bases and the flag. It also keeps the kill boxes. */
int LevelThings_Build(const LevelSource *source, LevelBytes *actors, char *why, size_t capacity);
bool LevelThings_Kills(const float feet[3]);                    /* in the arena in play, false on a cartridge level */

/**
 * Keeps the item count and the kill boxes of one arena.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no pack level number, or MOTECH_ERR_NOMEM.
 */
int LevelThings_Register(uint32_t level, uint32_t items, const LevelSpawnKill *kills, uint32_t kill_count);
/** The level id of the pack arena in play, 0 on a cartridge level. */
uint32_t LevelThings_InPlay(void);
/** True when the feet, in game units, are inside a kill box of the arena of this level id. */
bool LevelThings_InBoxes(uint32_t level, const float feet[3]);
#endif
