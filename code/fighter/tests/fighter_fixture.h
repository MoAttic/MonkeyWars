/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file fighter_fixture.h
 * @brief One pack character made in code: 8 joints with a box each, 16 clips of 4 frames, five
 * tags and a doll of 5 bones. It faces +z, so its right hand is at -x. Each clip moves its own
 * joints, so a test can tell from a pose which clips played.
 */
#ifndef FIGHTER_FIXTURE_H
#define FIGHTER_FIXTURE_H

#include <math.h>
#include <string.h>

#include "assets/pack_fighter.h"
#include "motech/animation.h"
#include "motech/physics.h"

enum {
    FIXTURE_ROOT,
    FIXTURE_HIPS,
    FIXTURE_CHEST,
    FIXTURE_HEAD,
    FIXTURE_ARM,
    FIXTURE_HAND,
    FIXTURE_LEG_LEFT,
    FIXTURE_LEG_RIGHT,
    FIXTURE_JOINTS
};
enum { FIXTURE_FRAMES = 4, FIXTURE_BONES = 5, FIXTURE_CORNERS = 8, FIXTURE_SIDES = 36 };
constexpr float FIXTURE_RATE = 8.0f;

typedef struct FighterFixture {
    Pack_Fighter fighter; /* points into the arrays below, so the fixture is never copied */
    MoTechSkeletonJoint joints[FIXTURE_JOINTS];
    MoTechPose bind[FIXTURE_JOINTS];
    float upper[FIXTURE_JOINTS];
    float keys[PACK_CLIP_COUNT][FIXTURE_FRAMES * FIXTURE_JOINTS][7];
    Pack_DollBone bones[FIXTURE_BONES];
    R_Vertex vertices[FIXTURE_JOINTS * FIXTURE_CORNERS];
    uint16_t vertex_bones[FIXTURE_JOINTS * FIXTURE_CORNERS];
    uint16_t indices[FIXTURE_JOINTS * FIXTURE_SIDES];
    Pack_ModelPart parts[FIXTURE_JOINTS];
    R_MaterialDef material;
    float inverse[FIXTURE_JOINTS][16];
} FighterFixture;

/* Turns one joint of one frame around x, y or z, the axis 0, 1 or 2. */
static inline void FighterFixture_Turn(FighterFixture *f, Pack_ClipId clip, int frame, int joint,
                                       int axis, float angle) {
    float *row = f->keys[clip][frame * FIXTURE_JOINTS + joint];
    row[3 + axis] = sinf(angle / 2.0f);
    row[6] = cosf(angle / 2.0f);
}

static inline void FighterFixture_Joints(FighterFixture *f) {
    static const char *const names[FIXTURE_JOINTS] = {"root", "hips", "chest", "head",
                                                      "arm",  "hand", "leg_l", "leg_r"};
    static const int32_t parents[FIXTURE_JOINTS] = {
        -1,          FIXTURE_ROOT, FIXTURE_HIPS, FIXTURE_CHEST, FIXTURE_CHEST,
        FIXTURE_ARM, FIXTURE_HIPS, FIXTURE_HIPS};
    static const MoTechVec3 places[FIXTURE_JOINTS] = {
        {0.0f, 0.0f, 0.0f},  {0.0f, 1.0f, 0.0f},  {0.0f, 1.3f, 0.0f},   {0.0f, 1.6f, 0.0f},
        {-0.2f, 1.4f, 0.0f}, {-0.2f, 1.4f, 0.3f}, {0.15f, 0.95f, 0.0f}, {-0.15f, 0.95f, 0.0f}};
    for (int j = 0; j < FIXTURE_JOINTS; j++) {
        const MoTechVec3 above =
            parents[j] < 0 ? motech_vec3(0.0f, 0.0f, 0.0f) : places[parents[j]];
        f->joints[j] = (MoTechSkeletonJoint){
            names[j],
            parents[j],
            {motech_vec3_sub(places[j], above), motech_quat_identity(), {1.0f, 1.0f, 1.0f}}};
        f->bind[j] = (MoTechPose){places[j], motech_quat_identity()};
        f->upper[j] = j >= FIXTURE_CHEST && j <= FIXTURE_HAND ? 1.0f : 0.0f;
    }
}

static inline void FighterFixture_Clips(FighterFixture *f) {
    for (int c = 0; c < PACK_CLIP_COUNT; c++) {
        for (int i = 0; i < FIXTURE_FRAMES * FIXTURE_JOINTS; i++) {
            const MoTechVec3 rest = f->joints[i % FIXTURE_JOINTS].rest.position;
            float *row = f->keys[c][i];
            row[0] = rest.x;
            row[1] = rest.y;
            row[2] = rest.z;
            row[6] = 1.0f;
        }
        f->fighter.clips[c] = (Pack_Clip){FIXTURE_FRAMES, FIXTURE_RATE,
                                          c != PACK_CLIP_PORTRAIT && c != PACK_CLIP_JUMP &&
                                              c != PACK_CLIP_SHOOT && c != PACK_CLIP_SWING &&
                                              c != PACK_CLIP_STAB && c != PACK_CLIP_THROW &&
                                              c != PACK_CLIP_PAIN &&
                                              c != PACK_CLIP_DEATH,
                                          f->keys[c]};
    }
    for (int i = 0; i < FIXTURE_FRAMES; i++) {
        const float step = (float)i;
        FighterFixture_Turn(f, PACK_CLIP_PORTRAIT, i, FIXTURE_HEAD, 1, 0.5f);
        FighterFixture_Turn(f, PACK_CLIP_RUN, i, FIXTURE_LEG_LEFT, 0, 0.2f * step);
        FighterFixture_Turn(f, PACK_CLIP_RUN, i, FIXTURE_LEG_RIGHT, 0, -0.2f * step);
        FighterFixture_Turn(f, PACK_CLIP_STRAFE_LEFT, i, FIXTURE_LEG_LEFT, 2, 0.5f);
        FighterFixture_Turn(f, PACK_CLIP_STRAFE_RIGHT, i, FIXTURE_LEG_LEFT, 2, -0.5f);
        FighterFixture_Turn(f, PACK_CLIP_JUMP, i, FIXTURE_LEG_LEFT, 0, -1.0f);
        FighterFixture_Turn(f, PACK_CLIP_RUN_BACK, i, FIXTURE_LEG_LEFT, 0, -0.3f * step);
        f->keys[PACK_CLIP_CLIMB][i * FIXTURE_JOINTS + FIXTURE_HIPS][1] = 0.6f;
        FighterFixture_Turn(f, PACK_CLIP_CLIMB, i, FIXTURE_LEG_RIGHT, 0, 0.2f * step);
        FighterFixture_Turn(f, PACK_CLIP_SWIM_IDLE, i, FIXTURE_LEG_LEFT, 2, 0.25f);
        FighterFixture_Turn(f, PACK_CLIP_SWIM_FORWARD, i, FIXTURE_LEG_RIGHT, 2, 0.7f);
        FighterFixture_Turn(f, PACK_CLIP_SWIM_FORWARD, i, FIXTURE_ARM, 1, 0.2f * step);
        FighterFixture_Turn(f, PACK_CLIP_SHOOT, i, FIXTURE_ARM, 0, -0.3f);
        FighterFixture_Turn(f, PACK_CLIP_SHOOT, i, FIXTURE_LEG_RIGHT, 0, 0.9f);
        FighterFixture_Turn(f, PACK_CLIP_SWING, i, FIXTURE_ARM, 1, 0.8f);
        FighterFixture_Turn(f, PACK_CLIP_STAB, i, FIXTURE_ARM, 2, 0.6f);
        FighterFixture_Turn(f, PACK_CLIP_THROW, i, FIXTURE_ARM, 0, -1.2f);
        for (int c = PACK_CLIP_SWING; c <= PACK_CLIP_THROW; c++) {
            FighterFixture_Turn(f, (Pack_ClipId)c, i, FIXTURE_LEG_RIGHT, 0, 0.9f);
        }
        FighterFixture_Turn(f, PACK_CLIP_PAIN, i, FIXTURE_CHEST, 0, 0.4f);
        FighterFixture_Turn(f, PACK_CLIP_PAIN, i, FIXTURE_LEG_RIGHT, 0, 1.2f);
        FighterFixture_Turn(f, PACK_CLIP_DEATH, i, FIXTURE_HIPS, 2, 0.3f * step);
    }
}

static inline Pack_DollBone FighterFixture_Bone(uint32_t joint, int32_t parent, uint32_t anatomy,
                                                float end, float thick, float mass) {
    return (Pack_DollBone){.joint = joint,
                           .parent = parent,
                           .anatomy = anatomy,
                           .mass = mass,
                           .strength = 1.0f,
                           .end = {0.0f, end, 0.0f},
                           .box = {{0.0f, end / 2.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}},
                           .half = {thick, fabsf(end) / 2.0f, thick}};
}

/* A box of 10 cm around each joint, with the inverse bind matrix of the joint. */
static inline void FighterFixture_Model(FighterFixture *f) {
    static const uint16_t sides[FIXTURE_SIDES] = {0, 2, 1, 1, 2, 3, 4, 5, 6, 5, 7, 6,
                                                  0, 1, 4, 1, 5, 4, 2, 6, 3, 3, 6, 7,
                                                  0, 4, 2, 2, 4, 6, 1, 3, 5, 3, 7, 5};
    for (int j = 0; j < FIXTURE_JOINTS; j++) {
        const MoTechVec3 middle = f->bind[j].position;
        for (int c = 0; c < FIXTURE_CORNERS; c++) {
            const int v = j * FIXTURE_CORNERS + c;
            f->vertices[v] = (R_Vertex){.position = {middle.x + (((unsigned)c & 1u) != 0 ? 0.05f : -0.05f),
                                                     middle.y + (((unsigned)c & 2u) != 0 ? 0.05f : -0.05f),
                                                     middle.z + (((unsigned)c & 4u) != 0 ? 0.05f : -0.05f)},
                                        .color = {1.0f, 1.0f, 1.0f, 1.0f}};
            f->vertex_bones[v] = (uint16_t)j;
        }
        for (int i = 0; i < FIXTURE_SIDES; i++) {
            f->indices[j * FIXTURE_SIDES + i] = (uint16_t)(j * FIXTURE_CORNERS + sides[i]);
        }
        f->parts[j] = (Pack_ModelPart){.first_index = (uint32_t)(j * FIXTURE_SIDES),
                                       .index_count = FIXTURE_SIDES,
                                       .bone = (uint32_t)j};
        float *m = f->inverse[j];
        m[0] = m[5] = m[10] = m[15] = 1.0f;
        m[12] = -middle.x;
        m[13] = -middle.y;
        m[14] = -middle.z;
    }
    f->fighter.model = (Pack_Model){.vertices = f->vertices,
                                    .vertex_bones = f->vertex_bones,
                                    .vertex_count = FIXTURE_JOINTS * FIXTURE_CORNERS,
                                    .indices = f->indices,
                                    .index_count = FIXTURE_JOINTS * FIXTURE_SIDES,
                                    .parts = f->parts,
                                    .part_count = FIXTURE_JOINTS,
                                    .materials = &f->material,
                                    .material_count = 1,
                                    .bind = f->inverse,
                                    .bone_count = FIXTURE_JOINTS};
}

static inline void FighterFixture_Make(FighterFixture *f) {
    memset(f, 0, sizeof(*f));
    FighterFixture_Joints(f);
    FighterFixture_Clips(f);
    FighterFixture_Model(f);
    const MoTechQuat rest = motech_quat_identity();
    f->fighter.tags[PACK_TAG_WEAPON] = (Pack_Tag){FIXTURE_HAND, {0.0f, 0.0f, 0.0f}, rest};
    f->fighter.tags[PACK_TAG_MUZZLE] = (Pack_Tag){FIXTURE_HAND, {0.0f, 0.0f, 0.3f}, rest};
    f->fighter.tags[PACK_TAG_HEAD] = (Pack_Tag){FIXTURE_HEAD, {0.0f, 0.1f, 0.0f}, rest};
    f->fighter.tags[PACK_TAG_CHEST] = (Pack_Tag){FIXTURE_CHEST, {0.0f, 0.0f, 0.1f}, rest};
    f->fighter.tags[PACK_TAG_FLAG] = (Pack_Tag){FIXTURE_HIPS, {0.0f, 0.0f, -0.15f}, rest};
    f->bones[0] = FighterFixture_Bone(FIXTURE_HIPS, -1, 0, 0.3f, 0.12f, 10.0f);
    f->bones[1] = FighterFixture_Bone(FIXTURE_CHEST, 0, MOTECH_ANATOMY_SPINE, 0.3f, 0.12f, 20.0f);
    f->bones[2] = FighterFixture_Bone(FIXTURE_HEAD, 1, MOTECH_ANATOMY_NECK, 0.2f, 0.09f, 5.0f);
    f->bones[3] = FighterFixture_Bone(FIXTURE_LEG_LEFT, 0, MOTECH_ANATOMY_HIP, -0.8f, 0.08f, 8.0f);
    f->bones[4] = FighterFixture_Bone(FIXTURE_LEG_RIGHT, 0, MOTECH_ANATOMY_HIP, -0.8f, 0.08f, 8.0f);
    f->fighter.joints = f->joints;
    f->fighter.joint_count = FIXTURE_JOINTS;
    f->fighter.bind = f->bind;
    f->fighter.stance = f->bind; /* it rests as it stands */
    f->fighter.upper = f->upper;
    f->fighter.bones = f->bones;
    f->fighter.bone_count = FIXTURE_BONES;
}

#endif
