/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The game side of the native animation clip: one decoded clip per resource cache node, read by the pose code
 * through the clip itself (code/assets/anim_clip.h) with no handle or token in between.
 */
#ifndef PORT_ANIM_CLIP_H
#define PORT_ANIM_CLIP_H

#include <stddef.h>
#include <stdint.h>

#include "assets/anim_clip.h"

/**
 * Finds the decoded clip of a resource cache node, decoding the pack the first time or when the node holds other bytes.
 * @param node Resource cache node that owns the pack.
 * @param pack Host copy of the expanded animation resource pack.
 * @return The clip, or NULL with the refusal reported to stderr when the pack is malformed.
 */
const Pack_AnimClip *Anim_ClipForResource(const void *node, const void *pack);

/**
 * Frees the clip decoded for a resource cache node, if any.
 * @param node Resource cache node that is recycled or released.
 */
void Anim_ClipDropNode(const void *node);

/**
 * Reads the effect record of an animation object pack.
 * @param pack Host copy of the animation object pack.
 * @param info Receives the effect count and the encoded angle.
 * @return Nonzero when the record was read.
 */
int Anim_ObjectInfoForResource(const void *pack, unsigned short info[2]);

/**
 * Locates one section of a pack in the resource directory space.
 * @param pack Host copy of the pack, whose word 0 is the section count.
 * @param bankKey Directory key of the pack itself.
 * @param index Section number.
 * @param key Receives the directory key of the section.
 * @param size Receives the section size in bytes.
 * @return Nonzero when the section exists.
 */
int Anim_LocateSection(const void *pack, int bankKey, int index, int *key, int *size);

/**
 * Reads the channel pair of one joint.
 * @param clip Decoded clip, or NULL for none.
 * @param joint Joint number.
 * @param translation Receives the translation channel or -1.
 * @param rotation Receives the rotation channel or -1.
 * @return Nonzero when the clip holds the joint.
 */
static inline int Anim_ClipBone(const Pack_AnimClip *clip, unsigned int joint, short *translation, short *rotation) {
    if (clip == NULL || joint >= clip->jointCount) {
        return 0;
    }
    *translation = clip->bones[joint].translation;
    *rotation = clip->bones[joint].rotation;
    return 1;
}

/**
 * Reads the initial position of one joint.
 * @param clip Decoded clip, or NULL for none.
 * @param joint Joint number.
 * @return Three floats, or NULL when the clip does not hold the joint.
 */
static inline const float *Anim_ClipInitialPosition(const Pack_AnimClip *clip, unsigned int joint) {
    return (clip != NULL && joint < clip->jointCount) ? clip->initial[joint].position : NULL;
}

/**
 * Reads the initial rotation of one joint.
 * @param clip Decoded clip, or NULL for none.
 * @param joint Joint number.
 * @return Four quaternion halfwords scaled by 32767, or NULL when the clip does not hold the joint.
 */
static inline const short *Anim_ClipInitialRotation(const Pack_AnimClip *clip, unsigned int joint) {
    return (clip != NULL && joint < clip->jointCount) ? clip->initial[joint].rotation : NULL;
}

#endif
