/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The joints of a doll: which joint of a body each bone stands for, bound to its reach by the ragdoll anatomy of MoTech
 * as the fighter stands straight. No limit of a joint is a number of this game.
 */
#ifndef PACK_DOLL_H
#define PACK_DOLL_H

#include <stdint.h>

#include "assets/pack_fighter.h"
#include "motech/physics.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Finds the anatomy that a ragdoll.json names.
 * @param name Such as "knee".
 * @return A MoTechAnatomy, 0 for a name that is none.
 */
uint32_t Pack_DollAnatomy(const char *name);
/**
 * Binds the joint between a bone and its parent in the stance of the fighter.
 * @param fighter The fighter, with its joints, stance and bones.
 * @param index A bone that has a parent.
 * @param out Receives the kind, the anatomy, both frames and the limits. The name, the parent and the body stay.
 * @return MOTECH_OK, or MOTECH_ERR_INVALID for a bone that cannot be such a joint.
 */
int Pack_DollBind(const Pack_Fighter *fighter, uint32_t index, MoTechRagdollJoint *out);
/**
 * Looks whether every joint of a doll can only bend the way a body does.
 * @param fighter The fighter, with its joints, stance and bones.
 * @return The first bone whose joint MoTech refuses, bone_count when it takes all.
 */
uint32_t Pack_DollCheck(const Pack_Fighter *fighter);

#ifdef __cplusplus
}
#endif

#endif
