/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file doll_reach.h
 * @brief How far a joint of a doll bends past the reach of a body. It reads the places of the bones alone, against the
 * straight limb and the ranges of MoTech, so a joint that the physics was told wrongly shows here.
 */
#ifndef DOLL_REACH_H
#define DOLL_REACH_H

#include <math.h>

#include "assets/pack_doll.h"
#include "motech/ragdoll_anatomy.h"
#include "motech/status.h"

/* The roll of an upper arm and of a thigh that MoTech lets the plane of a hinge have, with a little for the solver. */
constexpr float REACH_ELBOW_ROLL = 1.40f, REACH_KNEE_ROLL = 0.80f;
constexpr float REACH_BENT = 0.15f; /* radians. A limb bent less than this shows no plane */

/* The place of the body of a bone. */
static inline MoTechPose DollReach_Body(const Pack_DollBone *bone, const MoTechPose *joints) {
    const MoTechPose at = joints[bone->joint];
    return (MoTechPose){motech_vec3_add(at.position, motech_quat_rotate(at.rotation, bone->box.position)),
                        motech_quat_normalize(motech_quat_mul(at.rotation, bone->box.rotation))};
}

/* Radians that a bone lies past the reach of its joint. 0 or less is a place that a body can take. */
static inline float DollReach_Past(const Pack_Fighter *fighter, uint32_t index, const MoTechPose *joints) {
    MoTechRagdollJoint bound = {0};
    MoTechJointRange range;
    if (Pack_DollBind(fighter, index, &bound) != MOTECH_OK || motech_joint_range(bound.anatomy, &range) != MOTECH_OK) {
        return INFINITY;
    }
    const MoTechPose parent = DollReach_Body(&fighter->bones[fighter->bones[index].parent], joints);
    const MoTechPose child = DollReach_Body(&fighter->bones[index], joints);
    const bool hinge = bound.kind == MOTECH_JOINT_HINGE;
    const MoTechVec3 along_bone = hinge ? motech_vec3(0.0f, 1.0f, 0.0f) : motech_vec3(1.0f, 0.0f, 0.0f);
    const MoTechQuat turn = motech_quat_mul(motech_quat_inverse(parent.rotation), child.rotation);
    const MoTechVec3 straight = motech_quat_rotate(bound.parent_frame.rotation, along_bone);
    const MoTechVec3 bone = motech_quat_rotate(turn, motech_quat_rotate(bound.child_frame.rotation, along_bone));
    const float angle = acosf(fminf(fmaxf(motech_vec3_dot(straight, bone), -1.0f), 1.0f));
    if (angle < REACH_BENT) {
        return angle - REACH_BENT;
    }
    const MoTechVec3 aside = motech_vec3_sub(bone, motech_vec3_scale(straight, motech_vec3_dot(bone, straight)));
    const MoTechVec3 way = motech_vec3_normalize(aside);
    const float forward = motech_vec3_dot(way, bound.bend);
    if (hinge) {
        const float most = bound.anatomy == MOTECH_ANATOMY_ELBOW ? REACH_ELBOW_ROLL : REACH_KNEE_ROLL;
        return forward < cosf(most) ? angle : angle - range.bend_most;
    }
    const MoTechVec3 z = motech_quat_rotate(bound.parent_frame.rotation, motech_vec3(0.0f, 0.0f, 1.0f));
    const float bend = angle * forward, side = angle * motech_vec3_dot(way, z);
    const float bent = bend < 0.0f ? -bend - range.bend_back : bend - range.bend_most;
    return fmaxf(bent, side < 0.0f ? -side + bound.side_min : side - bound.side_max);
}

/* The bone that lies the farthest past its reach, and by how much. */
typedef struct DollReach {
    float past;
    uint32_t bone;
} DollReach;

static inline DollReach DollReach_Worst(const Pack_Fighter *fighter, const MoTechPose *joints) {
    DollReach worst = {-INFINITY, 0};
    for (uint32_t i = 1; i < fighter->bone_count; ++i) {
        const float past = DollReach_Past(fighter, i, joints);
        if (past > worst.past) {
            worst = (DollReach){past, i};
        }
    }
    return worst;
}

#endif
