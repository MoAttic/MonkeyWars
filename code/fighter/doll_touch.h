/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Which bones of one ragdoll stop at each other. The physics lets the bones of a body pass through each other until
 * it is told the pairs that touch. Without them a head sinks into its own back and a leg into its own belly.
 */
#ifndef DOLL_TOUCH_H
#define DOLL_TOUCH_H

#include <stdint.h>

#include "motech/physics.h"
#include "motech/vec3.h"

/** The box of a bone in the world. */
typedef struct DollBox {
    MoTechPose place;
    MoTechVec3 half;
    int32_t parent; /* the bone it hangs on, a lower index, or -1 */
} DollBox;

/**
 * Tells how deep two boxes are in each other.
 * @param a One box.
 * @param b The other.
 * @return Metres of the shortest way apart, 0 for two that do not meet.
 */
float DollTouch_Depth(const DollBox *a, const DollBox *b);

/**
 * Lists the pairs that touch. Two bones on one joint never do, as they meet there. Two that are in each other already do
 * not either, or the physics would drive them apart.
 * @param boxes The bones as the ragdoll begins.
 * @param count The bones, 1 to MOTECH_RAGDOLL_MAX_JOINTS.
 * @param out Receives for each bone the bits of the lower bones it touches.
 */
void DollTouch_List(const DollBox *boxes, uint32_t count, uint64_t *out);

#endif
