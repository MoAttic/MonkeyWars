/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_ragdoll_wall.c
 * @brief Whole bodies over the real physics that die beside a wall or a pillar while their death animation pulls the hips into
 * it, with the hips of a person, with broad ones and with those of a raptor, whose box also holds the tail. Each comes to lie on
 * the floor, and no part of it stays in the solid. While the clip plays, its trunk goes no deeper into it than where it died.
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
static constexpr MoTechTickRate RATE = {60, MOTECH_NS_PER_SECOND};
static constexpr float TWO_PI = 6.2831853f;
static constexpr float LEVEL_SIDE = 60.0f; /* metres from the middle to a side */
static constexpr float TALL = 12.0f;       /* metres of the solid over the floor, and as much under it */
static constexpr float PULLED = 0.25f;     /* seconds in which the clip carries the hips away */
static constexpr float IN_SOLID = 0.05f;   /* metres of a corner that count as in the solid */
static constexpr float LIES_BELOW = 0.6f;  /* metres over the floor of the hips of a body that lies */
enum { HELD_TICKS = 20, TRUNK = 2, DRIVEN_TICKS = 90, SETTLE_TICKS = 480, HEADINGS = 4, GAPS = 2, CORNERS = 20, INDICES = 30 };

/* A block that stands on the floor behind the figure. Its front lies across z. */
typedef struct Solid {
    const char *name;
    float half, deep; /* metres to a side and from the front to the back */
} Solid;
static const Solid SOLIDS[] = {{"wall", 40.0f, 10.0f}, {"pillar", 0.6f, 1.2f}};

/* What the hips of a body are like and how far its clip carries them back, as the packs of Turok 3 have it. */
typedef struct Kind {
    const char *name;
    float behind, half; /* metres that the middle of the hips box lies behind its joint, and half its length */
    float pull;
} Kind;
static const Kind KINDS[] = {{"person", 0.0f, 0.12f, 0.38f}, {"broad one", 0.35f, 0.45f, 0.38f}, {"raptor", 0.6f, 0.7f, 0.87f}};

static Solid s_solid;
static float s_front; /* z of the front */

/* The floor and the four sides of the solid, each seen from its open side alone. */
static bool ground_in(const float low[3], const float high[3], MoTechLevelMesh *out) {
    static MoTechVec3 corners[CORNERS];
    static uint32_t indices[INDICES];
    static const uint16_t surfaces[INDICES / 3] = {0};
    static const uint32_t faces[6] = {0, 1, 2, 0, 2, 3};
    (void)low, (void)high;
    const float h = s_solid.half, f = s_front, b = s_front - s_solid.deep, s = LEVEL_SIDE, t = TALL;
    const MoTechVec3 all[CORNERS] = {{-s, 0, -s}, {-s, 0, s}, {s, 0, s},  {s, 0, -s},   /* up */
                                     {-h, -t, f}, {h, -t, f}, {h, t, f},  {-h, t, f},   /* to +z */
                                     {h, -t, b},  {-h, -t, b}, {-h, t, b}, {h, t, b},   /* to -z */
                                     {h, -t, f},  {h, -t, b}, {h, t, b},  {h, t, f},    /* to +x */
                                     {-h, -t, b}, {-h, -t, f}, {-h, t, f}, {-h, t, b}}; /* to -x */
    memcpy(corners, all, sizeof corners);
    for (uint32_t i = 0; i < INDICES; ++i) {
        indices[i] = i / 6 * 4 + faces[i % 6];
    }
    *out = (MoTechLevelMesh){corners, indices, surfaces, CORNERS, INDICES / 3};
    return true;
}

/* How deep a place lies in the solid, 0 outside. */
static float depth_of(MoTechVec3 at) {
    const float aside = s_solid.half - fabsf(at.x);
    const float along = fminf(s_front - at.z, at.z - (s_front - s_solid.deep));
    return fmaxf(fminf(aside, along), 0.0f);
}

typedef struct Runner {
    MoTechSkeletonJoint joints[FIGURE_BONES];
    MoTechPose bind[FIGURE_BONES], stance[FIGURE_BONES];
    Pack_DollBone bones[FIGURE_BONES];
    char names[FIGURE_BONES][8];
    Pack_Fighter fighter;
} Runner;

/* The stride of the gib figure, turned to a heading, with the hips of a kind. */
static void make_runner(Runner *runner, const Kind *kind, float heading) {
    static const float masses[FIGURE_BONES] = {12, 25, 5, 2, 1, 2, 1, 8, 4, 8, 4};
    const MoTechQuat facing = {0.0f, sinf(0.5f * heading), 0.0f, cosf(0.5f * heading)};
    memset(runner, 0, sizeof *runner);
    for (uint32_t b = 0; b < FIGURE_BONES; ++b) {
        const MoTechVec3 along = motech_vec3_sub(FIGURE_TO[b], FIGURE_FROM[b]);
        const float length = motech_vec3_length(along), thick = FIGURE_THICK[b];
        const MoTechVec3 y = motech_vec3_normalize(along);
        const int wrote = snprintf(runner->names[b], sizeof runner->names[b], "b%u", b);
        Test_Check(wrote > 0 && (size_t)wrote < sizeof runner->names[b], "a bone has room for its name");
        runner->joints[b] = (MoTechSkeletonJoint){.name = runner->names[b], .parent = FIGURE_PARENTS[b]};
        const MoTechQuat turn = motech_quat_normalize(motech_quat(y.z, 0.0f, -y.x, 1.0f + y.y)); /* lays y along the bone */
        runner->bind[b] = (MoTechPose){motech_quat_rotate(facing, FIGURE_FROM[b]), motech_quat_normalize(motech_quat_mul(facing, turn))};
        const float behind = b == 0 ? kind->behind : 0.0f, half = b == 0 ? kind->half : thick;
        runner->bones[b] = (Pack_DollBone){.joint = b,
                                           .parent = FIGURE_PARENTS[b],
                                           .anatomy = FIGURE_ANATOMIES[b],
                                           .mass = masses[b],
                                           .strength = 1.0f,
                                           .end = {0.0f, length, 0.0f},
                                           .box = {{0.0f, 0.5f * length, -behind}, {0.0f, 0.0f, 0.0f, 1.0f}},
                                           .half = {thick, 0.5f * length, half}};
    }
    GibFigure_Stance(runner->bind, facing, runner->stance);
    runner->fighter = (Pack_Fighter){.joints = runner->joints,
                                     .joint_count = FIGURE_BONES,
                                     .bind = runner->bind,
                                     .stance = runner->stance,
                                     .bones = runner->bones,
                                     .bone_count = FIGURE_BONES};
}

/* How a body ends: its deepest corner in the solid, the height of its hips and whether it sleeps. behind is how far a corner in the
 * solid is behind its front. A tail may reach nearly through a pillar, so on its way out the nearest face is the back for a while.
 * pulled is how much farther behind the front than at its death the clip took the trunk. */
typedef struct End {
    float deepest, behind, hips, pulled;
    uint32_t bone;
    bool rests;
} End;

static End end_of(const Runner *runner, const FighterDoll *doll, uint32_t bones) {
    MoTechPose joints[FIGURE_BONES];
    End end = {.rests = FighterDoll_Rests(doll)};
    Test_Check(FighterDoll_Joints(doll, joints, FIGURE_BONES) == MOTECH_OK, "the joints of a body");
    for (uint32_t b = 0; b < bones; ++b) {
        const Pack_DollBone *bone = &runner->bones[b];
        for (unsigned c = 0; c < 8; ++c) {
            const MoTechVec3 corner = {(c & 1u) != 0 ? bone->half.x : -bone->half.x, (c & 2u) != 0 ? bone->half.y : -bone->half.y,
                                       (c & 4u) != 0 ? bone->half.z : -bone->half.z};
            const MoTechVec3 own = motech_quat_rotate(joints[b].rotation, motech_vec3_add(bone->box.position, corner));
            const MoTechVec3 at = motech_vec3_add(joints[b].position, own);
            const float depth = depth_of(at);
            end.behind = depth > 0.0f ? fmaxf(end.behind, s_front - at.z) : end.behind;
            if (depth > end.deepest) {
                end.deepest = depth;
                end.bone = b;
            }
        }
    }
    end.hips = joints[0].position.y;
    return end;
}

/* The clip: the figure as it stood, carried back by its pull and held there. */
static void clip_at(const Runner *runner, const Kind *kind, float heading, float seconds, MoTechPose out[FIGURE_BONES]) {
    const float gone = kind->pull * fminf(seconds / PULLED, 1.0f);
    const MoTechVec3 back = {-gone * sinf(heading), 0.0f, -gone * cosf(heading)};
    for (uint32_t b = 0; b < FIGURE_BONES; ++b) {
        out[b] = (MoTechPose){motech_vec3_add(runner->bind[b].position, back), runner->bind[b].rotation};
    }
}

static End dies(const MoTechPhysicsApi *api, const Runner *runner, const Kind *kind, float heading) {
    MoTechPose animation[FIGURE_BONES];
    FighterDolls *dolls = nullptr;
    FighterDoll *doll = nullptr;
    Test_Check(FighterDolls_Create(api, ground_in, &dolls) == MOTECH_OK, "a world");
    const FighterFall fall = {&runner->fighter, runner->bind, runner->bind, RATE, nullptr, &UNMARKED, 0};
    Test_Check(FighterDoll_Start(dolls, &fall, &doll) == MOTECH_OK, "a body");
    const float died = end_of(runner, doll, TRUNK).behind;
    float pulled = 0.0f;
    for (int t = 0; t < SETTLE_TICKS && !FighterDoll_Rests(doll); ++t) {
        clip_at(runner, kind, heading, (float)t * TICK, animation);
        if (t < DRIVEN_TICKS) {
            Test_Check(FighterDoll_Drive(doll, animation, motech_vec3(0.0f, 0.0f, 0.0f), FIGURE_BONES) == MOTECH_OK, "a drive");
        }
        Test_Check(FighterDolls_Step(dolls, TICK) == MOTECH_OK, "a step");
        if (t < HELD_TICKS) {
            pulled = fmaxf(pulled, end_of(runner, doll, TRUNK).behind - died);
        }
    }
    End end = end_of(runner, doll, FIGURE_BONES);
    end.pulled = pulled;
    FighterDolls_Destroy(dolls);
    return end;
}

int main(void) {
    static const float gaps[GAPS] = {0.3f, 0.55f}; /* metres from the feet to the front, as near as the game lets a fighter stand */
    static Runner runner;
    MoTechJolt *jolt = nullptr;
    Test_Check(motech_jolt_create(&jolt) == MOTECH_OK, "the physics plugin");
    const MoTechPhysicsApi *api = motech_jolt_api(jolt);
    int in_solid = 0, hangs = 0, sunk = 0, falls = 0;
    for (size_t s = 0; s < sizeof SOLIDS / sizeof SOLIDS[0]; ++s) {
        s_solid = SOLIDS[s];
        for (int i = 0; i < (int)(sizeof KINDS / sizeof KINDS[0]) * GAPS * HEADINGS; ++i) {
            const Kind *kind = &KINDS[i / (GAPS * HEADINGS)];
            const float gap = gaps[i / HEADINGS % GAPS], heading = TWO_PI * ((float)(i % HEADINGS) + 0.1f) / (float)HEADINGS;
            s_front = -gap;
            make_runner(&runner, kind, heading);
            const End end = dies(api, &runner, kind, heading);
            const bool stuck = end.deepest > IN_SOLID, hung = end.hips > LIES_BELOW, pulled = end.pulled > IN_SOLID;
            ++falls;
            in_solid += stuck;
            hangs += hung;
            sunk += pulled;
            if (stuck || hung || pulled) {
                (void)printf("a %s %.2f m before a %s at %.1f rad: bone %u lies %.2f m in it, the clip took the trunk %.2f m deeper, the hips are %.2f m up, %s\n", kind->name,
                             (double)gap, s_solid.name, (double)heading, end.bone, (double)end.deepest, (double)end.pulled, (double)end.hips,
                             end.rests ? "at rest" : "still moving");
            }
        }
    }
    motech_jolt_destroy(jolt);
    (void)printf("%d of %d bodies stay in the solid, %d hang over the floor, %d were pulled into it\n", in_solid, falls, hangs, sunk);
    Test_Check(sunk == 0, "no clip pulls a trunk deeper into a wall or a pillar");
    Test_Check(in_solid == 0, "no part of a body stays in a wall or a pillar");
    Test_Check(hangs == 0, "every body comes down to the floor");
    return 0;
}
