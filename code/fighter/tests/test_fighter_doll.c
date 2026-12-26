/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_fighter_doll.c
 * @brief The ragdolls over the real Jolt table: a fall to rest on a floor, equal runs, the drive to
 * a pose, the masks of two ragdolls and the refusals. The character is made in code.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fighter/fighter_doll.h"
#include "motech/status.h"
#include "motech_jolt.h"

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            (void)fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

enum { JOINTS = 8, BONES = 5, DOLLS = 8 };
enum { ROOT, HIPS, CHEST, HEAD, LEG_LEFT, LEG_RIGHT, FOOT_LEFT, FOOT_RIGHT };
constexpr float TICK = 1.0f / 60.0f;
constexpr MoTechTickRate RATE = {60, MOTECH_NS_PER_SECOND};

static const char *const NAMES[JOINTS] = {"root",  "hips",  "chest",  "head",
                                          "leg_l", "leg_r", "foot_l", "foot_r"};
static const int32_t PARENTS[JOINTS] = {-1, ROOT, HIPS, CHEST, HIPS, HIPS, LEG_LEFT, LEG_RIGHT};
static const MoTechVec3 PLACES[JOINTS] = {
    {0.0f, 0.0f, 0.0f},   {0.0f, 1.0f, 0.0f},    {0.0f, 1.3f, 0.0f},   {0.0f, 1.6f, 0.0f},
    {0.15f, 0.95f, 0.0f}, {-0.15f, 0.95f, 0.0f}, {0.15f, 0.15f, 0.0f}, {-0.15f, 0.15f, 0.0f}};

typedef struct Scout {
    MoTechSkeletonJoint joints[JOINTS];
    MoTechPose bind[JOINTS];
    Pack_DollBone bones[BONES];
    Pack_Fighter fighter;
} Scout;

static Pack_DollBone bone(uint32_t joint, int32_t parent, uint32_t kind, float end, float thick,
                          float mass) {
    return (Pack_DollBone){.joint = joint,
                           .parent = parent,
                           .kind = kind,
                           .mass = mass,
                           .swing = 0.6f,
                           .twist_min = -1.0f,
                           .twist_max = 1.0f,
                           .strength = 1.0f,
                           .end = {0.0f, end, 0.0f},
                           .box = {{0.0f, end / 2.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}},
                           .half = {thick, fabsf(end) / 2.0f, thick},
                           .hinge = {1.0f, 0.0f, 0.0f}};
}

static void make_scout(Scout *scout) {
    memset(scout, 0, sizeof(*scout));
    for (int j = 0; j < JOINTS; j++) {
        const MoTechVec3 above =
            PARENTS[j] < 0 ? motech_vec3(0.0f, 0.0f, 0.0f) : PLACES[PARENTS[j]];
        scout->joints[j] = (MoTechSkeletonJoint){
            NAMES[j],
            PARENTS[j],
            {motech_vec3_sub(PLACES[j], above), motech_quat_identity(), {1.0f, 1.0f, 1.0f}}};
        scout->bind[j] = (MoTechPose){PLACES[j], motech_quat_identity()};
    }
    scout->bones[0] = bone(HIPS, -1, MOTECH_JOINT_BALL, 0.3f, 0.12f, 10.0f);
    scout->bones[1] = bone(CHEST, 0, MOTECH_JOINT_BALL, 0.3f, 0.12f, 20.0f);
    scout->bones[2] = bone(HEAD, 1, MOTECH_JOINT_BALL, 0.2f, 0.09f, 5.0f);
    scout->bones[3] = bone(LEG_LEFT, 0, MOTECH_JOINT_HINGE, -0.8f, 0.08f, 8.0f);
    scout->bones[4] = bone(LEG_RIGHT, 0, MOTECH_JOINT_BALL, -0.8f, 0.08f, 8.0f);
    scout->fighter.joints = scout->joints;
    scout->fighter.joint_count = JOINTS;
    scout->fighter.bind = scout->bind;
    scout->fighter.bones = scout->bones;
    scout->fighter.bone_count = BONES;
}

static const MoTechVec3 CORNERS[4] = {
    {-20.0f, 0.0f, -20.0f}, {-20.0f, 0.0f, 20.0f}, {20.0f, 0.0f, 20.0f}, {20.0f, 0.0f, -20.0f}};
static const uint32_t INDICES[6] = {0, 1, 2, 0, 2, 3};
static const uint16_t SURFACES[2] = {0, 0};
static const MoTechLevelMesh FLOOR = {CORNERS, INDICES, SURFACES, 4, 2};
/* Ground that rises by 0.4 along z. */
static const MoTechVec3 SLOPE_CORNERS[4] = {
    {-20.0f, -8.0f, -20.0f}, {-20.0f, 8.0f, 20.0f}, {20.0f, 8.0f, 20.0f}, {20.0f, -8.0f, -20.0f}};
static const MoTechLevelMesh SLOPE = {SLOPE_CORNERS, INDICES, SURFACES, 4, 2};
constexpr float SLOPE_RISE = 0.4f;
static const MoTechLevelMesh NOTHING = {nullptr, nullptr, nullptr, 0, 0};

/* A scout that stands in the bind pose and moves along x at a speed in metres in a second. */
static FighterDoll *drop(FighterDolls *dolls, const Scout *scout, const MoTechLevelMesh *ground,
                         float speed) {
    MoTechPose previous[JOINTS];
    for (int j = 0; j < JOINTS; j++) {
        previous[j] = scout->bind[j];
        previous[j].position.x -= speed * TICK;
    }
    const FighterFall fall = {&scout->fighter, previous, scout->bind, RATE, ground};
    FighterDoll *doll = nullptr;
    CHECK(FighterDoll_Start(dolls, &fall, &doll) == MOTECH_OK);
    return doll;
}

static void run(FighterDolls *dolls, int ticks) {
    for (int i = 0; i < ticks; i++) {
        CHECK(FighterDolls_Step(dolls, TICK) == MOTECH_OK);
    }
}

static float between(MoTechVec3 a, MoTechVec3 b) {
    return motech_vec3_length(motech_vec3_sub(a, b));
}

static bool same_places(const MoTechPose *a, const MoTechPose *b) {
    for (int j = 0; j < JOINTS; j++) {
        if (between(a[j].position, b[j].position) != 0.0f ||
            motech_quat_dot(a[j].rotation, b[j].rotation) < 0.999999f) {
            return false;
        }
    }
    return true;
}

/* The height of the lowest box corner over ground that rises along z. The boxes hold all the skin. */
static float lowest_corner(const Scout *scout, const MoTechPose joints[JOINTS], float rise) {
    float lowest = INFINITY;
    for (int i = 0; i < BONES; i++) {
        const Pack_DollBone *part = &scout->bones[i];
        const MoTechPose *joint = &joints[part->joint];
        for (unsigned c = 0; c < 8; c++) {
            const MoTechVec3 corner = motech_vec3((c & 1u) != 0 ? part->half.x : -part->half.x,
                                                  (c & 2u) != 0 ? part->half.y : -part->half.y,
                                                  (c & 4u) != 0 ? part->half.z : -part->half.z);
            const MoTechVec3 local = motech_vec3_add(
                part->box.position, motech_quat_rotate(part->box.rotation, corner));
            const MoTechVec3 at =
                motech_vec3_add(joint->position, motech_quat_rotate(joint->rotation, local));
            lowest = fminf(lowest, (at.y - at.z * rise) / sqrtf(1.0f + rise * rise));
        }
    }
    return lowest;
}

/* No limb goes through the ground at any time of a fall, on the flat and on a slope, and it ends on it. */
static void stays_over(const MoTechPhysicsApi *api, const Scout *scout, const MoTechLevelMesh *ground,
                       float rise, float speed) {
    FighterDolls *dolls = nullptr;
    CHECK(FighterDolls_Create(api, &dolls) == MOTECH_OK);
    FighterDoll *doll = drop(dolls, scout, ground, speed);
    MoTechQuat turns[JOINTS];
    for (int j = 0; j < JOINTS; j++) {
        turns[j] = motech_quat_identity();
    }
    /* the death clip folds both legs, which swings them fast */
    turns[LEG_LEFT] = motech_quat(sinf(0.6f), 0.0f, 0.0f, cosf(0.6f));
    turns[LEG_RIGHT] = motech_quat(sinf(-0.6f), 0.0f, 0.0f, cosf(0.6f));
    CHECK(FighterDoll_Drive(doll, turns, JOINTS, 1.0f) == MOTECH_OK);
    MoTechPose joints[JOINTS];
    float deepest = INFINITY;
    for (int t = 0; t < 180; t++) {
        if (t == 30) {
            CHECK(FighterDoll_Drive(doll, turns, JOINTS, 0.0f) == MOTECH_OK);
        }
        run(dolls, 1);
        CHECK(FighterDoll_Joints(doll, joints, JOINTS) == MOTECH_OK);
        if (t >= 6) { /* a tenth of a second to leave ground it started in */
            deepest = fminf(deepest, lowest_corner(scout, joints, rise));
        }
    }
    (void)printf("slope %.1f speed %.0f: deepest %.3f m, rests at %.3f m\n", (double)rise, (double)speed,
                 (double)deepest, (double)lowest_corner(scout, joints, rise));
    CHECK(deepest > -0.05f);
    CHECK(lowest_corner(scout, joints, rise) < 0.05f);
    FighterDolls_Destroy(dolls);
}

/* Three seconds of a fall: half a second driven, then limp. */
static void fall_to_rest(const MoTechPhysicsApi *api, const Scout *scout, MoTechPose out[JOINTS]) {
    FighterDolls *dolls = nullptr;
    CHECK(FighterDolls_Create(api, &dolls) == MOTECH_OK);
    FighterDoll *doll = drop(dolls, scout, &FLOOR, 2.0f);
    MoTechQuat turns[JOINTS];
    for (int j = 0; j < JOINTS; j++) {
        turns[j] = motech_quat_identity();
    }
    CHECK(FighterDoll_Drive(doll, turns, JOINTS, 1.0f) == MOTECH_OK);
    run(dolls, 30);
    CHECK(FighterDoll_Drive(doll, turns, JOINTS, 0.0f) == MOTECH_OK);
    run(dolls, 149);
    MoTechPose before[JOINTS];
    CHECK(FighterDoll_Joints(doll, before, JOINTS) == MOTECH_OK);
    run(dolls, 1);
    CHECK(FighterDoll_Joints(doll, out, JOINTS) == MOTECH_OK);
    for (int j = HIPS; j < JOINTS; j++) {
        CHECK(out[j].position.y > 0.0f);
        CHECK(between(out[j].position, before[j].position) / TICK < 0.1f);
    }
    const float lowest = lowest_corner(scout, out, 0.0f);
    CHECK(lowest > -0.03f && lowest < 0.03f);
    /* a joint without a bone rides on the bone above it, the root on the root bone */
    CHECK(fabsf(between(out[ROOT].position, out[HIPS].position) - 1.0f) < 0.001f);
    CHECK(fabsf(between(out[FOOT_LEFT].position, out[LEG_LEFT].position) - 0.8f) < 0.001f);
    FighterDolls_Destroy(dolls);
}

static void drive_to_a_pose(const MoTechPhysicsApi *api, const Scout *scout) {
    FighterDolls *dolls = nullptr;
    CHECK(FighterDolls_Create(api, &dolls) == MOTECH_OK);
    FighterDoll *doll = drop(dolls, scout, &NOTHING, 0.0f);
    MoTechQuat turns[JOINTS];
    for (int j = 0; j < JOINTS; j++) {
        turns[j] = motech_quat_identity();
    }
    turns[LEG_LEFT] = motech_quat(sinf(0.35f), 0.0f, 0.0f, cosf(0.35f));
    CHECK(FighterDoll_Drive(doll, turns, JOINTS, 1.0f) == MOTECH_OK);
    run(dolls, 60);
    MoTechPose joints[JOINTS];
    CHECK(FighterDoll_Joints(doll, joints, JOINTS) == MOTECH_OK);
    const MoTechVec3 leg =
        motech_quat_rotate(motech_quat_inverse(joints[HIPS].rotation),
                           motech_vec3_sub(joints[FOOT_LEFT].position, joints[LEG_LEFT].position));
    CHECK(between(leg, motech_vec3(0.0f, -0.8f * cosf(0.7f), -0.8f * sinf(0.7f))) < 0.15f);

    CHECK(FighterDoll_Drive(doll, turns, JOINTS, 2.0f) == MOTECH_ERR_INVALID);
    CHECK(FighterDoll_Drive(doll, turns, JOINTS - 1, 1.0f) == MOTECH_ERR_INVALID);
    CHECK(FighterDoll_Joints(doll, joints, JOINTS - 1) == MOTECH_ERR_INVALID);
    CHECK(FighterDolls_Step(dolls, -1.0f) == MOTECH_ERR_INVALID);
    FighterDolls_Destroy(dolls);
}

/* Each ragdoll meets its own ground alone, and there is room for eight. */
static void masks_and_room(const MoTechPhysicsApi *api, const Scout *scout) {
    FighterDolls *dolls = nullptr;
    CHECK(FighterDolls_Create(api, &dolls) == MOTECH_OK);
    FighterDoll *grounded = drop(dolls, scout, &FLOOR, 0.0f);
    FighterDoll *falling = drop(dolls, scout, &NOTHING, 0.0f);
    run(dolls, 60);
    MoTechPose above[JOINTS], below[JOINTS];
    CHECK(FighterDoll_Joints(grounded, above, JOINTS) == MOTECH_OK);
    CHECK(FighterDoll_Joints(falling, below, JOINTS) == MOTECH_OK);
    CHECK(above[HIPS].position.y > 0.0f);
    CHECK(below[HIPS].position.y < -1.0f);
    for (int i = 2; i < DOLLS; i++) {
        (void)drop(dolls, scout, &FLOOR, 0.0f);
    }
    const FighterFall fall = {&scout->fighter, scout->bind, scout->bind, RATE, &FLOOR};
    FighterDoll *ninth = nullptr;
    CHECK(FighterDoll_Start(dolls, &fall, &ninth) == MOTECH_ERR_FULL);
    FighterDoll_End(falling);
    CHECK(FighterDoll_Start(dolls, &fall, &ninth) == MOTECH_OK);
    FighterDolls_Destroy(dolls);
}

int main(void) {
    MoTechJolt *jolt = nullptr;
    CHECK(motech_jolt_create(&jolt) == MOTECH_OK);
    const MoTechPhysicsApi *api = motech_jolt_api(jolt);
    Scout scout;
    make_scout(&scout);
    MoTechPose first[JOINTS], second[JOINTS];
    fall_to_rest(api, &scout, first);
    fall_to_rest(api, &scout, second);
    CHECK(same_places(first, second));
    stays_over(api, &scout, &FLOOR, 0.0f, 0.0f);
    stays_over(api, &scout, &FLOOR, 0.0f, 6.0f);
    stays_over(api, &scout, &SLOPE, SLOPE_RISE, 0.0f);
    stays_over(api, &scout, &SLOPE, SLOPE_RISE, 6.0f);
    drive_to_a_pose(api, &scout);
    masks_and_room(api, &scout);
    motech_jolt_destroy(jolt);
    return 0;
}
