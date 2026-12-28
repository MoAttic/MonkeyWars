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
 * Finds the way a bone runs from the joint it turns about. A limb runs to the joint below it, since the middle of its skin lies
 * beside the bone where a sleeve or a claw stands out. A forearm or a shin with no joint below goes on along the limb it hangs on,
 * since the stance is straight. A bone of the trunk, and any other with no joint below, runs to its middle.
 * @param fighter The fighter.
 * @param bone One of its bones.
 * @param trunk True for a bone of the trunk, which may carry several joints.
 * @param limb The direction of the bone above, from its joint to this one.
 * @param pivot The place of the joint it turns about.
 * @param middle The place of its body.
 * @return A unit direction, or the null vector for a bone without a length.
 */
static MoTechVec3 bone_line(const Pack_Fighter *fighter, const Pack_DollBone *bone, bool trunk, MoTechVec3 limb,
                            MoTechVec3 pivot, MoTechVec3 middle) {
    for (uint32_t j = bone->joint + 1; !trunk && j < fighter->joint_count; ++j) {
        if (fighter->joints[j].parent == (int32_t)bone->joint) {
            return motech_vec3_normalize(motech_vec3_sub(fighter->stance[j].position, pivot));
        }
    }
    const bool hinge = bone->anatomy == MOTECH_ANATOMY_ELBOW || bone->anatomy == MOTECH_ANATOMY_KNEE;
    return hinge ? limb : motech_vec3_normalize(motech_vec3_sub(middle, pivot));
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
    const bool trunk_joint = bone->anatomy == MOTECH_ANATOMY_SPINE || bone->anatomy == MOTECH_ANATOMY_NECK ||
                             bone->anatomy == MOTECH_ANATOMY_CLAVICLE || bone->anatomy == MOTECH_ANATOMY_TAIL;
    const MoTechVec3 limb = motech_vec3_normalize(motech_vec3_sub(place.pivot, above));
    place.bone = bone_line(fighter, bone, trunk_joint, limb, place.pivot, place.child.position);
    const float side = place.pivot.x - fighter->stance[fighter->bones[0].joint].position.x;
    const MoTechTrunk trunk = {.out = {side < 0.0f ? -1.0f : 1.0f, 0.0f, 0.0f},
                               .up = {0.0f, 1.0f, 0.0f},
                               .front = {0.0f, 0.0f, 1.0f}};
    const int status = motech_joint_stance(&trunk, limb, &place);
    if (status != MOTECH_OK) {
        return status;
    }
    if (trunk_joint) {
        follow_bone(&trunk, &place);
    }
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
