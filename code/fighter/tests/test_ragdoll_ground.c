/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ragdoll_ground.c
 * @brief Whole bodies over the real physics: a figure of 11 thin bones is thrown every way, on the flat and on a slope, and
 * no limb lies deeper in the floor than the physics lets it sink, nor stays under one it swung through or started in. The
 * arguments name the ground, where the feet start and whether the death animation drives the body, so each case is a test of
 * its own.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "fighter/fighter_doll.h"
#include "gib_figure.h"
#include "motech/status.h"
#include "motech_jolt.h"
#include "test_check.h"

static const MoTechDeathProfile UNMARKED = {nullptr, 0}; /* a game without any mark */

static constexpr float TICK = 1.0f / 60.0f;
static constexpr MoTechTickRate RATE = {30, MOTECH_NS_PER_SECOND};
static constexpr float SLOPE_RISE = 0.4f;
static constexpr float SHIN_DEEP = 0.45f;  /* metres, so a shin starts under the floor */
static constexpr float LEVEL_SIDE = 90.0f; /* metres from the middle to a side */
/* Metres of a box corner that count as in the floor. The engine lets bodies sink by 2 cm. */
static constexpr float IN_FLOOR = 0.025f;
static constexpr float OVER_FLOOR = 0.05f; /* metres a body at rest may float */
enum { SETTLE_TICKS = 1200, DRIVEN_TICKS = 62, WAYS = 8, SPEEDS = 4 };

static float s_rise; /* of the ground along z */

static bool ground_in(const float low[3], const float high[3], MoTechLevelMesh *out) {
    static MoTechVec3 corners[4]; /* they live until the next call */
    static const uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
    static const uint16_t surfaces[2] = {0};
    (void)low, (void)high;
    corners[0] = motech_vec3(-LEVEL_SIDE, -LEVEL_SIDE * s_rise, -LEVEL_SIDE);
    corners[1] = motech_vec3(-LEVEL_SIDE, LEVEL_SIDE * s_rise, LEVEL_SIDE);
    corners[2] = motech_vec3(LEVEL_SIDE, LEVEL_SIDE * s_rise, LEVEL_SIDE);
    corners[3] = motech_vec3(LEVEL_SIDE, -LEVEL_SIDE * s_rise, -LEVEL_SIDE);
    *out = (MoTechLevelMesh){corners, indices, surfaces, 4, 2};
    return true;
}

/* The stride of the gib figure as a fighter with a doll. */
typedef struct Runner {
    MoTechSkeletonJoint joints[FIGURE_BONES];
    MoTechPose bind[FIGURE_BONES];
    Pack_DollBone bones[FIGURE_BONES];
    char names[FIGURE_BONES][8];
    Pack_Fighter fighter;
} Runner;

static void make_runner(Runner *runner) {
    static const float masses[FIGURE_BONES] = {12, 25, 5, 2, 1, 2, 1, 8, 4, 8, 4};
    memset(runner, 0, sizeof *runner);
    for (uint32_t b = 0; b < FIGURE_BONES; ++b) {
        const float length = motech_vec3_length(motech_vec3_sub(FIGURE_TO[b], FIGURE_FROM[b]));
        const MoTechVec3 y = motech_vec3_normalize(motech_vec3_sub(FIGURE_TO[b], FIGURE_FROM[b]));
        const int wrote = snprintf(runner->names[b], sizeof runner->names[b], "b%u", b);
        Test_Check(wrote > 0 && (size_t)wrote < sizeof runner->names[b], "a bone has room for its name");
        runner->joints[b] = (MoTechSkeletonJoint){.name = runner->names[b], .parent = FIGURE_PARENTS[b]};
        /* the shortest turn that lays y along the bone */
        const MoTechQuat turn = y.y < -0.9999f ? motech_quat(1.0f, 0.0f, 0.0f, 0.0f)
                                               : motech_quat_normalize(motech_quat(y.z, 0.0f, -y.x, 1.0f + y.y));
        runner->bind[b] = (MoTechPose){FIGURE_FROM[b], turn};
        runner->bones[b] = (Pack_DollBone){.joint = b,
                                           .parent = FIGURE_PARENTS[b],
                                           .kind = MOTECH_JOINT_BALL,
                                           .mass = masses[b],
                                           .swing = 0.9f,
                                           .twist_min = -0.6f,
                                           .twist_max = 0.6f,
                                           .strength = 1.0f,
                                           .end = {0.0f, length, 0.0f},
                                           .box = {{0.0f, 0.5f * length, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}},
                                           .half = {FIGURE_THICK[b], 0.5f * length, FIGURE_THICK[b]},
                                           .hinge = {1.0f, 0.0f, 0.0f}};
    }
    runner->fighter = (Pack_Fighter){.joints = runner->joints,
                                     .joint_count = FIGURE_BONES,
                                     .bind = runner->bind,
                                     .bones = runner->bones,
                                     .bone_count = FIGURE_BONES};
}

typedef struct Throw {
    float rise, sunk; /* of the ground along z, and metres the figure starts in it */
    float heading, speed;
    MoTechVec3 push;
    bool driven; /* its animation still holds it for a second */
} Throw;

/* How the bones lie: the lowest corner of any over the ground, and the lowest of the one that lies the highest. */
typedef struct Lie {
    float lowest;
    uint32_t in_floor; /* bones with a corner in it */
    uint32_t through;  /* bones with their middle under it */
    bool rests;
} Lie;

static float over_ground(MoTechVec3 at) {
    return (at.y - at.z * s_rise) / sqrtf(1.0f + s_rise * s_rise);
}

static Lie lie_of(const Runner *runner, const FighterDoll *doll) {
    MoTechPose joints[FIGURE_BONES];
    Lie lie = {.lowest = INFINITY, .rests = FighterDoll_Rests(doll)};
    Test_Check(FighterDoll_Joints(doll, joints, FIGURE_BONES) == MOTECH_OK, "the joints of a body");
    for (uint32_t b = 0; b < FIGURE_BONES; ++b) {
        const Pack_DollBone *bone = &runner->bones[b];
        float low = INFINITY, middle = 0.0f;
        for (unsigned c = 0; c < 8; ++c) {
            const MoTechVec3 corner = {(c & 1u) != 0 ? bone->half.x : -bone->half.x,
                                       (c & 2u) != 0 ? bone->half.y : -bone->half.y,
                                       (c & 4u) != 0 ? bone->half.z : -bone->half.z};
            const MoTechVec3 own = motech_quat_rotate(joints[b].rotation, motech_vec3_add(bone->box.position, corner));
            const float over = over_ground(motech_vec3_add(joints[b].position, own));
            low = fminf(low, over);
            middle += over / 8.0f;
        }
        lie.lowest = fminf(lie.lowest, low);
        lie.in_floor += low < -IN_FLOOR;
        lie.through += middle < 0.0f;
    }
    return lie;
}

static Lie thrown(const MoTechPhysicsApi *api, const Runner *runner, const Throw *how) {
    const MoTechQuat facing = {0.0f, sinf(0.5f * how->heading), 0.0f, cosf(0.5f * how->heading)};
    MoTechPose stands[FIGURE_BONES], animation[FIGURE_BONES];
    for (uint32_t b = 0; b < FIGURE_BONES; ++b) {
        animation[b] = (MoTechPose){motech_quat_rotate(facing, runner->bind[b].position),
                                    motech_quat_normalize(motech_quat_mul(facing, runner->bind[b].rotation))};
        stands[b] = animation[b];
        stands[b].position.y -= how->sunk;
    }
    s_rise = how->rise;
    FighterDolls *dolls = nullptr;
    FighterDoll *doll = nullptr;
    Test_Check(FighterDolls_Create(api, ground_in, &dolls) == MOTECH_OK, "a world");
    const FighterFall fall = {&runner->fighter, stands, stands, RATE, nullptr, &UNMARKED, 0, false};
    Test_Check(FighterDoll_Start(dolls, &fall, &doll) == MOTECH_OK, "a body");
    const MoTechVec3 struck = {0.0f, 1.5f, 0.1f};
    Test_Check(FighterDoll_Push(doll, how->push, &struck) == MOTECH_OK, "a push");
    for (int t = 0; t < SETTLE_TICKS && !FighterDoll_Rests(doll); ++t) {
        if (how->driven && t < DRIVEN_TICKS && t % 2 == 0) {
            Test_Check(FighterDoll_Drive(doll, animation, motech_vec3(0.0f, -how->sunk, 0.0f), FIGURE_BONES) == MOTECH_OK, "a drive");
        }
        Test_Check(FighterDolls_Step(dolls, TICK) == MOTECH_OK, "a step");
    }
    const Lie lie = lie_of(runner, doll);
    FighterDolls_Destroy(dolls);
    return lie;
}

/* Every heading and speed over one ground. Prints the worst before it refuses any. */
static void check_throws(const MoTechPhysicsApi *api, const Runner *runner, float rise, float sunk, bool driven) {
    static const float speeds[SPEEDS] = {0.5f, 3.0f, 8.0f, 16.0f};
    Lie worst = {.lowest = INFINITY, .rests = true};
    float highest = -INFINITY;
    uint32_t sunken = 0;
    for (int s = 0; s < SPEEDS; ++s) {
        for (int w = 0; w < WAYS; ++w) {
            const float way = (float)w * 6.2831853f / (float)WAYS;
            const Throw how = {.rise = rise,
                               .sunk = sunk,
                               .heading = 0.7f * (float)w + 0.3f * (float)s,
                               .push = {speeds[s] * cosf(way), 0.35f * speeds[s], speeds[s] * sinf(way)},
                               .driven = driven};
            const Lie lie = thrown(api, runner, &how);
            worst.lowest = fminf(worst.lowest, lie.lowest);
            highest = fmaxf(highest, lie.lowest);
            worst.in_floor += lie.in_floor;
            worst.through += lie.through;
            worst.rests = worst.rests && lie.rests;
            sunken += lie.in_floor != 0;
        }
    }
    (void)printf("rise %.1f, started %.2f m in it, %s: lowest corner %.1f to %.1f mm, %u of %d bodies in the floor, %u limbs in "
                 "it, %u through it, %s\n",
                 (double)rise, (double)sunk, driven ? "driven" : "limp", (double)worst.lowest * 1000,
                 (double)highest * 1000, sunken, SPEEDS * WAYS, worst.in_floor, worst.through,
                 worst.rests ? "all rest" : "some still move");
    Test_Check(worst.through == 0, "no limb lies under the floor");
    Test_Check(worst.in_floor == 0, "no limb lies in the floor");
    Test_Check(highest < OVER_FLOOR, "and no body floats");
}

int main(int argc, char **argv) {
    Test_Check(argc == 4, "usage: flat|slope over|under limp|driven");
    const bool slope = strcmp(argv[1], "slope") == 0, under = strcmp(argv[2], "under") == 0;
    const bool driven = strcmp(argv[3], "driven") == 0;
    Test_Check(slope || strcmp(argv[1], "flat") == 0, "a known ground");
    Test_Check(under || strcmp(argv[2], "over") == 0, "a known start");
    Test_Check(driven || strcmp(argv[3], "limp") == 0, "a known way to fall");
    static Runner runner;
    make_runner(&runner);
    MoTechJolt *jolt = nullptr;
    Test_Check(motech_jolt_create(&jolt) == MOTECH_OK, "the physics plugin");
    const MoTechPhysicsApi *api = motech_jolt_api(jolt);
    check_throws(api, &runner, slope ? SLOPE_RISE : 0.0f, under ? SHIN_DEEP : 0.0f, driven);
    motech_jolt_destroy(jolt);
    return 0;
}
