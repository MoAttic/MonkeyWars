/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The ragdolls of pack characters: one physics world, one ground mesh for each ragdoll. It
 * works in metres and belongs to the picture alone. A status is MOTECH_OK or a negative
 * MoTechStatus.
 */
#ifndef FIGHTER_DOLL_H
#define FIGHTER_DOLL_H

#include <stddef.h>

#include "assets/pack_fighter.h"
#include "motech/physics.h"

typedef struct FighterDolls FighterDolls; /* the world of all ragdolls, at most 8 */
typedef struct FighterDoll FighterDoll;
int FighterDolls_Create(const MoTechPhysicsApi *api, FighterDolls **out);
void FighterDolls_Destroy(FighterDolls *dolls); /* ends every ragdoll too */
typedef struct FighterFall {
    /* it outlives the ragdoll */
    const Pack_Fighter *source;
    /* world places of all joints in metres, one built frame apart */
    const MoTechPose *previous, *current;
    MoTechTickRate rate; /* of the built frames */
    /* world metres. It is copied. No triangle means nothing lies below */
    const MoTechLevelMesh *ground;
} FighterFall;
int FighterDoll_Start(FighterDolls *dolls, const FighterFall *fall, FighterDoll **out);
void FighterDoll_End(FighterDoll *doll);
/* Pulls the bones toward turns, one for each joint in the space of its parent. share scales the
 * strengths, 0 is limp. */
int FighterDoll_Drive(FighterDoll *doll, const MoTechQuat *turns, size_t joint_count, float share);
/* Whole steps of the ragdoll world, the rest is kept. */
int FighterDolls_Step(FighterDolls *dolls, float seconds);
/* World places of all joints. */
int FighterDoll_Joints(const FighterDoll *doll, MoTechPose *joints, size_t joint_count);

#endif
