/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ragdoll_ceiling.c
 * @brief Whole bodies thrown up in a low corridor over the real physics. A blow lifts a fighter until its head and arms reach
 * the ceiling, with and without the floor of another room over that. No body hangs there, whatever its size.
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

static constexpr float FRAME = 1.0f / 30.0f;
static constexpr MoTechTickRate RATE = {30, MOTECH_NS_PER_SECOND};
static constexpr float LENGTH = 60.0f, SIDE = 1.6f; /* metres from the middle of the corridor to its ends and its walls */
static constexpr float SLAB = 0.15f;                /* metres between the ceiling and the floor of the room over it */
static constexpr float HANGS_OVER = 0.05f;          /* metres of air under the lowest limb of a body that hangs */
static constexpr float TWO_PI = 6.2831853f;
enum { FALL_FRAMES = 90, CORNERS = 20, INDICES = 54, FALLS = 24 };

static float s_ceiling; /* metres over the floor */
static bool s_upstairs;
static bool s_twins; /* each face has one the other way round in the same place, as a double sided part has */

/* The floor, the ceiling, both walls and the floor upstairs, each seen from its open side alone. */
static bool corridor(const float low[3], const float high[3], MoTechLevelMesh *out) {
    static MoTechVec3 corners[CORNERS];
    static uint32_t indices[INDICES];
    static const uint16_t surfaces[INDICES / 3] = {0};
    static const uint32_t faces[6] = {0, 1, 2, 0, 2, 3};
    (void)low, (void)high;
    const float c = s_ceiling, u = s_ceiling + SLAB;
    const MoTechVec3 all[CORNERS] = {
        {-SIDE, 0, -LENGTH}, {-SIDE, 0, LENGTH}, {SIDE, 0, LENGTH},   {SIDE, 0, -LENGTH}, /* up */
        {-SIDE, c, -LENGTH}, {SIDE, c, -LENGTH}, {SIDE, c, LENGTH},   {-SIDE, c, LENGTH}, /* down */
        {SIDE, 0, -LENGTH},  {SIDE, 0, LENGTH},  {SIDE, c, LENGTH},   {SIDE, c, -LENGTH}, /* to -x */
        {-SIDE, 0, LENGTH},  {-SIDE, 0, -LENGTH}, {-SIDE, c, -LENGTH}, {-SIDE, c, LENGTH}, /* to +x */
        {-SIDE, u, -LENGTH}, {-SIDE, u, LENGTH}, {SIDE, u, LENGTH},   {SIDE, u, -LENGTH}}; /* up */
    memcpy(corners, all, sizeof corners);
    const uint32_t sides = s_upstairs ? 5 : 4;
    uint32_t used = 0;
    for (uint32_t i = 0; i < sides * 6; ++i) {
        indices[used++] = i / 6 * 4 + faces[i % 6];
    }
    for (uint32_t i = 0; s_twins && i < 4 * 6; ++i) {
        indices[used++] = i / 6 * 4 + faces[5 - i % 6];
    }
    *out = (MoTechLevelMesh){corners, indices, surfaces, sides * 4, used / 3};
    return true;
}

typedef struct Runner {
    MoTechSkeletonJoint joints[FIGURE_BONES];
    MoTechPose bind[FIGURE_BONES];
    Pack_DollBone bones[FIGURE_BONES];
    char names[FIGURE_BONES][8];
    Pack_Fighter fighter;
} Runner;

/* The stride of the gib figure at a size, turned to a heading. Its joints bend as those of a base character do. */
static void make_runner(Runner *runner, float size, float heading, float askew) {
    static const float masses[FIGURE_BONES] = {12, 25, 5, 2, 1, 2, 1, 8, 4, 8, 4};
    const MoTechQuat facing = {0.0f, sinf(0.5f * heading), 0.0f, cosf(0.5f * heading)};
    memset(runner, 0, sizeof *runner);
    for (uint32_t b = 0; b < FIGURE_BONES; ++b) {
        const MoTechVec3 along = motech_vec3_sub(FIGURE_TO[b], FIGURE_FROM[b]);
        const float length = size * motech_vec3_length(along), thick = size * FIGURE_THICK[b];
        const MoTechVec3 y = motech_vec3_normalize(along);
        const int wrote = snprintf(runner->names[b], sizeof runner->names[b], "b%u", b);
        Test_Check(wrote > 0 && (size_t)wrote < sizeof runner->names[b], "a bone has room for its name");
        runner->joints[b] = (MoTechSkeletonJoint){.name = runner->names[b], .parent = FIGURE_PARENTS[b]};
        const MoTechQuat turn = motech_quat_normalize(motech_quat(y.z, 0.0f, -y.x, 1.0f + y.y)); /* lays y along the bone */
        runner->bind[b] = (MoTechPose){motech_vec3_scale(motech_quat_rotate(facing, FIGURE_FROM[b]), size),
                                       motech_quat_normalize(motech_quat_mul(facing, turn))};
        /* the skin of a claw or a spike lies beside its joint */
        const float beside = b == 0 ? 0.0f : askew * size * (b % 2 == 0 ? 1.0f : -1.0f);
        runner->bones[b] = (Pack_DollBone){.joint = b,
                                           .parent = FIGURE_PARENTS[b],
                                           .kind = MOTECH_JOINT_BALL,
                                           .mass = masses[b] * size * size * size,
                                           .swing = 1.0f,
                                           .twist_min = -0.5f,
                                           .twist_max = 0.5f,
                                           .strength = 1.0f,
                                           .end = {0.0f, length, 0.0f},
                                           .box = {{beside, 0.5f * length, 0.5f * beside}, {0.0f, 0.0f, 0.0f, 1.0f}},
                                           .half = {thick, 0.5f * length, thick},
                                           .hinge = {1.0f, 0.0f, 0.0f}};
    }
    runner->fighter = (Pack_Fighter){.joints = runner->joints,
                                     .joint_count = FIGURE_BONES,
                                     .bind = runner->bind,
                                     .bones = runner->bones,
                                     .bone_count = FIGURE_BONES};
}

/* How far the lowest corner of any limb is over the floor three seconds after a blow. */
static float gap_after(const MoTechPhysicsApi *api, const Runner *runner, MoTechVec3 push) {
    FighterDolls *dolls = nullptr;
    FighterDoll *doll = nullptr;
    Test_Check(FighterDolls_Create(api, corridor, &dolls) == MOTECH_OK, "a world");
    const FighterFall fall = {&runner->fighter, runner->bind, runner->bind, RATE, nullptr, &UNMARKED, 0, false};
    Test_Check(FighterDoll_Start(dolls, &fall, &doll) == MOTECH_OK, "a body");
    Test_Check(FighterDoll_Push(doll, push, nullptr) == MOTECH_OK, "a blow");
    for (int f = 0; f < FALL_FRAMES; ++f) {
        Test_Check(FighterDoll_Drive(doll, runner->bind, motech_vec3(0.0f, 0.0f, 0.0f), FIGURE_BONES) == MOTECH_OK, "a drive");
        Test_Check(FighterDolls_Step(dolls, FRAME) == MOTECH_OK, "a step");
    }
    MoTechPose joints[FIGURE_BONES];
    Test_Check(FighterDoll_Joints(doll, joints, FIGURE_BONES) == MOTECH_OK, "the joints");
    float lowest = INFINITY;
    for (uint32_t b = 0; b < FIGURE_BONES; ++b) {
        const Pack_DollBone *bone = &runner->bones[b];
        const MoTechVec3 up = motech_quat_rotate(motech_quat_inverse(joints[b].rotation), motech_vec3(0.0f, 1.0f, 0.0f));
        const float reach = fabsf(up.x) * bone->half.x + fabsf(up.y) * bone->half.y + fabsf(up.z) * bone->half.z;
        const float middle = joints[b].position.y + motech_quat_rotate(joints[b].rotation, bone->box.position).y;
        lowest = fminf(lowest, middle - reach);
    }
    FighterDolls_Destroy(dolls);
    return lowest;
}

int main(void) {
    static const float sizes[] = {1.0f, 1.35f}, rooms[] = {0.15f, 0.5f, 1.0f}, lifts[] = {2.5f, 5.0f, 9.0f};
    static Runner runner;
    MoTechJolt *jolt = nullptr;
    Test_Check(motech_jolt_create(&jolt) == MOTECH_OK, "the physics plugin");
    const MoTechPhysicsApi *api = motech_jolt_api(jolt);
    int hangs = 0, falls = 0;
    for (int i = 0; i < FALLS; ++i) {
        const float askew = 0.1f * (float)(i % 5 % 3);
        const float size = sizes[i % 2], lift = lifts[i % 3], way = TWO_PI * 0.382f * (float)i;
        const float top = FIGURE_TO[2].y * size;
        s_twins = i / 2 % 2 != 0;
        s_ceiling = top + rooms[i / 4 % 3];
        make_runner(&runner, size, 0.7f * (float)i, askew);
        const float gap = gap_after(api, &runner, motech_vec3(3.0f * cosf(way), lift, 3.0f * sinf(way)));
        falls++;
        if (!(gap < HANGS_OVER)) {
            hangs++;
            (void)printf("askew %.1f size %.2f, ceiling %.2f m%s, lifted at %.1f m/s to %.1f rad: %.2f m of air under it\n", (double)askew, (double)size,
                         (double)s_ceiling, s_twins ? " double sided" : "", (double)lift, (double)way, (double)gap);
        }
    }
    motech_jolt_destroy(jolt);
    (void)printf("%d of %d bodies hang three seconds after the blow\n", hangs, falls);
    Test_Check(hangs == 0, "no body hangs under a ceiling");
    return 0;
}
