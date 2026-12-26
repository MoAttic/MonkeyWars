/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The pose of pack characters: clips, layers and aim over the Animation plugin. It works in
 * metres in the space of the model. A status is MOTECH_OK or a negative MoTechStatus.
 */
#ifndef FIGHTER_POSE_H
#define FIGHTER_POSE_H

#include <stddef.h>
#include <stdint.h>

#include "assets/pack_fighter.h"
#include "motech/animation.h"
#include "motech/character_blend.h"

typedef struct FighterRig FighterRig; /* one loaded character, shared by all who wear it */
/* The source and the plugin outlive the rig. why gets one line with the reason of a refusal. */
int FighterRig_Create(const MoTechAnimationApi *api, const Pack_Fighter *source, FighterRig **out,
                      char *why, size_t capacity);
void FighterRig_Destroy(FighterRig *rig);
typedef struct FighterInput {
    /* the speed as a share of the fastest run, -1 to 1. along is forward, side is to the right */
    float along, side;
    float pitch; /* radians, up is positive */
    bool grounded, climbing, swimming, portrait;
    bool dead; /* plays death once and holds its end */
    uint32_t shots, hurts; /* counters. A change starts shoot or pain from its first frame */
} FighterInput;
typedef struct FighterPose FighterPose;
int FighterPose_Create(const FighterRig *rig, FighterPose **out);
void FighterPose_Destroy(FighterPose *pose);
void FighterPose_Reset(FighterPose *pose); /* idle, with no blend from before */
int FighterPose_Step(FighterPose *pose, const FighterInput *input, float seconds);
typedef struct FighterStand {
    MoTechPose model; /* where the model stands in the world */
    MoTechCharacterWorld world;
    uint32_t level; /* the collision group of the level */
} FighterStand;
/* Stands the feet of the last step on the steps and slopes under them. Returns how many feet reached the ground. */
int FighterPose_Plant(FighterPose *pose, const FighterStand *stand);
/* The place of each joint in the space of the model, after the last step and after the step before
 * it. */
const MoTechPose *FighterPose_Joints(const FighterPose *pose);
const MoTechPose *FighterPose_Before(const FighterPose *pose);
/* The death clip at a time, for the drive of the ragdoll: one rotation for each joint in the space
 * of its parent. */
int FighterRig_Death(const FighterRig *rig, float seconds, MoTechQuat *turns, size_t joint_count);
/* Column major skinning matrices from joint places: joint times inverse bind. Works on model and on
 * world places. */
void FighterRig_Skin(const FighterRig *rig, const MoTechPose *joints, float (*out)[16]);
void FighterRig_Tag(const FighterRig *rig, const MoTechPose *joints, Pack_TagId tag,
                    MoTechPose *out);

#endif
