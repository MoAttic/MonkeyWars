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

/* The roll of an upper arm and of a thigh that MoTech lets the plane of a hinge have. */
constexpr float REACH_ELBOW_ROLL = 1.3090f, REACH_KNEE_ROLL = 0.6981f;
constexpr float REACH_BENT = 0.15f; /* radians. A limb bent less than this shows no plane */
/* Radians that the oval cone of a shoulder reaches over a side of its range while the arm is far to the front. A hip has 0.04. */
constexpr float REACH_OVAL = 0.16f;

/* The place of the body of a bone. */
static inline MoTechPose DollReach_Body(const Pack_DollBone *bone, const MoTechPose *joints) {
    const MoTechPose at = joints[bone->joint];
    return (MoTechPose){motech_vec3_add(at.position, motech_quat_rotate(at.rotation, bone->box.position)),
                        motech_quat_normalize(motech_quat_mul(at.rotation, bone->box.rotation))};
}

/* Radians that a direction rises past a reach over the plane at right angles to an axis. No reach of a right angle ends there. */
static inline float DollReach_Rises(float along_axis, float most) {
    return most < 1.5f ? asinf(fminf(fmaxf(along_axis, -1.0f), 1.0f)) - most - REACH_OVAL : -INFINITY;
}

/* Radians that a swing lies past an oval, to the nearest place of its edge. The way out from the middle is longer than that where the
 * oval is narrow. off is the swing, and most_y and most_z are the sines of half the angles where the oval ends. */
static inline float DollReach_Oval(MoTechQuat off, float most_y, float most_z) {
    const float y = fabsf(off.y), z = fabsf(off.z);
    float low = 0.0f, high = sqrtf(most_y * most_y * y * y + most_z * most_z * z * z);
    float edge_y = y, edge_z = z;
    for (int i = 0; i < 32; ++i) { /* the nearest place lies on the one curve through both that this number names */
        const float middle = 0.5f * (low + high);
        const float share_y = most_y / (middle + most_y * most_y), share_z = most_z / (middle + most_z * most_z);
        const bool outside = share_y * y * share_y * y + share_z * z * share_z * z > 1.0f;
        low = outside ? middle : low;
        high = outside ? high : middle;
        edge_y = most_y * share_y * y;
        edge_z = most_z * share_z * z;
    }
    const float edge_w = sqrtf(fmaxf(1.0f - edge_y * edge_y - edge_z * edge_z, 0.0f));
    return 2.0f * acosf(fminf(y * edge_y + z * edge_z + fabsf(off.w) * edge_w, 1.0f));
}

/* The same for a ball. turn is the bone as its joint sees it, x along the straight limb, y the way it flexes and z to a side.
 * The reach is an oval cone around the middle of the range, and the twist counts from that middle too. */
static inline float DollReach_Ball(const MoTechRagdollJoint *bound, MoTechQuat turn) {
    const float half_bend = 0.5f * (bound->bend_max - bound->bend_min), half_side = 0.5f * (bound->side_max - bound->side_min);
    const MoTechVec3 middle = {0.0f, -0.5f * (bound->side_max + bound->side_min), 0.5f * (bound->bend_max + bound->bend_min)};
    const float leans = motech_vec3_length(middle);
    const MoTechVec3 about = leans > 0.0f ? motech_vec3_scale(middle, sinf(0.5f * leans) / leans) : middle;
    MoTechQuat off = motech_quat_mul(motech_quat(-about.x, -about.y, -about.z, cosf(0.5f * leans)), turn);
    const float whole = off.w < 0.0f ? -1.0f : 1.0f;
    const float twist = 2.0f * fabsf(atan2f(whole * off.x, whole * off.w));
    off = motech_quat_mul(off, motech_quat_normalize(motech_quat(-off.x, 0.0f, 0.0f, off.w)));
    const float swung = fminf(sqrtf(off.y * off.y + off.z * off.z), 1.0f);
    const float most_y = sinf(0.5f * half_side), most_z = sinf(0.5f * half_bend);
    const float across = off.y / most_y, flexed = off.z / most_z;
    const float share = sqrtf(across * across + flexed * flexed); /* 1 on the edge of the cone */
    const float within = share > 0.0f ? 2.0f * (asinf(swung) - asinf(fminf(swung / share, 1.0f))) : -half_side;
    const float cone = share > 1.0f ? DollReach_Oval(off, most_y, most_z) : within;
    /* and on its own, whatever cone holds it: not to the back, nor to a side, past what the range names */
    const MoTechVec3 way = motech_quat_rotate(turn, motech_vec3(1.0f, 0.0f, 0.0f));
    const float bent = fmaxf(DollReach_Rises(-way.y, -bound->bend_min), DollReach_Rises(way.y, bound->bend_max));
    const float aside = fmaxf(DollReach_Rises(-way.z, -bound->side_min), DollReach_Rises(way.z, bound->side_max));
    return fmaxf(fmaxf(cone, twist - bound->twist), fmaxf(bent, aside));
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
    if (bound.kind != MOTECH_JOINT_HINGE) {
        const MoTechQuat upper = motech_quat_mul(parent.rotation, bound.parent_frame.rotation);
        const MoTechQuat lower = motech_quat_mul(child.rotation, bound.child_frame.rotation);
        return DollReach_Ball(&bound, motech_quat_normalize(motech_quat_mul(motech_quat_inverse(upper), lower)));
    }
    const MoTechVec3 along_bone = {0.0f, 1.0f, 0.0f};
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
    const float most = bound.anatomy == MOTECH_ANATOMY_ELBOW ? REACH_ELBOW_ROLL : REACH_KNEE_ROLL;
    const float rolled = acosf(fminf(fmaxf(forward, -1.0f), 1.0f)) - most;
    if (rolled <= 0.0f) {
        return angle - range.bend_most;
    }
    /* to the nearest place it may take: at the edge of the roll, or straight for a bend to the back */
    return rolled < 1.5707963f ? asinf(sinf(angle) * sinf(rolled)) : angle;
}

#endif
