/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Chickens In The Mist: chickens that wander the arena of a match and die when shot. A chicken is the chicken body of the
 * cartridge's Frag Tag model with its voice, listed with the actors of the level, so the engine draws it, poses it and lets every
 * weapon strike it. The g_chickens setting says how many a match starts with, and a chicken that was shot comes back.
 */
#ifndef PORT_CHICKEN_H
#define PORT_CHICKEN_H

#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "PORT/CHICKEN_COUNT.H"

enum {
    CHICKEN_PART = 2,               /* of the Frag Tag model: 0 is the monkey, 1 the compy */
    CHICKEN_CLUCK = 6405,           /* the call of the Frag Tag chicken skin, as FRAGTAG_CALL.c plays it */
    CHICKEN_CRY = 6415,             /* SFX_CHICKEN_DEATH */
    CHICKEN_ANIMATION_STAND = 1,    /* the idle of the Frag Tag model */
    CHICKEN_ANIMATION_WALK = 2010,  /* its run */
    CHICKEN_RETURN_TIME = 150,      /* game time units from a death to the next chicken, ten seconds */
};

/**
 * Starts the chickens of a match and ends those of the match before. It is told of every level load and starts chickens
 * only for a match in play, not behind the menus, and not in a net match, since the setting is not shared between the
 * machines. It starts g_chickens of them, each at a walked dry point of the navigation graph of its own. An arena with no
 * such point starts none and says so.
 * @param world The loaded world of the match.
 */
void Chickens_MatchStart(Shared_World *world);

/** Ends every chicken. */
void Chickens_Clear(void);

/**
 * Lists the living chickens with the actors of the step, so they are drawn, posed and struck.
 * @param world The world, after its actor lists are built anew.
 */
void Chickens_Register(Shared_World *world);

/**
 * Walks the living chickens one step, after the actors have taken their animation, and brings back the dead ones.
 * @param world The world.
 * @param step The game time of the step.
 */
void Chickens_Step(Shared_World *world, f32 step);

/**
 * @param index 0 up to CHICKENS_MAX.
 * @return The actor of a living chicken, or nullptr.
 */
LevelActor *Chickens_Actor(int index);

#endif
