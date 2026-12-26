/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_fighter_feet.c
 * @brief The feet of a living fighter over the real ozz and Jolt tables: they stay on a flat floor,
 * one that hangs over a step rises onto it with a bent knee, and none moves where nothing lies below.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "fighter/fighter_doll.h"
#include "fighter/fighter_pose.h"
#include "motech/status.h"
#include "motech_jolt.h"
#include "motech_ozz.h"

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            (void)fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

enum { HIPS, THIGH_LEFT, SHIN_LEFT, FOOT_LEFT, THIGH_RIGHT, SHIN_RIGHT, FOOT_RIGHT, JOINTS };
constexpr float STEP = 0.2f; /* how high the level is where x is above 0 */
static const char *const NAMES[JOINTS] = {"hips", "thigh_l", "shin_l", "foot_l", "thigh_r", "shin_r", "foot_r"};
static const int32_t PARENTS[JOINTS] = {-1, HIPS, THIGH_LEFT, SHIN_LEFT, HIPS, THIGH_RIGHT, SHIN_RIGHT};
/* The knees stand a little before the line from hip to foot, as those of a fighter do. */
static const MoTechVec3 PLACES[JOINTS] = {{0.0f, 1.0f, 0.0f},   {0.2f, 0.95f, 0.0f},  {0.2f, 0.5f, 0.08f},
                                          {0.2f, 0.08f, 0.0f},  {-0.2f, 0.95f, 0.0f}, {-0.2f, 0.5f, 0.08f},
                                          {-0.2f, 0.08f, 0.0f}};

static bool s_there = true;

static bool level_in(const float low[3], const float high[3], MoTechLevelMesh *out) {
    static const MoTechVec3 corners[8] = {{-30.0f, 0.0f, -30.0f}, {-30.0f, 0.0f, 30.0f}, {0.0f, 0.0f, 30.0f},
                                          {0.0f, 0.0f, -30.0f},   {0.0f, STEP, -30.0f},  {0.0f, STEP, 30.0f},
                                          {30.0f, STEP, 30.0f},   {30.0f, STEP, -30.0f}};
    static const uint32_t indices[12] = {0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7};
    static const uint16_t surfaces[4] = {0};
    (void)low;
    (void)high;
    *out = (MoTechLevelMesh){corners, indices, surfaces, 8, 4};
    return s_there;
}

typedef struct Walker {
    MoTechSkeletonJoint joints[JOINTS];
    MoTechPose bind[JOINTS];
    Pack_DollBone bones[JOINTS];
    float upper[JOINTS], keys[JOINTS][7], inverse[JOINTS][16];
    Pack_Fighter fighter;
} Walker;

static void make_walker(Walker *w) {
    for (int j = 0; j < JOINTS; j++) {
        const MoTechVec3 above = PARENTS[j] < 0 ? motech_vec3(0.0f, 0.0f, 0.0f) : PLACES[PARENTS[j]];
        const MoTechVec3 own = motech_vec3_sub(PLACES[j], above);
        w->joints[j] = (MoTechSkeletonJoint){NAMES[j], PARENTS[j], {own, motech_quat_identity(), {1.0f, 1.0f, 1.0f}}};
        w->bind[j] = (MoTechPose){PLACES[j], motech_quat_identity()};
        w->keys[j][0] = own.x;
        w->keys[j][1] = own.y;
        w->keys[j][2] = own.z;
        w->keys[j][6] = 1.0f;
        /* the hinge of one knee is written the other way round, which a pack may do */
        w->bones[j] = (Pack_DollBone){.joint = (uint32_t)j,
                                      .parent = PARENTS[j],
                                      .kind = j == SHIN_LEFT || j == SHIN_RIGHT ? MOTECH_JOINT_HINGE : MOTECH_JOINT_BALL,
                                      .hinge = {j == SHIN_LEFT ? 1.0f : -1.0f, 0.0f, 0.0f}};
        for (int i = 0; i < 16; i += 5) {
            w->inverse[j][i] = 1.0f;
        }
    }
    w->fighter = (Pack_Fighter){.joints = w->joints,
                                .joint_count = JOINTS,
                                .bind = w->bind,
                                .upper = w->upper,
                                .bones = w->bones,
                                .bone_count = JOINTS,
                                .model = {.bind = w->inverse, .bone_count = JOINTS}};
    for (int c = 0; c < PACK_CLIP_COUNT; c++) {
        w->fighter.clips[c] = (Pack_Clip){1, 30.0f, true, w->keys};
    }
    for (int t = 0; t < PACK_TAG_COUNT; t++) {
        w->fighter.tags[t] = (Pack_Tag){HIPS, {0.0f, 0.0f, 0.0f}, motech_quat_identity()};
    }
}

static const MoTechPose *stand(FighterDolls *dolls, FighterPose *pose, float x, int feet) {
    static const FighterInput standing = {.grounded = true};
    const FighterStand at = {.model = {{x, 0.0f, 0.0f}, motech_quat_identity()},
                             .world = FighterDolls_World(dolls),
                             .level = FighterDolls_LevelGroup()};
    CHECK(FighterDolls_Near(dolls, at.model.position, 1.0f) == MOTECH_OK);
    CHECK(FighterPose_Step(pose, &standing, 0.1f) == MOTECH_OK);
    CHECK(FighterPose_Plant(pose, &at) == feet);
    return FighterPose_Joints(pose);
}

int main(void) {
    MoTechOzz *ozz = nullptr;
    MoTechJolt *jolt = nullptr;
    CHECK(motech_ozz_create(&ozz) == MOTECH_OK && motech_jolt_create(&jolt) == MOTECH_OK);
    static Walker walker;
    make_walker(&walker);
    char why[128] = "";
    FighterRig *rig = nullptr;
    CHECK(FighterRig_Create(motech_ozz_api(ozz), &walker.fighter, &rig, why, sizeof(why)) == MOTECH_OK);
    FighterPose *pose = nullptr;
    CHECK(FighterPose_Create(rig, &pose) == MOTECH_OK);
    FighterDolls *dolls = nullptr;
    CHECK(FighterDolls_Create(motech_jolt_api(jolt), level_in, &dolls) == MOTECH_OK);

    const MoTechPose *joints = stand(dolls, pose, -5.0f, 2);
    CHECK(fabsf(joints[FOOT_LEFT].position.y - 0.08f) < 0.01f && fabsf(joints[FOOT_RIGHT].position.y - 0.08f) < 0.01f);

    joints = stand(dolls, pose, 0.0f, 2); /* the left foot is over the step */
    (void)printf("on a step of %.2f m the feet are at %.3f and %.3f m, the knee at %.3f m\n", (double)STEP,
                 (double)joints[FOOT_LEFT].position.y, (double)joints[FOOT_RIGHT].position.y,
                 (double)joints[SHIN_LEFT].position.z);
    CHECK(fabsf(joints[FOOT_LEFT].position.y - 0.08f - STEP) < 0.02f);
    CHECK(fabsf(joints[FOOT_RIGHT].position.y - 0.08f) < 0.01f);
    CHECK(joints[SHIN_LEFT].position.z > PLACES[SHIN_LEFT].z + 0.05f); /* the knee bends forward */
    CHECK(fabsf(joints[HIPS].position.y - 1.0f) < 0.001f);

    s_there = false;
    FighterDolls *empty = nullptr;
    CHECK(FighterDolls_Create(motech_jolt_api(jolt), level_in, &empty) == MOTECH_OK);
    joints = stand(empty, pose, 0.0f, 0);
    CHECK(fabsf(joints[FOOT_LEFT].position.y - 0.08f) < 0.01f);
    CHECK(FighterPose_Plant(pose, nullptr) == MOTECH_ERR_INVALID);

    FighterDolls_Destroy(empty);
    FighterDolls_Destroy(dolls);
    FighterPose_Destroy(pose);
    FighterRig_Destroy(rig);
    motech_jolt_destroy(jolt);
    motech_ozz_destroy(ozz);
    return 0;
}
