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
 * Stands a skeleton straight. A joint of the cartridge that is not turned lies along the axes of the whole body, so its limbs
 * hang straight once no joint is turned.
 * @param skeleton The skeleton.
 * @param places The place of each joint in any pose.
 * @param out Receives the place of each joint as it stands, joint 0 at the origin.
 */
void DollSkeleton_Stand(const DollSkeleton *skeleton, const MoTechPose *places, MoTechPose *out) {
    out[0] = (MoTechPose){{0.0f, 0.0f, 0.0f}, skeleton->standing};
    for (uint32_t i = 1; i < skeleton->count; ++i) {
        const int32_t above = skeleton->parents[i];
        const MoTechVec3 way = motech_vec3_sub(places[i].position, places[above].position);
        const MoTechVec3 held = motech_quat_rotate(motech_quat_inverse(places[above].rotation), way);
        out[i] = (MoTechPose){motech_vec3_add(out[above].position, motech_quat_rotate(skeleton->standing, held)),
                              skeleton->standing};
    }
}
