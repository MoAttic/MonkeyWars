/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The arenas of a match type, for Create Match, Quickmatch and the idle demo, and the rotation that takes one match after
 * another through them.
 */
#ifndef PORT_ARENA_ROTATION_H
#define PORT_ARENA_ROTATION_H

#include <stdbool.h>

#include "TYPES.H"
#include "assets/pack_additive.h"

#ifdef __cplusplus
extern "C" {
#endif

/** How the arena of the next match is found. */
typedef enum ArenaRotation {
    ROTATION_NONE,    /* the match plays one arena and none follows it */
    ROTATION_RANDOM,  /* each match draws an arena that is not the one before it, without end */
    ROTATION_GAUNTLET /* every arena once, in the order of the map page */
} ArenaRotation;

/**
 * Counts the arenas of a match type: the levels of the cartridge in the order of the mission tree, then the pack arenas that list
 * it. Frag Tag and Capture the Flag play on the levels made for them alone, and no pack arena can have the pads of Frag Tag. Every
 * other type plays on every level.
 * @param type The match type, or the kind of a mode of code/modes.
 * @return The count.
 */
int Arenas_Count(int type);

/**
 * Finds the level of an arena.
 * @param type The match type.
 * @param place The place of the arena, from 0.
 * @return The level number, -1 for a place past the last one.
 */
s32 Arenas_Level(int type, int place);

/**
 * Finds the pack arena at a place.
 * @param type The match type.
 * @param place The place of the arena, from 0.
 * @return The arena, nullptr for a level of the cartridge and for a place past the last one.
 */
const Pack_Arena *Arenas_Pack(int type, int place);

/**
 * Starts a rotation before its first arena.
 * @param kind ROTATION_RANDOM or ROTATION_GAUNTLET.
 * @param type The match type.
 */
void Rotation_Start(ArenaRotation kind, int type);

/** Ends the rotation, so no match follows the one that plays. */
void Rotation_End(void);

/** Tells whether a rotation runs. */
bool Rotation_Runs(void);

/** Tells whether the rotation has an arena for another match: always while random ones are drawn, and up to the last of a Gauntlet. */
bool Rotation_Leads(void);

/**
 * Sets the next match to the next arena of the rotation.
 * @return True for an arena, false without a rotation and after the last arena of a Gauntlet.
 */
bool Rotation_Next(void);

#ifdef __cplusplus
}
#endif

#endif
