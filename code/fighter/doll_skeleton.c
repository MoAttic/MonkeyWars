/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file doll_skeleton.c
 * @brief How a skeleton of the cartridge stands straight.
 */
#include "fighter/doll_skeleton.h"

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
