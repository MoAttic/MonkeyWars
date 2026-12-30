/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_doll_reach.c
 * @brief No joint of any doll bends the way no body does. Each joint is turned with force about every axis over the real
 * physics, and whole bodies are thrown, on made skeletons of each layout that the game meets: arms that hang, that stand out
 * and that are raised to the side, limbs whose axes are rolled, both mirrors, and both skeletons of the cartridge.
 *   fighter_unit_doll_reach <folder of unpacked packs> <pack> <id> ...    the same on real characters
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/builtin_art.h"
#include "assets/tests/pack_fixture.h"
#include "doll_reach.h"
#include "fighter/doll_skeleton.h"
#include "fighter/fighter_doll.h"
#include "motech_jolt.h"
#include "test_check.h"

enum { MOST = MOTECH_RAGDOLL_MAX_JOINTS };
enum { TURN_STEPS = 90, THROW_FRAMES = 90, EASED_FRAMES = 30 };
constexpr float FRAME = 1.0f / 30.0f;
constexpr MoTechTickRate RATE = {30, MOTECH_NS_PER_SECOND}, WORLD_RATE = {240, MOTECH_NS_PER_SECOND};
constexpr float TURN_SPEED = 15.0f; /* radians in a second, far more than a limb of a body can stop */
constexpr float SLACK = 0.1222f;    /* radians that the solver gives a joint under that force: 7 degrees */
constexpr float MOMENT = 0.1745f;   /* radians that a joint goes past its reach at most in the frame that hits it: 10 degrees */
constexpr float QUARTER = 1.57079633f;
static const MoTechDeathMark AT_ONCE = {1, 0.0};
static const MoTechDeathProfile MARKS = {&AT_ONCE, 1};
static int s_wrong; /* bends past the reach of a body. Each is named, and the test ends red once all have run */

typedef struct Rig {
    MoTechSkeletonJoint joints[MOST];
    MoTechPose stance[MOST];
    Pack_DollBone bones[MOST];
    char names[MOST][8];
    Pack_Fighter fighter; /* points into the arrays above, so it is never copied */
} Rig;

/** Answers for the art in the program, which this test builds without. A real character may be cut open with any of it. */
bool Builtin_HasImage(const char *path) {
    static const char folder[] = "textures/gibs/";
    return strncmp(path, folder, sizeof folder - 1) == 0;
}

static MoTechQuat turn_about(int axis, float angle) {
    float q[3] = {0.0f, 0.0f, 0.0f};
    q[axis] = sinf(0.5f * angle);
    return motech_quat(q[0], q[1], q[2], cosf(0.5f * angle));
}

/* The bone from a joint to a place in the space of that joint, as a box around it. */
static Pack_DollBone bone_to(uint32_t joint, int32_t parent, uint32_t anatomy, MoTechVec3 end, float thick) {
    const MoTechVec3 y = motech_vec3_normalize(end);
    const MoTechQuat along = y.y < -0.9999f ? motech_quat(1.0f, 0.0f, 0.0f, 0.0f)
                                            : motech_quat_normalize(motech_quat(y.z, 0.0f, -y.x, 1.0f + y.y));
    return (Pack_DollBone){.joint = joint,
                           .parent = parent,
                           .anatomy = anatomy,
                           .mass = 4.0f,
                           .strength = 1.0f,
                           .end = end,
                           .box = {motech_vec3_scale(end, 0.5f), along},
                           .half = {thick, 0.5f * motech_vec3_length(end), thick}};
}

/* How a made figure differs from one that stands with hanging arms and square axes. */
typedef struct Layout {
    const char *name;
    float raised; /* radians the arms stand out to the side in the stance */
    float rolled; /* radians the axes of every limb are rolled about it */
    float left;   /* the side of its left limbs, 1 or -1 */
    float beside; /* metres that the skin of a limb stands to the side of its bone */
} Layout;
static const Layout LAYOUTS[] = {{"hanging arms", 0.0f, 0.0f, 1.0f, 0.0f},       {"mirrored", 0.0f, 0.0f, -1.0f, 0.0f},
                                 {"arms out", 0.8f, 0.0f, 1.0f, 0.0f},           {"arms to the side", QUARTER, 0.0f, -1.0f, 0.0f},
                                 {"rolled a quarter", 0.0f, QUARTER, 1.0f, 0.0f}, {"rolled back", 0.5f, -QUARTER, -1.0f, 0.0f},
                                 {"skin beside its bones", 0.0f, 0.0f, 1.0f, 0.2f}};

/* A joint of a made figure: where it stands, where its bone ends and which joint of a body it is. */
typedef struct Part {
    int32_t parent;
    uint32_t anatomy;
    MoTechVec3 from, to; /* metres, y up and facing +z, with the left at +x and hanging arms */
    bool arm, limb;
} Part;
static const Part PARTS[] = {
    {-1, 0, {0, 1.0f, 0}, {0, 1.2f, 0}, false, false},
    {0, MOTECH_ANATOMY_SPINE, {0, 1.2f, 0}, {0, 1.5f, 0}, false, false},
    {1, MOTECH_ANATOMY_NECK, {0, 1.55f, 0}, {0, 1.8f, 0.03f}, false, false},
    {1, MOTECH_ANATOMY_CLAVICLE, {0.04f, 1.48f, 0}, {0.18f, 1.47f, 0}, false, false},
    {3, MOTECH_ANATOMY_SHOULDER, {0.19f, 1.46f, 0}, {0.19f, 1.16f, 0}, true, true},
    {4, MOTECH_ANATOMY_ELBOW, {0.19f, 1.16f, 0}, {0.19f, 0.9f, 0}, true, true},
    {5, MOTECH_ANATOMY_WRIST, {0.19f, 0.9f, 0}, {0.19f, 0.76f, 0}, true, true},
    {1, MOTECH_ANATOMY_CLAVICLE, {-0.04f, 1.48f, 0}, {-0.18f, 1.47f, 0}, false, false},
    {7, MOTECH_ANATOMY_SHOULDER, {-0.19f, 1.46f, 0}, {-0.19f, 1.16f, 0}, true, true},
    {8, MOTECH_ANATOMY_ELBOW, {-0.19f, 1.16f, 0}, {-0.19f, 0.9f, 0}, true, true},
    {9, MOTECH_ANATOMY_WRIST, {-0.19f, 0.9f, 0}, {-0.19f, 0.76f, 0}, true, true},
    {0, MOTECH_ANATOMY_HIP, {0.1f, 0.95f, 0}, {0.1f, 0.52f, 0}, false, true},
    {11, MOTECH_ANATOMY_KNEE, {0.1f, 0.52f, 0}, {0.1f, 0.1f, 0}, false, true},
    {12, MOTECH_ANATOMY_ANKLE, {0.1f, 0.1f, 0}, {0.1f, 0.03f, 0.2f}, false, true},
    {0, MOTECH_ANATOMY_HIP, {-0.1f, 0.95f, 0}, {-0.1f, 0.52f, 0}, false, true},
    {14, MOTECH_ANATOMY_KNEE, {-0.1f, 0.52f, 0}, {-0.1f, 0.1f, 0}, false, true},
    {15, MOTECH_ANATOMY_ANKLE, {-0.1f, 0.1f, 0}, {-0.1f, 0.03f, 0.2f}, false, true},
    {0, MOTECH_ANATOMY_TAIL, {0, 1.0f, -0.1f}, {0, 0.98f, -0.4f}, false, false}};
enum { PART_COUNT = sizeof PARTS / sizeof PARTS[0] };

static void name_joint(Rig *rig, uint32_t j, int32_t parent) {
    const int wrote = snprintf(rig->names[j], sizeof rig->names[j], "b%u", j);
    Test_Check(wrote > 0 && (size_t)wrote < sizeof rig->names[j], "a bone has room for its name");
    rig->joints[j] = (MoTechSkeletonJoint){.name = rig->names[j], .parent = parent};
}

static void finish_rig(Rig *rig, uint32_t joints, uint32_t bones) {
    rig->fighter = (Pack_Fighter){.joints = rig->joints, .joint_count = joints, .bind = rig->stance, .stance = rig->stance,
                                  .bones = rig->bones, .bone_count = bones};
}

/* A place of the arm of a layout: raised about its shoulder. */
static MoTechVec3 laid(const Layout *layout, const Part *part, MoTechVec3 at) {
    if (part->arm) {
        const MoTechVec3 shoulder = {part->from.x < 0.0f ? -0.19f : 0.19f, 1.46f, 0.0f};
        const MoTechQuat raise = turn_about(2, part->from.x < 0.0f ? -layout->raised : layout->raised);
        at = motech_vec3_add(shoulder, motech_quat_rotate(raise, motech_vec3_sub(at, shoulder)));
    }
    return motech_vec3(at.x * layout->left, at.y, at.z);
}

static void make_figure(Rig *rig, const Layout *layout) {
    memset(rig, 0, sizeof *rig);
    for (uint32_t i = 0; i < PART_COUNT; ++i) {
        const Part *part = &PARTS[i];
        const MoTechVec3 from = laid(layout, part, part->from), to = laid(layout, part, part->to);
        const MoTechVec3 way = motech_vec3_normalize(motech_vec3_sub(to, from));
        const float half = part->limb ? 0.5f * layout->rolled : 0.0f;
        const MoTechQuat turn = motech_quat(way.x * sinf(half), way.y * sinf(half), way.z * sinf(half), cosf(half));
        name_joint(rig, i, part->parent);
        rig->stance[i] = (MoTechPose){from, turn};
        const MoTechVec3 end = motech_quat_rotate(motech_quat_inverse(turn), motech_vec3_sub(to, from));
        rig->bones[i] = bone_to(i, part->parent, part->anatomy, end, 0.04f);
        if (part->limb) { /* outwards and to the front, as a plate or a claw stands */
            const MoTechVec3 aside = {from.x < 0.0f ? -layout->beside : layout->beside, 0.0f, layout->beside};
            const MoTechVec3 held = motech_quat_rotate(motech_quat_inverse(turn), aside);
            rig->bones[i].box.position = motech_vec3_add(rig->bones[i].box.position, held);
        }
    }
    finish_rig(rig, PART_COUNT, PART_COUNT);
}

/* ---- the skeletons of the cartridge, in made places along their own axes ---- */

/* Metres from the joint above, z up as in the models. The game draws them mirrored, with z down. The cast faces -y and the raptor
 * +y. Joint 16 of the cast is where a clip holds the weapon, far to the front of the elbow. */
static const int32_t CAST[] = {-1, 0, 1, 2, 3, 1, 5, 6, 1, 8, 9, 10, 11, 9, 13, 14, 15, 9, 17, 18, 19, 20};
static const MoTechVec3 CAST_WAYS[] = {
    {0, 0, 0},           {0, 0.1f, 1},       {-0.1f, 0, -0.05f},  {0, -0.03f, -0.45f}, {0, 0.05f, -0.45f}, {0.1f, 0, -0.05f},
    {0, -0.03f, -0.45f}, {0, 0.05f, -0.45f}, {0, 0, 0.1f},        {0, 0, 0.15f},       {0, 0.05f, 0.25f},  {0, 0, 0.1f},
    {0, -0.03f, 0.12f},  {-0.15f, 0, 0.2f},  {-0.1f, 0, -0.03f},  {0, 0, -0.3f},       {0, -0.5f, -0.2f},  {0.15f, 0, 0.2f},
    {0.1f, 0, -0.03f},   {0, 0, -0.3f},      {0, -0.02f, -0.3f},  {0, 0, -0.08f}};
static const int32_t RAPTOR[] = {-1, 0, 1, 2, 0, 4, 5, 6, 0, 8, 9, 10, 0, 12, 13, 13, 12, 16, 17, 18, 19, 12, 21, 22, 23, 24};
static const MoTechVec3 RAPTOR_WAYS[] = {
    {0, 0, 1},           {0, -0.25f, 0.05f},   {0, -0.3f, 0.2f},     {0, -0.4f, 0.1f},     {0.15f, 0, -0.1f},
    {0.15f, 0.2f, -0.4f}, {0.05f, -0.3f, -0.25f}, {0.05f, 0.1f, -0.25f}, {-0.15f, 0, -0.1f},  {-0.15f, 0.2f, -0.4f},
    {-0.05f, -0.3f, -0.25f}, {-0.05f, 0.1f, -0.25f}, {0, 0.35f, 0.08f}, {0, 0.33f, 0.12f},  {0.05f, 0.35f, -0.25f},
    {-0.05f, 0.25f, -0.35f}, {0.15f, 0.2f, -0.2f}, {0.07f, 0, -0.3f}, {0.07f, 0.18f, -0.25f}, {0.02f, 0.03f, -0.12f},
    {0.02f, -0.08f, -0.11f}, {-0.15f, 0.2f, -0.2f}, {-0.07f, 0, -0.3f}, {-0.07f, 0.18f, -0.25f}, {-0.02f, 0.03f, -0.12f},
    {-0.02f, -0.08f, -0.11f}};

/* The rig that the game makes of a skeleton of the cartridge: joint 0 shows nothing on the cast, so it has no body there. A bare
 * joint has none either, and the bone below it turns about it. 0 is no bare joint. */
static void make_cartridge(Rig *rig, const int32_t *parents, const MoTechVec3 *ways, uint32_t count, uint32_t first, uint32_t bare) {
    memset(rig, 0, sizeof *rig);
    const DollSkeleton *skeleton = DollSkeleton_Find(parents, count);
    Test_Check(skeleton != nullptr, "the game knows the skeleton");
    MoTechPose places[MOST];
    MoTechVec3 own[MOST];
    for (uint32_t i = 0; i < count; ++i) { /* in a pose where every joint is turned a little */
        own[i] = motech_vec3(ways[i].x, ways[i].y, -ways[i].z);
        const MoTechPose above = parents[i] < 0 ? (MoTechPose){{0, 0, 0}, motech_quat_identity()} : places[parents[i]];
        const MoTechQuat turn = turn_about((int)(i % 3), 0.3f);
        name_joint(rig, i, parents[i]);
        places[i] = (MoTechPose){motech_vec3_add(above.position, motech_quat_rotate(above.rotation, own[i])),
                                 motech_quat_normalize(motech_quat_mul(above.rotation, turn))};
    }
    Test_Check(DollSkeleton_Stand(skeleton, places, rig->stance), "it stands on its feet");
    const DollSkeleton inverted = {skeleton->parents, skeleton->anatomies, count, motech_quat_mul(turn_about(2, 2.0f * QUARTER), skeleton->standing)};
    MoTechPose hung[MOST];
    Test_Check(!DollSkeleton_Stand(&inverted, places, hung), "and one on its head is refused");
    int32_t bones[MOST];
    uint32_t used = 0;
    for (uint32_t i = first; i < count; ++i) {
        if ((bare != 0 && i == bare) || (i != first && skeleton->anatomies[i] == 0)) {
            continue;
        }
        uint32_t below = i + 1;
        while (below < count && (parents[below] != (int32_t)i || skeleton->anatomies[below] == 0)) {
            ++below;
        }
        const MoTechVec3 end = below < count ? own[below] : motech_vec3_scale(own[i], 0.6f);
        const uint32_t rise = bare != 0 && parents[i] == (int32_t)bare ? 1 : 0;
        const int32_t above = rise != 0 ? parents[bare] : parents[i];
        Test_Check(i == first || above >= (int32_t)first, "a bone hangs on one before it");
        rig->bones[used] = bone_to(i, i == first ? -1 : bones[above], DollSkeleton_Anatomy(skeleton, i, rise), end, 0.03f);
        rig->bones[used].rise = rise;
        bones[i] = (int32_t)used++;
    }
    finish_rig(rig, count, used);
}

/* ---- the physics ---- */

static MoTechPhysicsWorld *weightless(const MoTechPhysicsApi *api) {
    const MoTechPhysicsConfig config = {.table = MOTECH_TABLE_HEADER(MoTechPhysicsConfig), .tick_rate = WORLD_RATE,
                                        .max_bodies = MOST, .max_ragdolls = 1, .threads = 1, .max_speed = 50.0f, .max_spin = 40.0f,
                                        .max_kick = 20.0f, .rest_speed = 0.01f, .rest_seconds = 5.0f, .state_bytes = 4u << 20u,
                                        .collision_steps = 1};
    MoTechPhysicsWorld *world = nullptr;
    Test_Check(api->world_create(api->self, &config, &world) == MOTECH_OK, "a world without a pull");
    return world;
}

/* Puts a doll that stands straight into a world, with bodies that pass through each other. */
static void stand_doll(const MoTechPhysicsApi *api, MoTechPhysicsWorld *world, const Pack_Fighter *fighter,
                       MoTechRagdollId *doll, MoTechBodyId bodies[MOST]) {
    MoTechRagdollJoint joints[MOST] = {0};
    for (uint32_t i = 0; i < fighter->bone_count; ++i) {
        const Pack_DollBone *bone = &fighter->bones[i];
        const MoTechPose at = DollReach_Body(bone, fighter->stance);
        joints[i] = (MoTechRagdollJoint){.bone = fighter->joints[bone->joint].name, .parent = bone->parent,
                                         .body = {.shape = MOTECH_SHAPE_BOX, .motion = MOTECH_MOTION_FREE, .size = bone->half,
                                                  .position = at.position, .rotation = at.rotation, .mass = bone->mass,
                                                  .group = 1, .mask = 2}};
        Test_Check(bone->parent < 0 || Pack_DollBind(fighter, i, &joints[i]) == MOTECH_OK, "a joint is bound");
    }
    const MoTechRagdollDesc desc = {joints, fighter->bone_count};
    Test_Check(api->ragdoll_create(world, &desc, doll) == MOTECH_OK, "the physics takes the doll");
    for (uint32_t i = 0; i < fighter->bone_count; ++i) {
        Test_Check(api->ragdoll_bone(world, *doll, joints[i].bone, &bodies[i]) == MOTECH_OK, "a bone has a body");
    }
}

/* The places of the joints from those of the bodies. */
static void joints_of(const MoTechPhysicsApi *api, MoTechPhysicsWorld *world, MoTechRagdollId doll, const Pack_Fighter *fighter,
                      MoTechPose *joints) {
    MoTechPose bodies[MOST];
    Test_Check(api->ragdoll_pose(world, doll, bodies, fighter->bone_count) == MOTECH_OK, "the places of the bodies");
    for (uint32_t i = 0; i < fighter->bone_count; ++i) {
        const Pack_DollBone *bone = &fighter->bones[i];
        const MoTechQuat turn = motech_quat_mul(bodies[i].rotation, motech_quat_inverse(bone->box.rotation));
        joints[bone->joint] = (MoTechPose){motech_vec3_sub(bodies[i].position, motech_quat_rotate(turn, bone->box.position)), turn};
    }
}

/* Turns one bone against its parent about an axis of the stance for a third of a second. Returns how far past its reach it got. */
static float force(const MoTechPhysicsApi *api, const Pack_Fighter *fighter, uint32_t index, int way, float *turned) {
    MoTechPhysicsWorld *world = weightless(api);
    MoTechRagdollId doll = 0;
    MoTechBodyId bodies[MOST];
    MoTechPose joints[MOTECH_SKELETON_MAX_JOINTS] = {0};
    stand_doll(api, world, fighter, &doll, bodies);
    float spin[3] = {0.0f, 0.0f, 0.0f};
    spin[way / 2] = way % 2 == 0 ? TURN_SPEED : -TURN_SPEED;
    const MoTechPose began = DollReach_Body(&fighter->bones[index], fighter->stance);
    float worst = -INFINITY;
    for (int t = 0; t < TURN_STEPS; ++t) {
        const uint32_t ends[2] = {(uint32_t)fighter->bones[index].parent, index};
        for (int e = 0; e < 2; ++e) {
            MoTechBodyState state;
            Test_Check(api->body_state(world, bodies[ends[e]], &state) == MOTECH_OK, "the state of a bone");
            state.spin = e == 0 ? motech_vec3(0.0f, 0.0f, 0.0f) : motech_vec3(spin[0], spin[1], spin[2]);
            state.resting = 0;
            Test_Check(api->body_set_state(world, bodies[ends[e]], &state) == MOTECH_OK, "a bone is turned");
        }
        Test_Check(api->step(world) == MOTECH_OK, "a step");
        joints_of(api, world, doll, fighter, joints);
        worst = fmaxf(worst, DollReach_Past(fighter, index, joints));
    }
    const MoTechPose ended = DollReach_Body(&fighter->bones[index], joints);
    *turned = fmaxf(*turned, 2.0f * acosf(fminf(fabsf(motech_quat_dot(began.rotation, ended.rotation)), 1.0f)));
    api->world_destroy(world);
    return worst;
}

/* Every joint, forced both ways about all three axes, moves and stays within the reach of a body. */
static void forced(const MoTechPhysicsApi *api, const char *name, const Pack_Fighter *fighter) {
    const uint32_t refused = Pack_DollCheck(fighter);
    if (refused < fighter->bone_count) {
        (void)fprintf(stderr, "%s: the joint of %s is refused\n", name, fighter->joints[fighter->bones[refused].joint].name);
    }
    Test_Check(refused == fighter->bone_count, "every joint is anatomical");
    float worst = -INFINITY;
    for (uint32_t i = 1; i < fighter->bone_count; ++i) {
        float turned = 0.0f;
        for (int way = 0; way < 6; ++way) {
            const float past = force(api, fighter, i, way, &turned);
            worst = fmaxf(worst, past);
            if (!(past <= SLACK)) {
                ++s_wrong;
                (void)fprintf(stderr, "%s: %s of anatomy %u goes %.0f degrees too far on way %d\n", name,
                              fighter->joints[fighter->bones[i].joint].name, fighter->bones[i].anatomy, (double)past * 57.2958, way);
            }
        }
        if (!(turned > 0.2f)) {
            ++s_wrong;
            (void)fprintf(stderr, "%s: %s is stiff\n", name, fighter->joints[fighter->bones[i].joint].name);
        }
    }
    (void)printf("%s: %u joints forced six ways, the worst goes %.1f degrees past\n", name, fighter->bone_count - 1,
                 (double)worst * 57.2958);
}

static bool on_floor(const float low[3], const float high[3], MoTechLevelMesh *out) {
    static const MoTechVec3 corners[4] = {{-60, 0, -60}, {-60, 0, 60}, {60, 0, 60}, {60, 0, -60}};
    static const uint32_t indices[6] = {0, 1, 2, 0, 2, 3};
    static const uint16_t surfaces[2] = {0, 0};
    (void)low, (void)high;
    *out = (MoTechLevelMesh){corners, indices, surfaces, 4, 2};
    return true;
}

/* The bone that lies the farthest past its reach, and by how much. */
typedef struct DollReach {
    float past;
    uint32_t bone;
} DollReach;

/* A whole body is thrown onto the floor. Once its start has eased in, no elbow and no knee is ever past its reach. The floor may knock
 * another joint out for one frame, and the engine has it back in the next. */
static void thrown(const MoTechPhysicsApi *api, const char *name, const Pack_Fighter *fighter, const MoTechPose *starts) {
    static const MoTechVec3 pushes[] = {{12, 4, 0}, {-9, 7, 6}, {0, 3, -14}, {5, 12, 9}};
    float worst = -INFINITY;
    for (size_t p = 0; p < sizeof pushes / sizeof pushes[0]; ++p) {
        DollReach most = {-INFINITY, 0};
        int out[MOST] = {0}, longest = 0; /* frames in a row that each bone is out of its reach */
        FighterDolls *dolls = nullptr;
        FighterDoll *doll = nullptr;
        MoTechPose joints[MOTECH_SKELETON_MAX_JOINTS];
        Test_Check(FighterDolls_Create(api, on_floor, &dolls) == MOTECH_OK, "a world with a floor");
        const FighterFall fall = {.source = fighter, .previous = starts, .current = starts, .rate = RATE, .marks = &MARKS, .clip = 1};
        Test_Check(FighterDoll_Start(dolls, &fall, &doll) == MOTECH_OK, "a body starts");
        const uint32_t struck = (uint32_t)(p * 5 + 3) % fighter->bone_count;
        const MoTechVec3 place = DollReach_Body(&fighter->bones[struck], starts).position;
        Test_Check(FighterDoll_Push(doll, pushes[p], &place) == MOTECH_OK, "a push");
        for (int f = 0; f < THROW_FRAMES; ++f) {
            Test_Check(FighterDolls_Step(dolls, FRAME) == MOTECH_OK, "a frame");
            Test_Check(FighterDoll_Joints(doll, joints, fighter->joint_count) == MOTECH_OK, "the joints");
            for (uint32_t b = 1; f >= EASED_FRAMES && b < fighter->bone_count; ++b) {
                const float past = DollReach_Past(fighter, b, joints);
                most = past > most.past ? (DollReach){past, b} : most;
                out[b] = past <= SLACK ? 0 : out[b] + 1;
                longest = out[b] > longest ? out[b] : longest;
                const uint32_t anatomy = fighter->bones[b].anatomy;
                const bool hinge = anatomy == MOTECH_ANATOMY_ELBOW || anatomy == MOTECH_ANATOMY_KNEE;
                if (past > MOMENT || out[b] == (hinge ? 1 : 2)) {
                    ++s_wrong;
                    (void)fprintf(stderr, "%s: throw %zu bends %s of anatomy %u %.0f degrees too far in frame %d\n", name, p,
                                  fighter->joints[fighter->bones[b].joint].name, anatomy, (double)past * 57.2958, f);
                }
            }
        }
        (void)printf("%s: throw %zu bends %s %.1f degrees past, and none is out for more than %d frames\n", name, p,
                     fighter->joints[fighter->bones[most.bone].joint].name, (double)most.past * 57.2958, longest);
        worst = fmaxf(worst, most.past);
        FighterDolls_Destroy(dolls);
    }
    (void)printf("%s: thrown, the worst joint goes %.1f degrees past\n", name, (double)worst * 57.2958);
}

/* Bodies that lie before their joint, as real ones of the cartridge do: a hand whose joint stands far off at its weapon, and the
 * pad of a shoulder over its joint. Each is taken, and the hand turns at its own end. */
static void behind(const MoTechPhysicsApi *api) {
    static Rig rig;
    enum { ARM = 8, HAND = 6 };
    constexpr float WEAPON = 0.8f;
    make_figure(&rig, &LAYOUTS[0]);
    rig.stance[HAND].position.y -= WEAPON;
    rig.bones[HAND].box.position.y += WEAPON;
    rig.bones[ARM].box.position = motech_vec3(0.0f, 0.02f, 0.0f);
    MoTechRagdollJoint hand = {0};
    Test_Check(Pack_DollBind(&rig.fighter, HAND, &hand) == MOTECH_OK, "a hand before its joint is bound");
    Test_Check(fabsf(motech_vec3_length(hand.child_frame.position) - rig.bones[HAND].half.y) < 0.02f, "it turns at its own end");
    /* a mark at the side of a hand, as the hands of a real pack have one, does not turn it out of its reach */
    static Rig marked;
    make_figure(&marked, &LAYOUTS[0]);
    name_joint(&marked, PART_COUNT, HAND);
    marked.stance[PART_COUNT] = marked.stance[HAND];
    marked.stance[PART_COUNT].position.x -= 0.05f;
    marked.fighter.joint_count = PART_COUNT + 1;
    Test_Check(DollReach_Past(&marked.fighter, HAND, marked.stance) < 0.0f, "a hand with a mark at its side is within its reach");
    forced(api, "bodies before their joints", &rig.fighter);
    thrown(api, "bodies before their joints", &rig.fighter, rig.stance);
}

/* The measure of these tests on its own: a head that is turned or bent by an angle about an axis of the stance. */
static void measures(void) {
    static Rig rig;
    static const struct {
        uint32_t bone;
        int axis;
        float angle, past; /* radians. A past below 0 is any place within the reach */
    } bends[] = {{2, 1, 0.9f, -1.0f}, {2, 1, 1.6f, 0.55f},  {2, 0, 0.6f, -1.0f}, {2, 0, 1.2f, 0.41f},  {5, 0, -1.5f, -1.0f},
                 {5, 0, 0.6f, 0.6f},  {12, 0, 1.5f, -1.0f}, {12, 0, -0.6f, 0.6f}, {4, 0, -2.0f, -1.0f}, {4, 0, 1.2f, 0.33f},
                 {11, 0, -1.8f, -1.0f}, {11, 0, 0.8f, 0.45f}, {4, 1, 1.8f, 0.4f}};
    /* a wrist bent to the front and to a side at once, 6 degrees from the nearest place it may take. Out from the middle it is 8.4 */
    const MoTechRagdollJoint wrist = {
        .bend_min = -1.134464f, .bend_max = 1.134464f, .side_min = -0.436332f, .side_max = 0.436332f, .twist = 1.0f};
    const float swung = 0.422751f;
    const MoTechQuat slant = motech_quat(0.0f, 0.5f * swung, 0.866025f * swung, sqrtf(1.0f - swung * swung));
    Test_Check(fabsf(DollReach_Ball(&wrist, slant) - 0.10472f) < 0.002f, "a slanted bend counts to the nearest edge of the oval");
    make_figure(&rig, &LAYOUTS[0]);
    for (size_t i = 0; i < sizeof bends / sizeof bends[0]; ++i) {
        MoTechPose joints[PART_COUNT];
        memcpy(joints, rig.stance, sizeof joints);
        joints[bends[i].bone].rotation = turn_about(bends[i].axis, bends[i].angle);
        const float past = DollReach_Past(&rig.fighter, bends[i].bone, joints);
        const bool right = bends[i].past < 0.0f ? past <= 0.0f : fabsf(past - bends[i].past) < 0.12f;
        if (!right) {
            ++s_wrong;
            (void)fprintf(stderr, "the measure: bend %zu lies %.2f past and not %.2f\n", i, (double)past, (double)bends[i].past);
        }
    }
}

/* A doll whose joint is named wrongly is refused: a knee for an elbow bends the wrong way and an elbow needs a shoulder. */
static void refuses(void) {
    static Rig rig;
    static const struct {
        uint32_t bone, anatomy;
    } wrong[] = {{5, MOTECH_ANATOMY_KNEE}, {12, MOTECH_ANATOMY_ELBOW}, {1, MOTECH_ANATOMY_KNEE}, {2, 0}, {2, 99}};
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; ++i) {
        make_figure(&rig, &LAYOUTS[0]);
        rig.bones[wrong[i].bone].anatomy = wrong[i].anatomy;
        Test_Check(Pack_DollCheck(&rig.fighter) == wrong[i].bone, "a joint that no body has is refused");
    }
    make_figure(&rig, &LAYOUTS[0]);
    MoTechRagdollJoint none;
    Test_Check(Pack_DollBind(&rig.fighter, 0, &none) != MOTECH_OK, "the root has no joint");
    Test_Check(Pack_DollBind(&rig.fighter, PART_COUNT, &none) != MOTECH_OK, "nor has a bone past the last");
    const int32_t strange[3] = {-1, 0, 1};
    Test_Check(DollSkeleton_Find(strange, 3) == nullptr, "a strange skeleton is not known");
    const DollSkeleton *cast = DollSkeleton_Find(CAST, sizeof CAST / sizeof CAST[0]);
    Test_Check(cast != nullptr && DollSkeleton_Anatomy(cast, 15, 0) == MOTECH_ANATOMY_ELBOW, "a forearm turns at the elbow");
    Test_Check(DollSkeleton_Anatomy(cast, 15, 1) == MOTECH_ANATOMY_SHOULDER, "and at the shoulder under a bare upper arm");
    Test_Check(DollSkeleton_Anatomy(cast, 14, 1) == MOTECH_ANATOMY_SHOULDER, "a bare collar bone leaves an arm its shoulder");
    Test_Check(DollSkeleton_Weight(0) > 5.0f && DollSkeleton_Weight(MOTECH_ANATOMY_SPINE) < 2.0f * DollSkeleton_Weight(0),
               "no chest swings its hips about");
    for (uint32_t i = MOTECH_ANATOMY_SPINE; i <= MOTECH_ANATOMY_TAIL; ++i) {
        Test_Check(DollSkeleton_Weight(i) >= 0.5f, "each part of a body has a weight");
    }
    Test_Check(DollSkeleton_Weight(MOTECH_ANATOMY_TAIL + 1) == 0.0f, "and what is none has not");
    Test_Check(DollSkeleton_Anatomy(cast, 16, 0) == 0, "the joint at the weapon is no wrist");
    Test_Check(DollSkeleton_Anatomy(cast, 3, 1) == MOTECH_ANATOMY_HIP, "a shin under a bare thigh turns at the hip");
    make_figure(&rig, &LAYOUTS[0]); /* without hands and with the skin of a forearm to its side */
    rig.bones[5].box.position = motech_vec3(0.3f, -0.1f, 0.0f);
    rig.joints[6].parent = 4;
    Test_Check(Pack_DollBind(&rig.fighter, 5, &none) == MOTECH_OK, "a forearm without a hand goes on along its upper arm");
}

/* Characters of real packs, unpacked to <folder>/base. They start in their rest pose, which holds a weapon with bent arms. */
static void real(const MoTechPhysicsApi *api, int count, char **names, const char *folder) {
    MoTechVfs *vfs = fx_mount(folder, nullptr);
    for (int i = 0; i + 1 < count; i += 2) {
        Pack_Character character = {0};
        Pack_Fighter fighter;
        char why[256] = "";
        const int pack = snprintf(character.pack, sizeof character.pack, "%s", names[i]);
        const int id = snprintf(character.id, sizeof character.id, "%s", names[i + 1]);
        const int model = snprintf(character.model, sizeof character.model, "models/%s/%s.glb", names[i], names[i + 1]);
        Test_Check(pack > 0 && (size_t)pack < sizeof character.pack, "the name of a pack fits");
        Test_Check(id > 0 && (size_t)id < sizeof character.id, "the name of a character fits");
        Test_Check(model > 0 && (size_t)model < sizeof character.model, "the name of a model fits");
        if (Pack_FighterLoad(vfs, &character, &fighter, why, sizeof why) != MOTECH_OK) {
            (void)fprintf(stderr, "%s\n", why);
            Test_Check(false, "a real character loads");
        }
        forced(api, names[i], &fighter);
        thrown(api, names[i], &fighter, fighter.bind);
        Pack_FighterFree(&fighter);
    }
    motech_vfs_destroy(vfs);
}

int main(int argc, char **argv) {
    MoTechJolt *jolt = nullptr;
    Test_Check(motech_jolt_create(&jolt) == MOTECH_OK, "the physics starts");
    const MoTechPhysicsApi *api = motech_jolt_api(jolt);
    static Rig rig;
    if (argc > 2) {
        real(api, argc - 2, argv + 2, argv[1]);
        motech_jolt_destroy(jolt);
        Test_Check(s_wrong == 0, "every real joint bends as a body does");
        return 0;
    }
    refuses();
    measures();
    behind(api);
    for (size_t i = 0; i < sizeof LAYOUTS / sizeof LAYOUTS[0]; ++i) {
        make_figure(&rig, &LAYOUTS[i]);
        forced(api, LAYOUTS[i].name, &rig.fighter);
        thrown(api, LAYOUTS[i].name, &rig.fighter, rig.stance);
    }
    make_cartridge(&rig, CAST, CAST_WAYS, sizeof CAST / sizeof CAST[0], 1, 14);
    forced(api, "cast with a bare upper arm", &rig.fighter);
    thrown(api, "cast with a bare upper arm", &rig.fighter, rig.stance);
    make_cartridge(&rig, CAST, CAST_WAYS, sizeof CAST / sizeof CAST[0], 1, 0);
    forced(api, "cast", &rig.fighter);
    thrown(api, "cast", &rig.fighter, rig.stance);
    make_cartridge(&rig, RAPTOR, RAPTOR_WAYS, sizeof RAPTOR / sizeof RAPTOR[0], 0, 0);
    forced(api, "raptor", &rig.fighter);
    thrown(api, "raptor", &rig.fighter, rig.stance);
    motech_jolt_destroy(jolt);
    Test_Check(s_wrong == 0, "every joint bends as a body does");
    return 0;
}
