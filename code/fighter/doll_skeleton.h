/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The skeletons of the cartridge that leave a body: which joint of a body each of their joints is, and how they stand.
 * The cartridge names no joint, so a skeleton is known by which joint hangs on which.
 */
#ifndef DOLL_SKELETON_H
#define DOLL_SKELETON_H

#include <stdint.h>

#include "motech/physics.h"
#include "motech/ragdoll_anatomy.h"

typedef struct DollSkeleton {
    const int32_t *parents;    /* the joint above each joint, -1 for joint 0 alone */
    const uint32_t *anatomies; /* MoTechAnatomy of each joint, 0 for joint 0 and for a joint that no body has */
    uint32_t count;
    MoTechQuat standing; /* the turn of every joint as the skeleton stands straight, y up and facing +z */
} DollSkeleton;

/**
 * Finds the skeleton that joints make.
 * @param parents The joint above each joint, -1 for joint 0 alone.
 * @param count The joints.
 * @return The skeleton, null for one that this game does not know.
 */
const DollSkeleton *DollSkeleton_Find(const int32_t *parents, uint32_t count);
/**
 * Finds which joint of a body ties a bone to its parent. A bone turns about the highest of the bare joints that move with it, so
 * a forearm under an upper arm without skin is a whole arm and turns at the shoulder. A bare collar bone alone changes nothing.
 * @param skeleton The skeleton.
 * @param joint The joint that shows the skin of the bone.
 * @param rise The bare joints right above that move with it.
 * @return A MoTechAnatomy, 0 for joint 0.
 */
uint32_t DollSkeleton_Anatomy(const DollSkeleton *skeleton, uint32_t joint, uint32_t rise);
/**
 * Gives how heavy a bone is beside the others. It is the weight of that part of a body and never the size of its box, since a
 * spike or a shell takes much room. A chest of all the weight over light hips would swing the whole body at each small turn.
 * @param anatomy The MoTechAnatomy of the bone, 0 for the root.
 * @return Kilograms in a body of about 71.
 */
float DollSkeleton_Weight(uint32_t anatomy);
/**
 * Stands a skeleton straight. A joint of the cartridge that is not turned lies along the axes of the whole body, so its limbs
 * hang straight once no joint is turned. A joint that no body has goes straight on from the limb above.
 * @param skeleton The skeleton.
 * @param places The place of each joint in any pose.
 * @param out Receives the place of each joint as it stands, joint 0 at the origin.
 * @return False for one that does not stand on its feet: a knee has to be under its hip and over its ankle.
 */
bool DollSkeleton_Stand(const DollSkeleton *skeleton, const MoTechPose *places, MoTechPose *out);

#endif
