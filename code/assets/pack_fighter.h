/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The files of one pack character: model, rig, clips, ragdoll and gib sheet, checked as a whole.
 */
#ifndef PACK_FIGHTER_H
#define PACK_FIGHTER_H

#include <stddef.h>
#include <stdint.h>

#include "assets/pack_additive.h"
#include "assets/pack_model.h"
#include "motech/animation.h"
#include "motech/physics.h"
#include "motech/ragdoll_anatomy.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum Pack_ClipId {
    PACK_CLIP_PORTRAIT, PACK_CLIP_IDLE_BREATH, PACK_CLIP_RUN, PACK_CLIP_RUN_BACK, PACK_CLIP_STRAFE_LEFT,
    PACK_CLIP_STRAFE_RIGHT, PACK_CLIP_JUMP, PACK_CLIP_CLIMB, PACK_CLIP_SWIM_IDLE, PACK_CLIP_SWIM_FORWARD, PACK_CLIP_SHOOT,
    PACK_CLIP_SWING, PACK_CLIP_STAB, PACK_CLIP_THROW, PACK_CLIP_PAIN, PACK_CLIP_DEATH, PACK_CLIP_COUNT
} Pack_ClipId;
typedef enum Pack_TagId { PACK_TAG_WEAPON, PACK_TAG_MUZZLE, PACK_TAG_HEAD, PACK_TAG_CHEST, PACK_TAG_FLAG, PACK_TAG_COUNT } Pack_TagId;
typedef struct Pack_Tag { uint32_t joint; MoTechVec3 position; MoTechQuat rotation; } Pack_Tag; /* in the space of the joint */
typedef struct Pack_Clip {
    uint32_t frames;
    float rate; /* frames in a second */
    bool loop;
    const float (*keys)[7]; /* frames * joint_count rows: position x y z, rotation x y z w, in the space of the parent */
} Pack_Clip;
typedef struct Pack_DollBone {
    uint32_t joint; /* index into joints */
    int32_t parent; /* index into bones, -1 for the root */
    uint32_t anatomy; /* MoTechAnatomy: which joint of a body ties it to its parent. 0 for the root */
    float mass, strength;
    MoTechVec3 end;   /* the far end of the bone, in the space of the joint. The near end is the joint itself */
    MoTechPose box;   /* the box around the bone and all the skin it carries, in the space of the joint */
    MoTechVec3 half;  /* half the sides of that box */
    uint32_t rise;    /* the joints right above that move with it. It turns about the highest of them, 0 for its own joint */
} Pack_DollBone;
/* All of it is in the space of the game, the mirror of the pack in x: the character faces +z and its right is +x. */
typedef struct Pack_Fighter {
    MoTechSkeletonJoint *joints; /* the rest pose, frame 0 of idle_breath */
    uint32_t joint_count;
    MoTechPose *bind;   /* the place of each joint at rest in the space of the model */
    MoTechPose *stance; /* the place of each joint as it stands straight, y up and facing +z. The reach of a joint counts from it */
    float *upper;       /* 1 for a joint of the upper body, 0 for the rest */
    Pack_Tag tags[PACK_TAG_COUNT];
    Pack_Clip clips[PACK_CLIP_COUNT];
    Pack_DollBone *bones;
    uint32_t bone_count;
    struct GibSheet *gibs; /* where it comes apart (assets/pack_gibs.h), null for one without a gibs.json, which stays whole */
    Pack_Model model;   /* its bind holds the inverse bind matrices */
    Pack_Model preview_model; /* what a bay shows, with the bind of model. It has no vertex where the bay shows model */
    void *storage;      /* names and keys, one block */
} Pack_Fighter;
/**
 * Finds the joint a bone turns about.
 * @param fighter The fighter, with its joints and bones.
 * @param bone One of its bones.
 * @return An index into joints.
 */
static inline uint32_t Pack_FighterPivot(const Pack_Fighter *fighter, const Pack_DollBone *bone)
{
    uint32_t joint = bone->joint;
    for (uint32_t i = 0; i < bone->rise && fighter->joints[joint].parent >= 0; ++i) joint = (uint32_t)fighter->joints[joint].parent;
    return joint;
}
/**
 * Finds the bone that carries each joint: its own or the one it moves with, else the nearest above it, and the root bone for a
 * joint above the doll.
 * @param fighter The fighter, with its joints and bones.
 * @param out Receives an index into bones for each joint, room for joint_count.
 */
static inline void Pack_FighterCarriers(const Pack_Fighter *fighter, uint32_t *out)
{
    const uint32_t none = fighter->bone_count;
    for (uint32_t j = 0; j < fighter->joint_count; ++j) out[j] = none;
    for (uint32_t i = 0; i < fighter->bone_count; ++i) {
        int32_t joint = (int32_t)fighter->bones[i].joint;
        for (uint32_t up = 0; up <= fighter->bones[i].rise && joint >= 0; ++up) {
            out[joint] = i;
            joint = fighter->joints[joint].parent;
        }
    }
    for (uint32_t j = 0; j < fighter->joint_count; ++j) {
        const int32_t parent = fighter->joints[j].parent;
        if (out[j] == none && parent >= 0) out[j] = out[parent];
    }
    for (uint32_t j = 0; j < fighter->joint_count; ++j)
        if (out[j] == none) out[j] = 0;
}
int Pack_FighterLoad(const MoTechVfs *vfs, const Pack_Character *character, Pack_Fighter *out, char *why, size_t capacity);
void Pack_FighterFree(Pack_Fighter *fighter);
/* Looks whether the documents of a character are there, and reads none of them. The first use of the character reads them. */
bool Pack_FighterThere(const MoTechVfs *vfs, const Pack_Character *character, char *why, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif
