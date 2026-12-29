/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file pack_doll.c
 * @brief The joints of a doll over the ragdoll anatomy of MoTech.
 */
#include "assets/pack_doll.h"

#include <math.h>
#include <string.h>

#include "motech/ragdoll_anatomy.h"
#include "motech/status.h"

/* The least part of a direction that has to be left across a bone to say which way that bone bends. */
constexpr float ACROSS_LEAST = 0.3f;
/* Metres along a bone that the middle of its body lies past its joint at least. */
constexpr float AHEAD_LEAST = 0.01f;

/**
 * Finds the anatomy that a ragdoll.json names.
 * @param name Such as "knee".
 * @return A MoTechAnatomy, 0 for a name that is none.
 */
uint32_t Pack_DollAnatomy(const char *name) {
    static const char *const names[] = {
        [MOTECH_ANATOMY_SPINE] = "spine",       [MOTECH_ANATOMY_NECK] = "neck",   [MOTECH_ANATOMY_CLAVICLE] = "clavicle",
        [MOTECH_ANATOMY_SHOULDER] = "shoulder", [MOTECH_ANATOMY_ELBOW] = "elbow", [MOTECH_ANATOMY_WRIST] = "wrist",
        [MOTECH_ANATOMY_HIP] = "hip",           [MOTECH_ANATOMY_KNEE] = "knee",   [MOTECH_ANATOMY_ANKLE] = "ankle",
        [MOTECH_ANATOMY_TAIL] = "tail"};
    for (uint32_t i = MOTECH_ANATOMY_SPINE; i < sizeof names / sizeof names[0]; ++i) {
        if (strcmp(names[i], name) == 0) {
            return i;
        }
    }
    return 0;
}

/**
 * Places the body of a bone as the fighter stands straight.
 * @param fighter The fighter.
 * @param bone One of its bones.
 * @return The place of its box in the space of the stance.
 */
static MoTechPose standing_body(const Pack_Fighter *fighter, const Pack_DollBone *bone) {
    const MoTechPose joint = fighter->stance[bone->joint];
    return (MoTechPose){motech_vec3_add(joint.position, motech_quat_rotate(joint.rotation, bone->box.position)),
                        motech_quat_normalize(motech_quat_mul(joint.rotation, bone->box.rotation))};
}

/**
 * Answers whether a joint belongs to the trunk or the tail, whose bones may carry several joints.
 * @param anatomy A MoTechAnatomy.
 * @return True for a spine, a neck, a collar bone and a tail.
 */
static bool of_trunk(uint32_t anatomy) {
    switch (anatomy) {
    case MOTECH_ANATOMY_SPINE:
    case MOTECH_ANATOMY_NECK:
    case MOTECH_ANATOMY_CLAVICLE:
    case MOTECH_ANATOMY_TAIL:
        return true;
    default:
        return false;
    }
}

/**
 * Answers whether a joint hangs on a shoulder or a hip, so that its limb goes straight on in the stance.
 * @param anatomy A MoTechAnatomy.
 * @return True for an elbow, a wrist, a knee and an ankle.
 */
static bool of_limb(uint32_t anatomy) {
    return !of_trunk(anatomy) && anatomy != MOTECH_ANATOMY_SHOULDER && anatomy != MOTECH_ANATOMY_HIP;
}

/**
 * Answers whether a bone is a hand or a foot. What hangs on one is a finger, a toe or a mark at its side, which says nothing of
 * the way it points.
 * @param anatomy A MoTechAnatomy.
 * @return True for a wrist and an ankle.
 */
static bool of_end(uint32_t anatomy) {
    return anatomy == MOTECH_ANATOMY_WRIST || anatomy == MOTECH_ANATOMY_ANKLE;
}

/**
 * Finds the joint of a limb below a bone. The bone runs there, since the middle of its skin lies beside it where a sleeve or a
 * claw stands out.
 * @param fighter The fighter.
 * @param bone One of its bones.
 * @return Its place in the stance, null for a bone of the trunk and for one with no joint below.
 */
static const MoTechVec3 *joint_below(const Pack_Fighter *fighter, const Pack_DollBone *bone) {
    for (uint32_t j = bone->joint + 1; !of_trunk(bone->anatomy) && j < fighter->joint_count; ++j) {
        if (fighter->joints[j].parent == (int32_t)bone->joint) {
            return &fighter->stance[j].position;
        }
    }
    return nullptr;
}

/**
 * Takes the part of a direction across a bone.
 * @param way A unit direction.
 * @param along The unit direction of the bone.
 * @return The part at right angles to the bone.
 */
static MoTechVec3 across(MoTechVec3 way, MoTechVec3 along) {
    return motech_vec3_sub(way, motech_vec3_scale(along, motech_vec3_dot(way, along)));
}

/**
 * Lets a joint of the trunk be straight the way its skeleton stands. The spine of a man goes up and that of a raptor goes to
 * the front, and neither is bent there.
 * @param trunk The axes of the stance.
 * @param place The joint with its directions, which this turns onto the bone.
 */
static void follow_bone(const MoTechTrunk *trunk, MoTechJointPlace *place) {
    place->along = place->bone;
    MoTechVec3 bend = across(place->bend, place->along);
    if (motech_vec3_length(bend) < ACROSS_LEAST) {
        bend = across(place->anatomy == MOTECH_ANATOMY_TAIL ? trunk->front : trunk->up, place->along);
    }
    place->bend = motech_vec3_normalize(bend);
}

/**
 * Moves a joint back along its bone until the body it turns lies ahead of it. The skin of a shoulder may reach a little over its
 * joint. A hand may lie far before a joint that stands at what it holds, so it turns where that hand begins.
 * @param half The half sides of the body.
 * @param place The joint with its bone. Its pivot moves.
 */
static void stand_behind(MoTechVec3 half, MoTechJointPlace *place) {
    const MoTechVec3 own = motech_quat_rotate(motech_quat_inverse(place->child.rotation), place->bone);
    const float reach = fabsf(own.x) * half.x + fabsf(own.y) * half.y + fabsf(own.z) * half.z;
    const float past = motech_vec3_dot(motech_vec3_sub(place->pivot, place->child.position), place->bone);
    if (past > -AHEAD_LEAST) {
        const float back = past + (past > reach ? reach : AHEAD_LEAST);
        place->pivot = motech_vec3_sub(place->pivot, motech_vec3_scale(place->bone, back));
    }
}

/**
 * Binds the joint between a bone and its parent in the stance of the fighter.
 * @param fighter The fighter, with its joints, stance and bones.
 * @param index A bone that has a parent.
 * @param out Receives the kind, the anatomy, both frames and the limits. The name, the parent and the body stay.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a bone that cannot be such a joint.
 */
int Pack_DollBind(const Pack_Fighter *fighter, uint32_t index, MoTechRagdollJoint *out) {
    if (index >= fighter->bone_count || fighter->bones[index].parent < 0) {
        return MOTECH_ERR_INVALID;
    }
    const Pack_DollBone *bone = &fighter->bones[index];
    const Pack_DollBone *parent = &fighter->bones[bone->parent];
    const MoTechVec3 above = fighter->stance[Pack_FighterPivot(fighter, parent)].position;
    MoTechJointPlace place = {.anatomy = bone->anatomy,
                              .parent = standing_body(fighter, parent),
                              .child = standing_body(fighter, bone),
                              .pivot = fighter->stance[Pack_FighterPivot(fighter, bone)].position};
    const MoTechVec3 limb = motech_vec3_normalize(motech_vec3_sub(place.pivot, above));
    const MoTechVec3 *below = joint_below(fighter, bone);
    place.bone = motech_vec3_normalize(motech_vec3_sub(below != nullptr ? *below : place.child.position, place.pivot));
    const float side = place.pivot.x - fighter->stance[fighter->bones[0].joint].position.x;
    const MoTechTrunk trunk = {.out = {side < 0.0f ? -1.0f : 1.0f, 0.0f, 0.0f},
                               .up = {0.0f, 1.0f, 0.0f},
                               .front = {0.0f, 0.0f, 1.0f}};
    const int status = motech_joint_stance(&trunk, limb, &place);
    if (status != MOTECH_OK) {
        return status;
    }
    const bool bare = below == nullptr && of_limb(bone->anatomy);
    if (of_trunk(bone->anatomy)) {
        follow_bone(&trunk, &place);
    } else if (bare || of_end(bone->anatomy)) {
        place.bone = place.along; /* no joint shows where it runs, and the stance is straight */
    }
    stand_behind(bone->half, &place);
    return motech_joint_bind(&place, out);
}

/**
 * Looks whether every joint of a doll can only bend the way a body does.
 * @param fighter The fighter, with its joints, stance and bones.
 * @return The first bone whose joint MoTech refuses, bone_count when it takes all.
 */
uint32_t Pack_DollCheck(const Pack_Fighter *fighter) {
    MoTechRagdollJoint joints[MOTECH_RAGDOLL_MAX_JOINTS] = {0};
    joints[0].parent = -1;
    for (uint32_t i = 1; i < fighter->bone_count; ++i) {
        joints[i].parent = fighter->bones[i].parent;
        if (Pack_DollBind(fighter, i, &joints[i]) != MOTECH_OK || motech_joint_check(joints, i) != MOTECH_OK) {
            return i;
        }
    }
    return fighter->bone_count;
}
