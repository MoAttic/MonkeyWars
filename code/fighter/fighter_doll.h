/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ragdolls of fallen fighters: one physics world holds them all and the level around
 * them, so they touch each other and the level. It works in metres. A status is MOTECH_OK or a
 * negative MoTechStatus.
 */
#ifndef FIGHTER_DOLL_H
#define FIGHTER_DOLL_H

#include <stddef.h>

#include "assets/pack_fighter.h"
#include "motech/character_blend.h"
#include "motech/death_handoff.h"
#include "motech/physics.h"

/* The ragdolls a world holds. A settled one sleeps and costs a step nothing. */
enum { FIGHTER_DOLLS_MOST = 128 };
/* The mass a push is meant for, in kilograms. A heavier fighter flies less far. */
#define FIGHTER_NOMINAL_MASS 70.0f

typedef struct FighterDolls FighterDolls;
typedef struct FighterDoll FighterDoll;
/* Gives the solid triangles whose box meets a box, in world metres and counter clockwise from
 * outside. The arrays live until the next call. False when there is none. */
typedef bool (*FighterGround)(const float low[3], const float high[3], MoTechLevelMesh *out);
int FighterDolls_Create(const MoTechPhysicsApi *api, FighterGround ground, FighterDolls **out);
void FighterDolls_Destroy(FighterDolls *dolls); /* ends every ragdoll too */
/* Whole steps of the world, the rest is kept. It lays the level under every ragdoll that moves. */
int FighterDolls_Step(FighterDolls *dolls, float seconds);
/* Lays the level around a place, for a ray that looks for it there. */
int FighterDolls_Near(FighterDolls *dolls, MoTechVec3 place, float reach);
/* The world for a ray at the level, and the collision group the level is in. */
MoTechCharacterWorld FighterDolls_World(const FighterDolls *dolls);
uint32_t FighterDolls_LevelGroup(void);
/* The body of the parts of a split fighter, for Gore_Plan: it weighs the whole fighter, has the least
 * half side of a part and touches the level alone. */
MoTechBodyDesc FighterDolls_PartBody(void);

typedef struct FighterFall {
    /* it outlives the ragdoll */
    const Pack_Fighter *source;
    /* world places of all joints in metres, one built frame apart */
    const MoTechPose *previous, *current;
    MoTechTickRate rate; /* of the built frames */
    /* where the killing hit struck, or null. The limb there goes limp first */
    const MoTechVec3 *struck;
    /* the death animation the body plays and the release marks of the game, which outlive the ragdoll. At the mark
     * (motech_death_stage) it becomes a ragdoll, which the animation lets go over 0.6 seconds */
    const MoTechDeathProfile *marks;
    uint32_t clip;
} FighterFall;
/* MOTECH_ERR_FULL when the world has no room for one more. MOTECH_ERR_INVALID for marks or a rate that MoTech refuses. */
int FighterDoll_Start(FighterDolls *dolls, const FighterFall *fall, FighterDoll **out);
void FighterDoll_End(FighterDoll *doll);
/* Moves the body in its death animation: the place of each joint now, turned as in the world and counted from the feet,
 * and where the feet are. Call it once for each built frame. Until its release the body is where the animation has it,
 * through the air too, and a push slides it along. A push upward, a wall before its trunk and an edge it slides over let go of it sooner.
 * From there on it is a ragdoll that the animation lets go of smoothly. Once that is over it is limp and a call does
 * nothing. */
int FighterDoll_Drive(FighterDoll *doll, const MoTechPose *animation, MoTechVec3 feet, size_t joint_count);
bool FighterDoll_Limp(const FighterDoll *doll);
bool FighterDoll_Rests(const FighterDoll *doll); /* it settled and nothing woke it */
bool FighterDoll_Held(const FighterDoll *doll);  /* its animation still places it */
/* The velocity of the whole body, each bone by its weight. */
int FighterDoll_Velocity(const FighterDoll *doll, MoTechVec3 *out);
/* Gives a fighter of the nominal mass a velocity. The bone at a place takes more of it, and a null
 * place spreads it evenly. */
int FighterDoll_Push(FighterDoll *doll, MoTechVec3 velocity, const MoTechVec3 *place);
/* An explosion. Its impulse and max_impulse are metres in a second for the nominal mass. */
int FighterDoll_Blast(FighterDoll *doll, const MoTechBlast *blast);
typedef struct FighterShot {
    MoTechVec3 from, to;
    float speed; /* what it gives a fighter of the nominal mass, in metres in a second */
} FighterShot;
typedef struct FighterStruck {
    FighterDoll *doll;
    MoTechVec3 place, normal;
} FighterStruck;
/* Pushes the first ragdoll between two places at the point of the hit. 1 for a hit, 0 for a miss. */
int FighterDolls_Shoot(FighterDolls *dolls, const FighterShot *shot, FighterStruck *out);
/* World places of all joints. */
int FighterDoll_Joints(const FighterDoll *doll, MoTechPose *joints, size_t joint_count);
int FighterDoll_Middle(const FighterDoll *doll, MoTechVec3 *out); /* the place of the root bone */

#endif
