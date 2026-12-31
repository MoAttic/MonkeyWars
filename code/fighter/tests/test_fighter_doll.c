/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_fighter_doll.c
 * @brief The ragdolls over the real Jolt table: a fall to rest on a floor, equal runs, the hold of the
 * death animation and the handoff out of it, the drive to a pose, a body that folds, pushes, shots and blasts, a wall, a pile and the refusals. The character is made in code.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "doll_reach.h"
#include "fighter/doll_touch.h"
#include "fighter/fighter_doll.h"
#include "motech/ragdoll_anatomy.h"
#include "motech/status.h"
#include "motech_jolt.h"

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            (void)fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                        \
            exit(1);                                                                               \
        }                                                                                          \
    } while (0)

enum { JOINTS = 8, BONES = 5 };
enum { REST_TICKS = 600 };
enum { ROOT, HIPS, CHEST, HEAD, LEG_LEFT, LEG_RIGHT, FOOT_LEFT, FOOT_RIGHT };
constexpr float TICK = 1.0f / 60.0f;
constexpr float FRAME = 1.0f / 30.0f; /* a built frame, two ticks */
constexpr MoTechTickRate RATE = {30, MOTECH_NS_PER_SECOND};
enum { CLIP_USUAL, CLIP_AT_ONCE, CLIP_LATE }; /* the first has no mark */
static const MoTechDeathMark TEST_MARKS[] = {{CLIP_AT_ONCE, 0.0}, {CLIP_LATE, 0.8}};
static const MoTechDeathProfile MARKS = {TEST_MARKS, 2};
static const MoTechDeathProfile UNMARKED = {nullptr, 0};

static const char *const NAMES[JOINTS] = {"root",  "hips",  "chest",  "head",
                                          "leg_l", "leg_r", "foot_l", "foot_r"};
static const int32_t PARENTS[JOINTS] = {-1, ROOT, HIPS, CHEST, HIPS, HIPS, LEG_LEFT, LEG_RIGHT};
static const MoTechVec3 PLACES[JOINTS] = {
    {0.0f, 0.0f, 0.0f},   {0.0f, 1.0f, 0.0f},    {0.0f, 1.3f, 0.0f},   {0.0f, 1.6f, 0.0f},
    {0.15f, 0.95f, 0.0f}, {-0.15f, 0.95f, 0.0f}, {0.15f, 0.15f, 0.0f}, {-0.15f, 0.15f, 0.0f}};

typedef struct Scout {
    MoTechSkeletonJoint joints[JOINTS];
    MoTechPose bind[JOINTS], stance[JOINTS];
    Pack_DollBone bones[BONES];
    Pack_Fighter fighter;
} Scout;

static Pack_DollBone bone(uint32_t joint, int32_t parent, uint32_t anatomy, float end, float thick,
                          float mass) {
    return (Pack_DollBone){.joint = joint,
                           .parent = parent,
                           .anatomy = anatomy,
                           .mass = mass,
                           .strength = 1.0f,
                           .end = {0.0f, end, 0.0f},
                           .box = {{0.0f, end / 2.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}},
                           .half = {thick, fabsf(end) / 2.0f, thick}};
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
        scout->bind[j] = scout->stance[j] = (MoTechPose){PLACES[j], motech_quat_identity()};
    }
    scout->bones[0] = bone(HIPS, -1, 0, 0.3f, 0.12f, 10.0f);
    scout->bones[1] = bone(CHEST, 0, MOTECH_ANATOMY_SPINE, 0.3f, 0.12f, 20.0f);
    scout->bones[2] = bone(HEAD, 1, MOTECH_ANATOMY_NECK, 0.2f, 0.09f, 5.0f);
    scout->bones[3] = bone(LEG_LEFT, 0, MOTECH_ANATOMY_HIP, -0.93f, 0.08f, 8.0f);
    scout->bones[4] = bone(LEG_RIGHT, 0, MOTECH_ANATOMY_HIP, -0.93f, 0.08f, 8.0f);
    scout->fighter.joints = scout->joints;
    scout->fighter.joint_count = JOINTS;
    scout->fighter.bind = scout->bind;
    scout->fighter.stance = scout->stance;
    scout->fighter.bones = scout->bones;
    scout->fighter.bone_count = BONES;
}

static const MoTechVec3 CORNERS[4] = {
    {-60.0f, 0.0f, -60.0f}, {-60.0f, 0.0f, 60.0f}, {60.0f, 0.0f, 60.0f}, {60.0f, 0.0f, -60.0f}};
static const uint32_t INDICES[6] = {0, 1, 2, 0, 2, 3};
static const uint16_t SURFACES[2] = {0, 0};
static const MoTechLevelMesh FLOOR = {CORNERS, INDICES, SURFACES, 4, 2};
/* Ground that rises by 0.4 along z. */
static const MoTechVec3 SLOPE_CORNERS[4] = {
    {-20.0f, -8.0f, -20.0f}, {-20.0f, 8.0f, 20.0f}, {20.0f, 8.0f, 20.0f}, {20.0f, -8.0f, -20.0f}};
static const MoTechLevelMesh SLOPE = {SLOPE_CORNERS, INDICES, SURFACES, 4, 2};
constexpr float SLOPE_RISE = 0.4f;
/* The floor and a wall across x that faces back. */
constexpr float WALL = 4.0f;
static const MoTechVec3 ROOM_CORNERS[8] = {
    {-60.0f, 0.0f, -60.0f}, {-60.0f, 0.0f, 60.0f}, {60.0f, 0.0f, 60.0f}, {60.0f, 0.0f, -60.0f},
    {WALL, -1.0f, -60.0f},  {WALL, -1.0f, 60.0f},  {WALL, 30.0f, 60.0f}, {WALL, 30.0f, -60.0f}};
static const uint32_t ROOM_INDICES[12] = {0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7};
static const uint16_t ROOM_SURFACES[4] = {0, 0, 0, 0};
static const MoTechLevelMesh ROOM = {ROOM_CORNERS, ROOM_INDICES, ROOM_SURFACES, 8, 4};

static const MoTechLevelMesh *s_level; /* null when nothing lies below */

/* The game gives the triangles of a box. These levels are a few large ones that reach through every box. */
static bool level_in(const float low[3], const float high[3], MoTechLevelMesh *out) {
    CHECK(low[0] < high[0] && low[1] < high[1] && low[2] < high[2]);
    if (s_level == nullptr) {
        return false;
    }
    *out = *s_level;
    return true;
}

static FighterDolls *make_world(const MoTechPhysicsApi *api, const MoTechLevelMesh *level) {
    FighterDolls *dolls = nullptr;
    s_level = level;
    CHECK(FighterDolls_Create(api, level_in, &dolls) == MOTECH_OK);
    return dolls;
}

/* A scout that stands in the bind pose at a place and moves along x at a speed in metres in a second. */
static FighterDoll *drop_at(FighterDolls *dolls, const Scout *scout, MoTechVec3 place, float speed) {
    MoTechPose previous[JOINTS], current[JOINTS];
    for (int j = 0; j < JOINTS; j++) {
        current[j] = scout->bind[j];
        current[j].position = motech_vec3_add(current[j].position, place);
        previous[j] = current[j];
        previous[j].position.x -= speed * FRAME;
    }
    const FighterFall fall = {&scout->fighter, previous, current, RATE, nullptr, &UNMARKED, 0};
    FighterDoll *doll = nullptr;
    CHECK(FighterDoll_Start(dolls, &fall, &doll) == MOTECH_OK);
    return doll;
}

static FighterDoll *drop(FighterDolls *dolls, const Scout *scout, float speed, float height) {
    return drop_at(dolls, scout, motech_vec3(0.0f, height, 0.0f), speed);
}

/* One frame of an animation that turns each joint in the space of its parent, moved from where the scout stands. */
static void animate(const MoTechQuat turns[JOINTS], MoTechVec3 moved, MoTechPose out[JOINTS]) {
    for (int j = 0; j < JOINTS; j++) {
        const int32_t parent = PARENTS[j];
        if (parent < 0) {
            out[j] = (MoTechPose){motech_vec3_add(PLACES[j], moved), turns[j]};
            continue;
        }
        const MoTechVec3 way = motech_vec3_sub(PLACES[j], PLACES[parent]);
        out[j].position = motech_vec3_add(out[parent].position, motech_quat_rotate(out[parent].rotation, way));
        out[j].rotation = motech_quat_mul(out[parent].rotation, turns[j]);
    }
}

static const MoTechVec3 FEET = {0.0f, 0.0f, 0.0f};

static int drive(FighterDoll *doll, const MoTechQuat turns[JOINTS]) {
    MoTechPose animation[JOINTS];
    animate(turns, motech_vec3(0.0f, 0.0f, 0.0f), animation);
    return FighterDoll_Drive(doll, animation, FEET, JOINTS);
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
    FighterDolls *dolls = make_world(api, ground);
    FighterDoll *doll = drop(dolls, scout, speed, 0.0f);
    MoTechQuat turns[JOINTS];
    for (int j = 0; j < JOINTS; j++) {
        turns[j] = motech_quat_identity();
    }
    /* the death clip folds both legs, which swings them fast */
    turns[LEG_LEFT] = motech_quat(sinf(0.6f), 0.0f, 0.0f, cosf(0.6f));
    turns[LEG_RIGHT] = motech_quat(sinf(-0.6f), 0.0f, 0.0f, cosf(0.6f));
    MoTechPose joints[JOINTS];
    float deepest = INFINITY;
    for (int t = 0; t < 180; t++) {
        CHECK(t % 2 != 0 || drive(doll, turns) == MOTECH_OK);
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

/* A fall to rest: a second of it driven, then limp until it sleeps. */
static void fall_to_rest(const MoTechPhysicsApi *api, const Scout *scout, MoTechPose out[JOINTS]) {
    FighterDolls *dolls = make_world(api, &FLOOR);
    FighterDoll *doll = drop(dolls, scout, 2.0f, 0.0f);
    MoTechQuat turns[JOINTS];
    for (int j = 0; j < JOINTS; j++) {
        turns[j] = motech_quat_identity();
    }
    for (int t = 0; t < 31; t++) {
        CHECK(drive(doll, turns) == MOTECH_OK);
        run(dolls, 2);
    }
    CHECK(FighterDoll_Limp(doll));
    int ticks = 0;
    for (; ticks < REST_TICKS && !FighterDoll_Rests(doll); ticks++) {
        run(dolls, 1);
    }
    CHECK(FighterDoll_Joints(doll, out, JOINTS) == MOTECH_OK);
    const float lowest = lowest_corner(scout, out, 0.0f);
    (void)printf("a fall: it sleeps %.1f s after it went limp, %.1f mm over the floor\n", (double)((float)ticks * TICK),
                 (double)(lowest * 1000.0f));
    CHECK(FighterDoll_Rests(doll));
    for (int j = HIPS; j < JOINTS; j++) {
        CHECK(out[j].position.y > 0.0f);
    }
    CHECK(lowest > -0.03f && lowest < 0.03f);
    /* a joint without a bone rides on the bone above it, the root on the root bone */
    CHECK(fabsf(between(out[ROOT].position, out[HIPS].position) - 1.0f) < 0.001f);
    CHECK(fabsf(between(out[FOOT_LEFT].position, out[LEG_LEFT].position) - 0.8f) < 0.001f);
    FighterDolls_Destroy(dolls);
}

static MoTechVec3 middle(const FighterDoll *doll);
enum { FRAMES = 60, HOLD_FRAMES = 12, BLEND_FRAMES = 30 };

static void drive_to_a_pose(const MoTechPhysicsApi *api, const Scout *scout) {
    FighterDolls *dolls = make_world(api, nullptr);
    FighterDoll *doll = drop(dolls, scout, 0.0f, 0.0f);
    MoTechQuat turns[JOINTS];
    for (int j = 0; j < JOINTS; j++) {
        turns[j] = motech_quat_identity();
    }
    turns[LEG_LEFT] = motech_quat(sinf(-0.35f), 0.0f, 0.0f, cosf(0.35f));
    for (int t = 0; t < HOLD_FRAMES; t++) {
        CHECK(drive(doll, turns) == MOTECH_OK);
        run(dolls, 2);
    }
    MoTechPose joints[JOINTS];
    CHECK(FighterDoll_Joints(doll, joints, JOINTS) == MOTECH_OK);
    const MoTechVec3 leg =
        motech_quat_rotate(motech_quat_inverse(joints[HIPS].rotation),
                           motech_vec3_sub(joints[FOOT_LEFT].position, joints[LEG_LEFT].position));
    CHECK(between(leg, motech_vec3(0.0f, -0.8f * cosf(0.7f), 0.8f * sinf(0.7f))) < 0.15f);

    CHECK(fabsf(middle(doll).y - 1.15f) < 0.001f); /* it plays on where nothing lies below */
    for (int t = 0; t < HOLD_FRAMES; t++) {
        CHECK(drive(doll, turns) == MOTECH_OK);
        run(dolls, 2);
    }
    CHECK(middle(doll).y < 0.7f); /* and falls once it is let go */
    CHECK(FighterDoll_Drive(doll, joints, FEET, JOINTS - 1) == MOTECH_ERR_INVALID);
    CHECK(FighterDoll_Drive(doll, nullptr, FEET, JOINTS) == MOTECH_ERR_INVALID);
    CHECK(FighterDolls_Near(dolls, motech_vec3(0.0f, 0.0f, 0.0f), 100.0f) == MOTECH_ERR_INVALID);
    CHECK(FighterDoll_Joints(doll, joints, JOINTS - 1) == MOTECH_ERR_INVALID);
    CHECK(FighterDolls_Step(dolls, -1.0f) == MOTECH_ERR_INVALID);
    FighterDolls_Destroy(dolls);
}

static MoTechVec3 middle(const FighterDoll *doll) {
    MoTechVec3 at;
    CHECK(FighterDoll_Middle(doll, &at) == MOTECH_OK);
    return at;
}

/* What a body did in a fall with an animation of its own: the root in every built frame. */
constexpr float ON_FLOOR = 0.02f; /* metres */
typedef struct Track {
    MoTechPose root[FRAMES];
    MoTechPose hips[FRAMES]; /* the hips of the animation */
    float lowest[FRAMES];    /* the lowest corner of the body over the floor */
} Track;

/* An animation that sinks, leans about x and moves along x at steady speeds, over a second. */
typedef struct Death {
    float sink, lean, stride; /* metres, radians and metres in a second */
    MoTechVec3 push;
    const MoTechVec3 *struck;
    uint32_t clip; /* of MARKS, which says how long the animation holds the body */
} Death;

static void play(const MoTechPhysicsApi *api, const Scout *scout, const Death *death, Track *out) {
    FighterDolls *dolls = make_world(api, &FLOOR);
    MoTechPose joints[JOINTS];
    memcpy(joints, scout->bind, sizeof(joints));
    const FighterFall fall = {&scout->fighter, joints, joints, RATE, death->struck, &MARKS, death->clip};
    FighterDoll *doll = nullptr;
    CHECK(FighterDoll_Start(dolls, &fall, &doll) == MOTECH_OK);
    CHECK(FighterDoll_Push(doll, death->push, nullptr) == MOTECH_OK);
    MoTechQuat turns[JOINTS];
    for (int j = 0; j < JOINTS; j++) {
        turns[j] = motech_quat_identity();
    }
    for (int t = 0; t < FRAMES; t++) {
        const float at = fminf((float)t * FRAME, 1.0f);
        turns[HIPS] = motech_quat(sinf(0.5f * death->lean * at), 0.0f, 0.0f, cosf(0.5f * death->lean * at));
        MoTechPose animation[JOINTS];
        animate(turns, motech_vec3(death->stride * at, -death->sink * at, 0.0f), animation);
        CHECK(FighterDoll_Drive(doll, animation, FEET, JOINTS) == MOTECH_OK);
        run(dolls, 2);
        CHECK(FighterDoll_Joints(doll, joints, JOINTS) == MOTECH_OK);
        out->root[t] = joints[HIPS];
        out->hips[t] = animation[HIPS];
        out->lowest[t] = lowest_corner(scout, joints, 0.0f);
    }
    FighterDolls_Destroy(dolls);
}

/* The largest change of the speed of the root between two frames of the handoff. Once the hold is over, a frame on the
 * floor does not count: there the floor stops the body and not the handoff. */
static float roughest(const Track *track) {
    float most = 0.0f;
    for (int t = 2; t < BLEND_FRAMES; t++) {
        if (t >= HOLD_FRAMES && fminf(track->lowest[t], track->lowest[t - 1]) < ON_FLOOR) {
            continue;
        }
        const MoTechVec3 now = motech_vec3_sub(track->root[t].position, track->root[t - 1].position);
        const MoTechVec3 last = motech_vec3_sub(track->root[t - 1].position, track->root[t - 2].position);
        most = fmaxf(most, between(now, last) / FRAME);
    }
    return most;
}

static float apart(MoTechQuat a, MoTechQuat b) {
    return 2.0f * acosf(fminf(fabsf(motech_quat_dot(a, b)), 1.0f));
}

/* The death animation reads first: the body stands up in it through the hold. Then it falls, and no frame jerks. */
static void plays_then_lets_go(const MoTechPhysicsApi *api, const Scout *scout) {
    static Track track;
    const Death leans = {.lean = 0.5f, .clip = CLIP_USUAL}; /* a doll that stands dead straight could stay on its feet */
    play(api, scout, &leans, &track);
    for (int t = 0; t < HOLD_FRAMES; t++) {
        CHECK(fabsf(track.root[t].position.y - 1.0f) < 0.03f);
    }
    (void)printf("held to %.3f m, a second later at %.3f m, roughest frame %.2f m/s\n",
                 (double)track.root[HOLD_FRAMES - 1].position.y, (double)track.root[HOLD_FRAMES + 30].position.y,
                 (double)roughest(&track));
    CHECK(track.root[FRAMES - 1].position.y < 0.6f);
    CHECK(roughest(&track) < 0.8f); /* a free fall alone gains 0.33 in a frame */

    /* it follows an animation that sinks, leans and steps aside */
    const Death falls = {.sink = 0.15f, .lean = 1.0f, .stride = 0.8f, .clip = CLIP_USUAL};
    play(api, scout, &falls, &track);
    const int last = HOLD_FRAMES - 1;
    (void)printf("follows: %.3f m under, %.2f rad behind, %.2f m of %.2f m aside, roughest frame %.2f m/s\n",
                 (double)(track.hips[last].position.y - track.root[last].position.y),
                 (double)apart(track.root[last].rotation, track.hips[last].rotation), (double)track.root[last].position.x,
                 (double)track.hips[last].position.x, (double)roughest(&track));
    CHECK(between(track.root[last].position, track.hips[last].position) < 0.001f);
    CHECK(apart(track.root[last].rotation, track.hips[last].rotation) < 0.01f);
    CHECK(roughest(&track) < 0.8f);
    CHECK(track.root[FRAMES - 1].position.y < 0.6f);
}

/* A death that leaps: the feet rise and go along x while the body turns over and folds a leg far past the reach of its joint. */
static void leap(int frame, float speed, MoTechPose animation[JOINTS], MoTechVec3 *feet) {
    const float at = (float)frame * FRAME;
    MoTechQuat turns[JOINTS];
    for (int j = 0; j < JOINTS; j++) {
        turns[j] = motech_quat_identity();
    }
    turns[HIPS] = motech_quat(sinf(2.0f * at), 0.0f, 0.0f, cosf(2.0f * at));
    turns[LEG_RIGHT] = motech_quat(0.0f, 0.0f, sinf(1.2f * at), cosf(1.2f * at));
    animate(turns, motech_vec3(0.0f, 0.0f, 0.0f), animation);
    *feet = motech_vec3(speed * at, 5.0f * at - 0.5f * 9.81f * at * at, 0.0f);
}

/* How far the farthest joint of a body is from its place in the animation. */
static float astray(const FighterDoll *doll, const MoTechPose animation[JOINTS], MoTechVec3 feet) {
    MoTechPose joints[JOINTS];
    CHECK(FighterDoll_Joints(doll, joints, JOINTS) == MOTECH_OK);
    float most = 0.0f;
    for (int j = 0; j < JOINTS; j++) {
        most = fmaxf(most, between(joints[j].position, motech_vec3_add(animation[j].position, feet)));
    }
    return most;
}

/* The body plays a leap to its release, through the air and past the limits of its joints. There it flies on with the speed
 * it had, and no bone comes off its joint. A wall in the way lets go of it sooner, and it stays before that. */
static void follows_through_the_air(const MoTechPhysicsApi *api, const Scout *scout) {
    enum { MARK = 24 };
    const MoTechDeathMark mark = {1, (double)MARK * (double)FRAME};
    const MoTechDeathProfile marks = {&mark, 1};
    FighterDolls *dolls = make_world(api, &FLOOR);
    MoTechPose animation[JOINTS], joints[JOINTS];
    MoTechVec3 feet, last = {0}, before = {0};
    leap(0, 2.0f, animation, &feet);
    const FighterFall fall = {&scout->fighter, animation, animation, RATE, nullptr, &marks, 1};
    FighterDoll *doll = nullptr;
    CHECK(FighterDoll_Start(dolls, &fall, &doll) == MOTECH_OK);
    float worst = 0.0f, loose = 0.0f;
    for (int t = 0; t < 90; t++) {
        leap(t < 30 ? t : 30, 2.0f, animation, &feet);
        CHECK(FighterDoll_Drive(doll, animation, feet, JOINTS) == MOTECH_OK);
        run(dolls, 2);
        if (t < MARK) {
            worst = fmaxf(worst, astray(doll, animation, feet));
            before = last;
            last = middle(doll);
        } else if (t == MARK) {
            const MoTechVec3 led = motech_vec3_sub(last, before), flew = motech_vec3_sub(middle(doll), last);
            (void)printf("a leap: %.4f m astray, and from %.2f to %.2f m/s along and %.2f to %.2f m/s up as it is let go\n",
                         (double)worst, (double)(led.x / FRAME), (double)(flew.x / FRAME), (double)(led.y / FRAME),
                         (double)(flew.y / FRAME));
            CHECK(between(led, flew) / FRAME < 0.8f);
        }
        CHECK(FighterDoll_Joints(doll, joints, JOINTS) == MOTECH_OK);
        loose = fmaxf(loose, fabsf(between(joints[HEAD].position, joints[CHEST].position) - between(PLACES[HEAD], PLACES[CHEST])));
        loose = fmaxf(loose, fabsf(between(joints[LEG_RIGHT].position, joints[HIPS].position) - between(PLACES[LEG_RIGHT], PLACES[HIPS])));
    }
    (void)printf("a leap: its joints come off by %.3f m at most, and it lies at %.2f m\n", (double)loose, (double)middle(doll).y);
    CHECK(worst < 0.0001f && loose < 0.03f && middle(doll).y < 0.5f);
    FighterDolls_Destroy(dolls);

    dolls = make_world(api, &ROOM);
    CHECK(FighterDoll_Start(dolls, &fall, &doll) == MOTECH_OK);
    float farthest = 0.0f;
    for (int t = 0; t < 90; t++) {
        leap(t < 30 ? t : 30, 8.0f, animation, &feet);
        CHECK(FighterDoll_Drive(doll, animation, feet, JOINTS) == MOTECH_OK);
        run(dolls, 2);
        farthest = fmaxf(farthest, middle(doll).x);
    }
    (void)printf("a leap at a wall %.1f m away: the hips get to %.2f m\n", (double)WALL, (double)farthest);
    CHECK(farthest > 2.0f && farthest < WALL);
    FighterDolls_Destroy(dolls);
}

/* The frame in which the hips of a standing body first are 10 cm lower, with a release. */
static int sinks_at(const MoTechPhysicsApi *api, const Scout *scout, uint32_t clip) {
    static Track track;
    const Death leans = {.lean = 0.5f, .clip = clip};
    play(api, scout, &leans, &track);
    int t = 0;
    while (t < FRAMES && track.root[t].position.y > 0.9f) {
        t++;
    }
    return t;
}

/* The release of a fall says when its animation lets go. A body let go while it still stands upright takes a while to
 * topple, so the falls lie closer together than the releases. Marks that MoTech refuses start no fall. */
static void lets_go_at_its_mark(const MoTechPhysicsApi *api, const Scout *scout) {
    const int at_once = sinks_at(api, scout, CLIP_AT_ONCE);
    const int usual = sinks_at(api, scout, CLIP_USUAL);
    const int late = sinks_at(api, scout, CLIP_LATE);
    (void)printf("the hips sink in frame %d, %d and %d with a release of 0, 0.4 and 0.8 seconds\n", at_once, usual, late);
    CHECK(at_once + 3 <= usual && usual + 3 <= late && late < FRAMES);
    FighterDolls *dolls = make_world(api, &FLOOR);
    static const MoTechDeathMark refused[] = {{1, -0.1}, {1, MOTECH_PHYSICS_SECONDS_MOST * 2.0}, {1, (double)NAN}};
    for (size_t i = 0; i < sizeof(refused) / sizeof(refused[0]); i++) {
        const MoTechDeathProfile marks = {&refused[i], 1};
        const FighterFall fall = {&scout->fighter, scout->bind, scout->bind, RATE, nullptr, &marks, 1};
        FighterDoll *doll = nullptr;
        CHECK(FighterDoll_Start(dolls, &fall, &doll) == MOTECH_ERR_INVALID && doll == nullptr);
    }
    const FighterFall none = {&scout->fighter, scout->bind, scout->bind, RATE, nullptr, nullptr, 0};
    FighterDoll *doll = nullptr;
    CHECK(FighterDoll_Start(dolls, &none, &doll) == MOTECH_ERR_INVALID && doll == nullptr);
    FighterDolls_Destroy(dolls);
}

/* A hit on the root weakens no limb, a shove slides the body on its feet, and a throw carries it off at once. */
static void takes_the_blow(const MoTechPhysicsApi *api, const Scout *scout) {
    static Track track;
    const MoTechVec3 hips = {0.0f, 1.15f, 0.0f};
    const Death gut = {.struck = &hips, .clip = CLIP_USUAL};
    play(api, scout, &gut, &track);
    CHECK(track.root[HOLD_FRAMES - 1].position.y > 0.97f);

    const Death shove = {.push = {3.0f, 0.1f, 0.0f}, .clip = CLIP_USUAL};
    play(api, scout, &shove, &track);
    const float first = track.root[1].position.x - track.root[0].position.x;
    const float later = track.root[HOLD_FRAMES - 1].position.x - track.root[HOLD_FRAMES - 2].position.x;
    CHECK(first > 0.05f && later < 0.7f * first && later > -0.01f); /* it loses its speed and never turns back */
    CHECK(fabsf(track.root[HOLD_FRAMES - 1].position.y - 1.0f) < 0.05f);

    const Death thrown = {.push = {10.0f, 5.0f, 0.0f}, .clip = CLIP_USUAL};
    play(api, scout, &thrown, &track);
    (void)printf("a shove slides off at %.2f m/s, a throw flies %.2f m while the animation holds\n",
                 (double)(first / FRAME), (double)track.root[HOLD_FRAMES - 1].position.x);
    CHECK(track.root[HOLD_FRAMES - 1].position.x > 2.5f && track.root[HOLD_FRAMES - 1].position.y > 1.5f);
}

/* A killed fighter whose animation holds one pose for the whole blend, leaning by an angle about x and pushed by nothing.
 * Nobody balances a dead body, so it is down six seconds later and rests there. */
static void never_stays_up(const MoTechPhysicsApi *api, const Scout *scout) {
    static const float leans[] = {0.0f, 0.001f, -0.01f, 0.03f};
    float highest = 0.0f;
    bool rests = true;
    for (size_t i = 0; i < sizeof(leans) / sizeof(leans[0]); i++) {
        FighterDolls *dolls = make_world(api, &FLOOR);
        MoTechQuat turns[JOINTS];
        for (int j = 0; j < JOINTS; j++) {
            turns[j] = motech_quat_identity();
        }
        turns[ROOT] = motech_quat(sinf(0.5f * leans[i]), 0.0f, 0.0f, cosf(0.5f * leans[i]));
        MoTechPose stands[JOINTS];
        animate(turns, motech_vec3(0.0f, 0.0f, 0.0f), stands);
        const FighterFall fall = {&scout->fighter, stands, stands, RATE, nullptr, &UNMARKED, 0};
        FighterDoll *doll = nullptr;
        CHECK(FighterDoll_Start(dolls, &fall, &doll) == MOTECH_OK);
        for (int t = 0; t < 180; t++) {
            CHECK(FighterDoll_Drive(doll, stands, FEET, JOINTS) == MOTECH_OK);
            run(dolls, 2);
        }
        (void)printf("killed at a lean of %.3f rad: the hips lie at %.3f m, %s\n", (double)leans[i],
                     (double)middle(doll).y, FighterDoll_Rests(doll) ? "at rest" : "moving");
        highest = fmaxf(highest, middle(doll).y);
        rests = rests && FighterDoll_Rests(doll);
        FighterDolls_Destroy(dolls);
    }
    CHECK(highest < 0.6f && rests);
}

/* An animation that draws both legs up leaves the hips in the air with nothing under them. The body hangs there no longer
 * than its release, and is on the floor soon after. */
static void never_hangs(const MoTechPhysicsApi *api, const Scout *scout) {
    enum { DOWN_FRAMES = 2 * HOLD_FRAMES };
    MoTechPose joints[JOINTS];
    FighterDolls *dolls = make_world(api, &FLOOR);
    MoTechQuat turns[JOINTS];
    for (int j = 0; j < JOINTS; j++) {
        turns[j] = motech_quat_identity();
    }
    turns[LEG_LEFT] = motech_quat(sinf(-0.45f), 0.0f, 0.0f, cosf(0.45f));
    turns[LEG_RIGHT] = motech_quat(sinf(-0.35f), 0.0f, 0.0f, cosf(0.35f));
    MoTechPose jumps[JOINTS];
    animate(turns, motech_vec3(0.0f, 0.0f, 0.0f), jumps);
    const FighterFall fall = {&scout->fighter, jumps, jumps, RATE, nullptr, &UNMARKED, 0};
    FighterDoll *doll = nullptr;
    CHECK(FighterDoll_Start(dolls, &fall, &doll) == MOTECH_OK);
    CHECK(FighterDoll_Joints(doll, joints, JOINTS) == MOTECH_OK);
    const float hung = lowest_corner(scout, joints, 0.0f);
    for (int t = 0; t < DOWN_FRAMES; t++) {
        CHECK(FighterDoll_Drive(doll, jumps, FEET, JOINTS) == MOTECH_OK);
        run(dolls, 2);
    }
    CHECK(FighterDoll_Joints(doll, joints, JOINTS) == MOTECH_OK);
    const float over = lowest_corner(scout, joints, 0.0f);
    (void)printf("legs drawn up: it starts %.3f m over the floor, and %d frames later it is %.3f m over it\n", (double)hung,
                 DOWN_FRAMES, (double)over);
    CHECK(hung > 0.15f && over < ON_FLOOR);
    FighterDolls_Destroy(dolls);
}

/* A shove from behind while the animation stands. Once the weight is back nothing keeps the hips upright, so the body topples
 * as it sinks. It lies while a drive still runs or just after it. */
static void topples(const MoTechPhysicsApi *api, const Scout *scout) {
    enum { FREED_FRAMES = 21, LIES_FRAMES = 45 };
    static Track track;
    const Death shove = {.lean = 0.25f, .push = {0.0f, 0.1f, 2.0f}};
    play(api, scout, &shove, &track);
    const float held = motech_quat_rotate(track.root[HOLD_FRAMES - 1].rotation, motech_vec3(0.0f, 1.0f, 0.0f)).y;
    const float free = motech_quat_rotate(track.root[FREED_FRAMES + 9].rotation, motech_vec3(0.0f, 1.0f, 0.0f)).y;
    (void)printf("topples: the hips stand at %.2f through the hold and at %.2f as the drive ends, and lie at %.3f m after %.1f s\n",
                 (double)held, (double)free, (double)track.root[LIES_FRAMES].position.y, (double)LIES_FRAMES / 30.0);
    CHECK(held > 0.95f && free < 0.95f);
    CHECK(track.root[LIES_FRAMES].position.y < 0.4f);
}

/* The joint of a limb dips under the floor while the limb itself lies over it. That limb is not through the floor, so nothing
 * pulls it down into it. */
static void keeps_what_lies_over(const MoTechPhysicsApi *api, const Scout *scout) {
    Scout low = *scout;
    low.fighter.joints = low.joints;
    low.fighter.bind = low.bind;
    low.fighter.stance = low.stance;
    low.fighter.bones = low.bones;
    low.bones[3].anatomy = MOTECH_ANATOMY_SPINE; /* no leg stands over its hip */
    low.bind[LEG_LEFT].position.y = -0.1f;
    low.stance[LEG_LEFT].position.y = -0.1f;
    low.bones[3].box.position.y = 0.6f;
    low.bones[3].half.y = 0.2f;
    FighterDolls *dolls = make_world(api, &FLOOR);
    FighterDoll *doll = drop(dolls, &low, 0.0f, 0.0f);
    MoTechPose joints[JOINTS];
    run(dolls, 2);
    CHECK(FighterDoll_Joints(doll, joints, JOINTS) == MOTECH_OK);
    (void)printf("a joint under the floor: its limb went from 0.50 m to %.2f m in a frame\n",
                 (double)(joints[LEG_LEFT].position.y + 0.6f));
    CHECK(joints[LEG_LEFT].position.y > -0.15f);
    FighterDolls_Destroy(dolls);
}

/* A push throws the whole fighter along it, a hard one much farther, and the level lies there too. A wall stops it. */
static void push_and_wall(const MoTechPhysicsApi *api, const Scout *scout) {
    float way[2];
    for (int i = 0; i < 2; i++) {
        FighterDolls *dolls = make_world(api, &FLOOR);
        FighterDoll *doll = drop(dolls, scout, 0.0f, 0.0f);
        const MoTechVec3 velocity = i == 0 ? motech_vec3(5.0f, 2.0f, 0.0f) : motech_vec3(18.0f, 8.0f, 0.0f);
        const MoTechVec3 chest = {0.0f, 1.4f, 0.0f};
        CHECK(FighterDoll_Push(doll, velocity, &chest) == MOTECH_OK);
        run(dolls, 240);
        way[i] = middle(doll).x;
        CHECK(fabsf(middle(doll).z) < 0.25f * way[i] && middle(doll).y > 0.0f);
        FighterDolls_Destroy(dolls);
    }
    (void)printf("a push of 5 m/s: %.1f m, of 18 m/s: %.1f m\n", (double)way[0], (double)way[1]);
    CHECK(way[0] > 0.5f && way[1] > 3.0f * way[0] && way[1] > 12.0f);

    FighterDolls *dolls = make_world(api, &ROOM);
    FighterDoll *doll = drop(dolls, scout, 0.0f, 0.0f);
    CHECK(FighterDoll_Push(doll, motech_vec3(18.0f, 8.0f, 0.0f), nullptr) == MOTECH_OK);
    int through = 0; /* the first tick with the hips past the wall */
    for (int t = 1; t <= 240; t++) {
        run(dolls, 1);
        through = through == 0 && middle(doll).x >= WALL ? t : through;
    }
    (void)printf("a push at a wall %.1f m away: the hips end at %.2f m, %.2f m high, past it from tick %d\n", (double)WALL,
                 (double)middle(doll).x, (double)middle(doll).y, through);
    CHECK(middle(doll).x > 1.0f && middle(doll).x < WALL && through == 0);
    FighterDolls_Destroy(dolls);
}

/* A second fighter lands on the first and not in it. */
static void pile(const MoTechPhysicsApi *api, const Scout *scout) {
    FighterDolls *dolls = make_world(api, &FLOOR);
    FighterDoll *first = drop(dolls, scout, 2.0f, 0.0f);
    run(dolls, 300);
    CHECK(FighterDoll_Rests(first) && FighterDoll_Limp(first) == false); /* nobody drove it */
    const MoTechVec3 lies = middle(first);
    CHECK(lies.y < 0.4f);
    FighterDoll *second = drop_at(dolls, scout, motech_vec3(lies.x, lies.y + 0.6f, lies.z), 0.0f);
    bool woke = false, touched = false;
    for (int t = 0; t < 360; t++) {
        run(dolls, 1);
        woke = woke || !FighterDoll_Rests(first);
        touched = touched || motech_vec3_length(motech_vec3_sub(middle(first), lies)) > 0.01f;
    }
    CHECK(woke && touched);
    MoTechPose joints[JOINTS];
    CHECK(FighterDoll_Joints(second, joints, JOINTS) == MOTECH_OK);
    CHECK(lowest_corner(scout, joints, 0.0f) > -0.05f);
    FighterDolls_Destroy(dolls);
}

/* A scout that starts flat on its back with its head along z, its hips at a place. */
static FighterDoll *drop_flat(FighterDolls *dolls, const Scout *scout, MoTechVec3 place) {
    constexpr float EIGHTH = 0.78539816f; /* half of a quarter turn */
    const MoTechQuat turn = motech_quat(sinf(EIGHTH), 0.0f, 0.0f, cosf(EIGHTH));
    MoTechPose flat[JOINTS];
    for (int j = 0; j < JOINTS; j++) {
        const MoTechVec3 way = motech_vec3_sub(scout->bind[j].position, PLACES[HIPS]);
        flat[j] = (MoTechPose){motech_vec3_add(place, motech_quat_rotate(turn, way)), turn};
    }
    const FighterFall fall = {&scout->fighter, flat, flat, RATE, nullptr, &UNMARKED, 0};
    FighterDoll *doll = nullptr;
    CHECK(FighterDoll_Start(dolls, &fall, &doll) == MOTECH_OK);
    return doll;
}

/* A body that lies on another falls once that one is taken away. One that comes to lie on its own limb is higher than a
 * flat one, so a body hangs when it sinks on as another beside it goes, which wakes it. */
static void falls_off_the_pile(const MoTechPhysicsApi *api, const Scout *scout) {
    enum { PILES = 8, SETTLE = 600 };
    int lay = 0, hang = 0;
    float highest = 0.0f;
    for (int i = 0; i < PILES; i++) {
        FighterDolls *dolls = make_world(api, &FLOOR);
        FighterDoll *under = drop(dolls, scout, 2.0f, 0.0f);
        run(dolls, 300);
        const MoTechVec3 lies = middle(under);
        const float aside = 0.05f * ((float)i - 0.5f * (float)PILES);
        FighterDoll *over = drop_flat(dolls, scout, motech_vec3(lies.x + aside, lies.y + 0.35f, lies.z));
        for (int t = 0; t < SETTLE && !(t > 60 && FighterDoll_Rests(over)); t++) {
            run(dolls, 1);
        }
        MoTechPose joints[JOINTS];
        const float held = middle(over).y;
        FighterDoll_End(under);
        int settles = 0; /* one that lands on its own stiff leg takes a while to topple off it */
        for (; settles < SETTLE && !(settles > 60 && FighterDoll_Rests(over)); settles++) {
            run(dolls, 1);
        }
        const float lands = middle(over).y;
        (void)printf("pile %d: held at %.3f m, lands at %.3f m after %.1f s\n", i, (double)held, (double)lands,
                     (double)((float)settles * TICK));
        FighterDoll_End(drop_at(dolls, scout, motech_vec3(lies.x + 4.0f, 0.0f, lies.z), 0.0f));
        CHECK(!FighterDoll_Rests(over));
        run(dolls, 60);
        CHECK(FighterDoll_Joints(over, joints, JOINTS) == MOTECH_OK);
        CHECK(fabsf(lowest_corner(scout, joints, 0.0f)) < 0.03f);
        lay += held > lands + 0.02f;
        hang += lands > middle(over).y + 0.02f;
        highest = fmaxf(highest, lands);
        FighterDolls_Destroy(dolls);
    }
    (void)printf("piles: %d of %d bodies sank as the one under them went, %d hang and the highest lies at %.3f m\n", lay, PILES, hang,
                 (double)highest);
    /* The legs of the scout have no knee. So one in eight may come to rest propped on its own leg, on the floor and with its hips
     * less than half a leg high, and sink on once it is woken. */
    CHECK(lay > 0 && hang <= 1 && highest < 0.45f);
}

/* A shot stops at the body, moves it and wakes it. A blast throws it up and away. */
static void shot_and_blast(const MoTechPhysicsApi *api, const Scout *scout) {
    FighterDolls *dolls = make_world(api, &FLOOR);
    FighterDoll *doll = drop(dolls, scout, 2.0f, 0.0f); /* one that stands still could stay on its feet */
    run(dolls, 300);
    CHECK(FighterDoll_Rests(doll) && middle(doll).y < 0.4f);
    const MoTechVec3 at = middle(doll);
    const FighterShot over = {{at.x - 5.0f, at.y + 3.0f, at.z}, {at.x + 5.0f, at.y + 3.0f, at.z}, 5.0f};
    const FighterShot into = {{at.x, at.y + 3.0f, at.z}, {at.x, at.y - 0.5f, at.z}, 5.0f};
    const FighterShot still = {at, at, 5.0f};
    FighterStruck struck = {0};
    CHECK(FighterDolls_Shoot(dolls, &over, &struck) == 0 && FighterDolls_Shoot(dolls, &still, &struck) == 0);
    CHECK(FighterDoll_Rests(doll));
    CHECK(FighterDolls_Shoot(dolls, &into, &struck) == 1 && struck.doll == doll);
    CHECK(struck.place.y > 0.0f && struck.place.y < at.y + 0.5f && !FighterDoll_Rests(doll));

    const MoTechBlast blast = {{at.x - 1.0f, 0.0f, at.z}, {0.0f, 1.0f, 0.0f}, 5.0f, 12.0f, 0.6f, 20.0f};
    CHECK(FighterDoll_Blast(doll, &blast) == MOTECH_OK);
    float highest = 0.0f;
    for (int t = 0; t < 180; t++) {
        run(dolls, 1);
        highest = fmaxf(highest, middle(doll).y);
    }
    (void)printf("a blast: %.1f m up, %.1f m away\n", (double)highest, (double)(middle(doll).x - at.x));
    CHECK(highest > 0.8f && middle(doll).x - at.x > 1.5f);
    FighterDolls_Destroy(dolls);
}

/* The struck limb goes limp first, the rest follows, and then a drive does nothing. */
static void blend_ends(const MoTechPhysicsApi *api, const Scout *scout) {
    FighterDolls *dolls = make_world(api, &FLOOR);
    FighterDoll *doll = drop(dolls, scout, 0.0f, 0.0f);
    MoTechQuat turns[JOINTS];
    for (int j = 0; j < JOINTS; j++) {
        turns[j] = motech_quat_identity();
    }
    int calls = 0;
    while (!FighterDoll_Limp(doll)) {
        CHECK(drive(doll, turns) == MOTECH_OK && ++calls < 100);
    }
    CHECK(calls > 15 && drive(doll, turns) == MOTECH_OK);
    FighterDolls_Destroy(dolls);
}

/* The boxes of a scout as they lie. */
static void boxes_of(const Scout *scout, const MoTechPose joints[JOINTS], DollBox out[BONES]) {
    for (int i = 0; i < BONES; i++) {
        const Pack_DollBone *part = &scout->bones[i];
        const MoTechPose *joint = &joints[part->joint];
        const MoTechVec3 way = motech_quat_rotate(joint->rotation, part->box.position);
        out[i] = (DollBox){{motech_vec3_add(joint->position, way), motech_quat_mul(joint->rotation, part->box.rotation)},
                           part->half,
                           part->parent};
    }
}

/* How deep the worst two bones are in each other, of those that share no joint and began apart. */
static float worst_sunk(const Scout *scout, const MoTechPose joints[JOINTS]) {
    DollBox began[BONES], lies[BONES];
    boxes_of(scout, scout->bind, began);
    boxes_of(scout, joints, lies);
    float worst = 0.0f;
    for (int i = 1; i < BONES; i++) {
        for (int k = 0; k < i; k++) {
            if (lies[i].parent != k && DollTouch_Depth(&began[i], &began[k]) == 0.0f) {
                worst = fmaxf(worst, DollTouch_Depth(&lies[i], &lies[k]));
            }
        }
    }
    return worst;
}

/* Every bone keeps its length and a turn that neither skews nor scales, and no joint bends past the reach of a body. */
static void keeps_its_shape(const Scout *scout, const MoTechPose joints[JOINTS]) {
    for (int i = 1; i < BONES; i++) {
        const Pack_DollBone *part = &scout->bones[i];
        const uint32_t joint = part->joint, above = scout->bones[part->parent].joint;
        const float length = between(joints[joint].position, joints[above].position);
        CHECK(fabsf(length - between(PLACES[joint], PLACES[above])) < 0.02f);
        CHECK(fabsf(motech_quat_dot(joints[joint].rotation, joints[joint].rotation) - 1.0f) < 0.001f);
        CHECK(DollReach_Past(&scout->fighter, (uint32_t)i, joints) < 0.12f);
    }
}

/* A death that closes the body like a knife. Returns how deep the bones were in each other at the worst since a second after. */
static float fold(const MoTechPhysicsApi *api, const Scout *scout) {
    constexpr float HALF_BEND = 1.1f; /* half the turn of the chest and of the legs */
    FighterDolls *dolls = make_world(api, &FLOOR);
    MoTechPose joints[JOINTS];
    memcpy(joints, scout->bind, sizeof(joints));
    const FighterFall fall = {&scout->fighter, joints, joints, RATE, nullptr, &MARKS, CLIP_AT_ONCE};
    FighterDoll *doll = nullptr;
    CHECK(FighterDoll_Start(dolls, &fall, &doll) == MOTECH_OK);
    MoTechQuat turns[JOINTS];
    for (int j = 0; j < JOINTS; j++) {
        turns[j] = motech_quat_identity();
    }
    turns[CHEST] = motech_quat(sinf(HALF_BEND), 0.0f, 0.0f, cosf(HALF_BEND));
    turns[LEG_LEFT] = turns[LEG_RIGHT] = motech_quat(sinf(-HALF_BEND), 0.0f, 0.0f, cosf(HALF_BEND));
    float worst = 0.0f;
    for (int t = 0; t < REST_TICKS && !FighterDoll_Rests(doll); t++) {
        CHECK(t % 2 != 0 || drive(doll, turns) == MOTECH_OK);
        run(dolls, 1);
        CHECK(FighterDoll_Joints(doll, joints, JOINTS) == MOTECH_OK);
        keeps_its_shape(scout, joints);
        if (t >= 60) {
            worst = fmaxf(worst, worst_sunk(scout, joints));
        }
    }
    CHECK(FighterDoll_Rests(doll));
    FighterDolls_Destroy(dolls);
    return worst;
}

static int no_contacts(MoTechPhysicsWorld *world, MoTechRagdollId doll, const uint64_t *touches, size_t count) {
    CHECK(world != nullptr && doll != 0 && touches != nullptr && count == BONES);
    return MOTECH_OK;
}

/* A body that folds comes to lie on its own limbs. It does not sink into them, as it did when no bone stopped another. */
static void folds_and_keeps_its_shape(const MoTechPhysicsApi *api, const Scout *scout) {
    MoTechPhysicsApi open = *api;
    open.ragdoll_contacts = no_contacts;
    const float sunk = fold(&open, scout), kept = fold(api, scout);
    (void)printf("a fold: bones are %.3f m in each other, %.3f m when none stops another\n", (double)kept, (double)sunk);
    CHECK(kept < 0.01f);
    CHECK(sunk > 0.04f);
}

/* The world has room for a whole match of bodies, refuses one more and takes one again once another left. */
static void room(const MoTechPhysicsApi *api, const Scout *scout) {
    FighterDolls *dolls = make_world(api, &FLOOR);
    FighterDoll *last = nullptr;
    for (int i = 0; i < FIGHTER_DOLLS_MOST; i++) {
        const int column = i % 16, row = i / 16;
        last = drop_at(dolls, scout, motech_vec3((float)column * 2.0f - 16.0f, 0.0f, (float)row * 2.0f - 8.0f), 0.0f);
    }
    run(dolls, 4);
    CHECK(middle(last).y > 0.5f);
    const FighterFall fall = {&scout->fighter, scout->bind, scout->bind, RATE, nullptr, &UNMARKED, 0};
    FighterDoll *more = nullptr;
    CHECK(FighterDoll_Start(dolls, &fall, &more) == MOTECH_ERR_FULL);
    FighterDoll_End(last);
    CHECK(FighterDoll_Start(dolls, &fall, &more) == MOTECH_OK);
    FighterDolls_Destroy(dolls);
}

/* What the last ragdoll was made of. */
static MoTechRagdollJoint s_made[BONES];
static const MoTechPhysicsApi *s_real;

static int note_ragdoll(MoTechPhysicsWorld *world, const MoTechRagdollDesc *desc, MoTechRagdollId *out) {
    CHECK(desc->joint_count == BONES);
    memcpy(s_made, desc->joints, sizeof(s_made));
    return s_real->ragdoll_create(world, desc, out);
}

/* How a killed body takes a push: how high and far it goes, and how soon it sleeps. */
static void thrown(const MoTechPhysicsApi *api, const Scout *scout) {
    static const MoTechVec3 pushes[] = {{5.0f, 2.0f, 0.0f}, {5.0f, 8.0f, 0.0f}};
    for (size_t i = 0; i < sizeof(pushes) / sizeof(pushes[0]); i++) {
        FighterDolls *dolls = make_world(api, &FLOOR);
        FighterDoll *doll = drop(dolls, scout, 0.0f, 0.0f);
        CHECK(FighterDoll_Push(doll, pushes[i], nullptr) == MOTECH_OK);
        float highest = 0.0f;
        int ticks = 0;
        for (; ticks < REST_TICKS && !FighterDoll_Rests(doll); ticks++) {
            run(dolls, 1);
            highest = fmaxf(highest, middle(doll).y);
        }
        (void)printf("weight: push %.0f along %.0f up: %.3f m high, %.3f m away, asleep after %.2f s\n",
                     (double)pushes[i].x, (double)pushes[i].y, (double)highest, (double)middle(doll).x,
                     (double)((float)ticks * TICK));
        FighterDolls_Destroy(dolls);
    }
}

/* The weight of a fallen fighter sits in its trunk, its joints resist the more the heavier their limb is, its trunk bends
 * less far than a living one, and it falls with little drag. */
static void is_built_heavy(const MoTechPhysicsApi *api, const Scout *scout) {
    MoTechPhysicsApi noting = *api;
    s_real = api;
    noting.ragdoll_create = note_ragdoll;
    FighterDolls *dolls = make_world(&noting, &FLOOR);
    (void)drop(dolls, scout, 0.0f, 0.0f);
    float whole = 0.0f, source = 0.0f;
    for (int i = 0; i < BONES; i++) {
        whole += s_made[i].body.mass;
        source += scout->bones[i].mass;
        CHECK(s_made[i].body.damping < 0.05f && s_made[i].body.spin_damping > 0.5f);
    }
    CHECK(fabsf(whole - source) < 0.001f); /* the fighter weighs what its pack says */
    CHECK(s_made[0].body.mass > scout->bones[0].mass && s_made[1].body.mass > scout->bones[1].mass);
    CHECK(s_made[3].body.mass < scout->bones[3].mass);
    CHECK(s_made[1].friction_torque > s_made[2].friction_torque && s_made[2].friction_torque > 0.5f);
    MoTechJointRange spine;
    CHECK(motech_joint_range(MOTECH_ANATOMY_SPINE, &spine) == MOTECH_OK);
    CHECK(s_made[1].bend_max < 0.8f * spine.bend_most && s_made[1].twist < 0.8f * spine.twist);
    CHECK(s_made[1].bend_max > 0.0f && s_made[1].bend_min <= 0.0f);
    FighterDolls_Destroy(dolls);
}

int main(void) {
    MoTechJolt *jolt = nullptr;
    CHECK(motech_jolt_create(&jolt) == MOTECH_OK);
    const MoTechPhysicsApi *api = motech_jolt_api(jolt);
    Scout scout;
    make_scout(&scout);
    MoTechPose first[JOINTS], second[JOINTS];
    thrown(api, &scout);
    is_built_heavy(api, &scout);
    fall_to_rest(api, &scout, first);
    fall_to_rest(api, &scout, second);
    CHECK(same_places(first, second));
    stays_over(api, &scout, &FLOOR, 0.0f, 0.0f);
    stays_over(api, &scout, &FLOOR, 0.0f, 6.0f);
    stays_over(api, &scout, &SLOPE, SLOPE_RISE, 0.0f);
    stays_over(api, &scout, &SLOPE, SLOPE_RISE, 6.0f);
    plays_then_lets_go(api, &scout);
    lets_go_at_its_mark(api, &scout);
    follows_through_the_air(api, &scout);
    takes_the_blow(api, &scout);
    never_stays_up(api, &scout);
    never_hangs(api, &scout);
    topples(api, &scout);
    keeps_what_lies_over(api, &scout);
    drive_to_a_pose(api, &scout);
    push_and_wall(api, &scout);
    pile(api, &scout);
    falls_off_the_pile(api, &scout);
    shot_and_blast(api, &scout);
    blend_ends(api, &scout);
    folds_and_keeps_its_shape(api, &scout);
    room(api, &scout);
    motech_jolt_destroy(jolt);
    return 0;
}
