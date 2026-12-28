/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file doll_skeleton.c
 * @brief Which joint ties a bone of the cartridge to its parent, and how a skeleton stands straight.
 */
#include "fighter/doll_skeleton.h"

/**
 * Finds which joint of a body ties a bone to its parent. A bone turns about the highest of the bare joints that move with it, so
 * a forearm under an upper arm without skin is a whole arm and turns at the shoulder. A bare collar bone alone changes nothing.
 * @param skeleton The skeleton.
 * @param joint The joint that shows the skin of the bone.
 * @param rise The bare joints right above that move with it.
 * @return A MoTechAnatomy, 0 for joint 0.
 */
uint32_t DollSkeleton_Anatomy(const DollSkeleton *skeleton, uint32_t joint, uint32_t rise) {
    uint32_t anatomy = skeleton->anatomies[joint];
    for (uint32_t i = 0; i < rise && skeleton->parents[joint] >= 0; ++i) {
        joint = (uint32_t)skeleton->parents[joint];
        const uint32_t above = skeleton->anatomies[joint];
        anatomy = above != 0 && above != MOTECH_ANATOMY_CLAVICLE ? above : anatomy;
    }
    return anatomy;
}

/**
 * Gives how heavy a bone is beside the others. It is the weight of that part of a body and never the size of its box, since a
 * spike or a shell takes much room. A chest of all the weight over light hips would swing the whole body at each small turn.
 * @param anatomy The MoTechAnatomy of the bone, 0 for the root.
 * @return Kilograms in a body of about 71.
 */
float DollSkeleton_Weight(uint32_t anatomy) {
    static const float weights[] = {
        [0] = 12.0f,                      [MOTECH_ANATOMY_SPINE] = 22.0f,   [MOTECH_ANATOMY_NECK] = 5.0f,
        [MOTECH_ANATOMY_CLAVICLE] = 1.5f, [MOTECH_ANATOMY_SHOULDER] = 2.5f, [MOTECH_ANATOMY_ELBOW] = 1.5f,
        [MOTECH_ANATOMY_WRIST] = 0.6f,    [MOTECH_ANATOMY_HIP] = 9.0f,      [MOTECH_ANATOMY_KNEE] = 4.0f,
        [MOTECH_ANATOMY_ANKLE] = 1.2f,    [MOTECH_ANATOMY_TAIL] = 2.0f};
    return anatomy < sizeof weights / sizeof weights[0] ? weights[anatomy] : 0.0f;
}

/**
 * Stands a skeleton straight. A joint of the cartridge that is not turned lies along the axes of the whole body, so its limbs
 * hang straight once no joint is turned. A joint that no body has goes straight on from the limb above.
 * @param skeleton The skeleton.
 * @param places The place of each joint in any pose.
 * @param out Receives the place of each joint as it stands, joint 0 at the origin.
 * @return False for one that does not stand on its feet: a knee has to be under its hip and over its ankle.
 */
bool DollSkeleton_Stand(const DollSkeleton *skeleton, const MoTechPose *places, MoTechPose *out) {
    out[0] = (MoTechPose){{0.0f, 0.0f, 0.0f}, skeleton->standing};
    for (uint32_t i = 1; i < skeleton->count; ++i) {
        const int32_t above = skeleton->parents[i];
        const MoTechVec3 way = motech_vec3_sub(places[i].position, places[above].position);
        const MoTechVec3 held = motech_quat_rotate(motech_quat_inverse(places[above].rotation), way);
        out[i] = (MoTechPose){motech_vec3_add(out[above].position, motech_quat_rotate(skeleton->standing, held)),
                              skeleton->standing};
        if (skeleton->anatomies[i] == 0 && skeleton->parents[above] >= 0) {
            const MoTechVec3 limb = motech_vec3_sub(out[above].position, out[skeleton->parents[above]].position);
            out[i].position = motech_vec3_add(out[above].position, limb);
        }
    }
    bool stands = true;
    for (uint32_t i = 1; i < skeleton->count; ++i) {
        const bool knee = skeleton->anatomies[i] == MOTECH_ANATOMY_KNEE;
        const bool under_knee = skeleton->anatomies[skeleton->parents[i]] == MOTECH_ANATOMY_KNEE;
        const bool shin = knee || under_knee;
        const bool lower = !shin || out[i].position.y < out[skeleton->parents[i]].position.y;
        stands = stands && lower;
    }
    return stands;
}
