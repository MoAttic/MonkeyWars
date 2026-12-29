/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module The placed actors of a pack arena, its kill boxes, its pads and how far its lifts have moved. */
#ifndef LEVEL_THINGS_H
#define LEVEL_THINGS_H

#include <stddef.h>
#include <stdint.h>

#include "level/level_build.h"
#include "level/level_root.h"

/** Reads the bounds of spawns.json, in metres. */
int LevelThings_Bounds(MoTechVfs *vfs, const char *directory, float low[3], float high[3], char *why, size_t capacity);
/** Writes section 3: the start, the items, the lifts, the bases and the flag. It also keeps the kill boxes and the pads. */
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
/**
 * Keeps the pads of an arena that LevelThings_Register knows.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for an unknown level number or more than LEVEL_ROOT_PADS of one kind.
 */
int LevelThings_RegisterPads(uint32_t level, const Pack_ArenaFile *file);
/** The level id of the pack arena in play, 0 on a cartridge level. */
uint32_t LevelThings_InPlay(void);
/** The teleporter of the arena of this level id that the feet, in game units, are inside, or null. */
const Pack_Teleporter *LevelThings_TeleporterAt(uint32_t level, const float feet[3]);
/** The teleporter of this number of the arena of this level id, or null. */
const Pack_Teleporter *LevelThings_Teleporter(uint32_t level, uint32_t number);
/** The same as TeleporterAt for a box that reaches this many game units higher. */
const Pack_Teleporter *LevelThings_TeleporterUnder(uint32_t level, const float feet[3], float above);
/** The spring of the arena of this level id that the feet, in game units, are inside, or null. */
const Pack_Spring *LevelThings_SpringAt(uint32_t level, const float feet[3]);
/** The spring of this number of the arena of this level id, or null. */
const Pack_Spring *LevelThings_Spring(uint32_t level, uint32_t number);
/** The number of a spring of the arena of this level id, which holds it. */
uint32_t LevelThings_SpringNumber(uint32_t level, const Pack_Spring *spring);
/**
 * The throw of a spring, an arc without drag whose top stands the rise of the spring over the higher of its two ends.
 * @param spring The spring.
 * @param feet Where the fighter stands, in game units.
 * @param gravity How fast a fall gains speed, in game units a second each second, above zero.
 * @param speed Receives game units a second.
 */
void LevelThings_Throw(const Pack_Spring *spring, const float feet[3], float gravity, float speed[3]);
/**
 * Aims a flight at the landing of its spring again. A wall that a fighter rubs along takes its speed, and once it is over the wall
 * it has to catch up. It gets there as the fall ends, and at most at twice the pace of the throw. A ceiling over the pad takes its rise,
 * and it rises again until it is as far along as the top of the throw.
 * @param spring The spring.
 * @param feet Where the fighter is, in game units.
 * @param gravity How fast a fall gains speed, in game units a second each second, above zero.
 * @param rises False for a flight that has had its time to rise and only falls.
 * @param speed Holds how fast it goes up, in game units a second, and receives all three.
 */
void LevelThings_Steer(const Pack_Spring *spring, const float feet[3], float gravity, bool rises, float speed[3]);
/** True when the feet, in game units, are inside a kill box of the arena of this level id. */
bool LevelThings_InBoxes(uint32_t level, const float feet[3]);
/** True when the actor of this number in the arena in play is a lift, with the number of the lift. */
bool LevelThings_LiftOf(uint32_t actor, uint32_t *lift);
/** Keeps whether a lift runs. True when that changed, which is when it starts or stops. */
bool LevelThings_LiftRuns(uint32_t lift, bool runs);

#endif
