/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module An arena for the soak tests of whole matches, without a window or a pack. The player pool, the start of the round, the
 * step of the players and the rules of the modes are the game's own. The floor, the clips, the routes of the bots, the sounds and
 * the renderer are stand ins, which the linker puts in their place (soak_arena.cmake).
 */
#ifndef SOAK_ARENA_H
#define SOAK_ARENA_H

#include "motech/engine.h"

struct CPlayerPool_t;

/** The definitions of the arena: one for each fighter, and the monkey of Frag Tag last. The numbers stand here and not in the
 * headers of the game, so a test also builds against a game whose table is short. */
enum { SOAK_SLOTS = 20, SOAK_SPECIAL_SLOTS = 3, SOAK_FIGHTER_CLASS = 11, SOAK_WEAPONS = 22 };
enum { SOAK_BODY_MODEL = 1120, SOAK_SPECIAL_MODEL = 1121, SOAK_TAG_MODEL = 1123 };
/** The health of every fighter, in the fixed point of the game. */
enum { SOAK_HEALTH = 100 * 256 };
/** The mode of the session while a round plays. */
enum { SOAK_MATCH_MODE = 13 };

/** Brings up what the program has before its first match. The caller closes the engine with Soak_ArenaClose. */
MoTechEngine *Soak_ArenaOpen(void);

/** Takes the engine down. */
void Soak_ArenaClose(MoTechEngine *engine);

/** Puts every player of a round that just began on a starting place, on its feet. */
void Soak_ArenaStand(struct CPlayerPool_t *pool);

#endif
