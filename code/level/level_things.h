/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The placed actors of a pack arena, its kill boxes and how far its lifts have moved. */
#ifndef LEVEL_THINGS_H
#define LEVEL_THINGS_H

#include <stddef.h>
#include <stdint.h>

#include "level/level_build.h"
#include "level/level_root.h"

/** Reads the bounds of spawns.json, in metres. */
int LevelThings_Bounds(MoTechVfs *vfs, const char *directory, float low[3], float high[3], char *why, size_t capacity);
/** Writes section 3: the start, then the items, then the lifts. It also keeps the kill boxes of the arena. */
int LevelThings_Build(const LevelSource *source, LevelBytes *actors, char *why, size_t capacity);
bool LevelThings_Kills(const float feet[3]);                    /* in the arena in play, false on a cartridge level */
void LevelThings_LiftSet(uint32_t lift, const float offset[3]); /* the platform glue writes how far a lift moved */
void LevelThings_LiftGet(uint32_t lift, float offset[3]);       /* the draw reads it */

/**
 * Keeps the counts and the kill boxes of one arena and puts every lift back to rest.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for no pack level number, or MOTECH_ERR_NOMEM.
 */
int LevelThings_Register(uint32_t level, uint32_t items, uint32_t lifts, const LevelSpawnKill *kills,
                          uint32_t kill_count);
/** True when the feet, in game units, are inside a kill box of the arena of this level id. */
bool LevelThings_InBoxes(uint32_t level, const float feet[3]);
/** True when the actor of this number in the arena in play is a lift, with the number of the lift. */
bool LevelThings_LiftOf(uint32_t actor, uint32_t *lift);
/** Keeps whether a lift runs. True when that changed, which is when it starts or stops. */
bool LevelThings_LiftRuns(uint32_t lift, bool runs);

#endif
