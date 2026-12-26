/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file fighter_doll.c
 * @brief The ragdolls of pack characters. Each bone of the doll is the box around the skin it
 * carries. The joint frames come from the rest pose, so the limits of ragdoll.json are measured from
 * rest and not from the pose of death. Ragdoll i has group bit i and its ground group bit 8 + i,
 * and each has only the other in its mask.
 */
#include "fighter/fighter_doll.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#include "motech/animation.h"
#include "motech/status.h"

enum { DOLL_LIMIT = 8, BODY_LIMIT = 1024 };
/* The ground has no thickness and a shin turns fast, so with 60 steps in a second limbs swing through it. */
constexpr uint32_t STEPS = 240;
constexpr double STEP_SECONDS = 1.0 / STEPS;
constexpr MoTechTickRate WORLD_RATE = {STEPS, MOTECH_NS_PER_SECOND};
constexpr float RISE_MOST = 0.3f;  /* metres. Ground higher than that is a ledge and not the floor */
constexpr float RISE_OVER = 0.02f; /* how far over the ground the middle of a part starts */
constexpr float GRAVITY = 9.81f;
constexpr float SPEED_MOST = 50.0f;
constexpr float SPIN_MOST = 40.0f;
constexpr float KICK_MOST = 20.0f;
constexpr float REST_SPEED = 0.05f;
constexpr float REST_SECONDS = 1.0f;
constexpr size_t STATE_BYTES = 4u << 20u;
constexpr float FRICTION = 0.8f;
constexpr float DAMPING = 0.1f;
constexpr float SPIN_DAMPING = 0.3f;
constexpr float JOINT_FRICTION = 0.5f;
constexpr float DRIVE_HERTZ = 4.0f;
constexpr float DRIVE_DAMPING = 1.0f;
constexpr float DRIVE_TORQUE = 60.0f;

/* A joint of the skeleton rides on the body of one bone. */
typedef struct Rider {
    MoTechPose offset; /* in the space of that body */
    uint32_t bone;
} Rider;

struct FighterDoll {
    FighterDolls *dolls;
    const Pack_Fighter *source;
    size_t slot;
    MoTechRagdollId ragdoll;
    MoTechBodyId ground;
    MoTechMeshId mesh;
    Rider riders[]; /* one for each joint */
};

struct FighterDolls {
    const MoTechPhysicsApi *api;
    MoTechPhysicsWorld *world;
    double owed; /* seconds not yet stepped */
    FighterDoll *slots[DOLL_LIMIT];
};

/* The place of b, given in the space of a, in the space that holds a. */
static MoTechPose compose(MoTechPose a, MoTechPose b) {
    return (MoTechPose){motech_vec3_add(a.position, motech_quat_rotate(a.rotation, b.position)),
                        motech_quat_normalize(motech_quat_mul(a.rotation, b.rotation))};
}

/* The place of b in the space of a. */
static MoTechPose relative(MoTechPose a, MoTechPose b) {
    const MoTechQuat back = motech_quat_inverse(a.rotation);
    return (MoTechPose){motech_quat_rotate(back, motech_vec3_sub(b.position, a.position)),
                        motech_quat_normalize(motech_quat_mul(back, b.rotation))};
}

/* The shortest turn from one unit vector to another. side is a unit vector across from, for the
 * half turn. A zero to gives a zero turn, which the ragdoll check refuses. */
static MoTechQuat turn_between(MoTechVec3 from, MoTechVec3 to, MoTechVec3 side) {
    if (motech_vec3_dot(from, to) < -0.9999f) {
        return motech_quat(side.x, side.y, side.z, 0.0f);
    }
    if (motech_vec3_length(to) == 0.0f) {
        return motech_quat(0.0f, 0.0f, 0.0f, 0.0f);
    }
    const MoTechVec3 axis = motech_vec3_cross(from, to);
    return motech_quat_normalize(
        motech_quat(axis.x, axis.y, axis.z, 1.0f + motech_vec3_dot(from, to)));
}

/* The joint between a bone and its parent, taken from the rest pose into the space of both bodies.
 */
static void joint_frames(const Pack_Fighter *source, const Pack_DollBone *bone,
                         MoTechRagdollJoint *out) {
    const Pack_DollBone *parent = &source->bones[bone->parent];
    const MoTechPose rest = source->bind[bone->joint];
    const MoTechVec3 local = bone->kind == MOTECH_JOINT_HINGE ? bone->hinge : bone->end;
    const MoTechVec3 axis = motech_vec3_normalize(motech_quat_rotate(rest.rotation, local));
    const MoTechPose frame = {rest.position, turn_between(motech_vec3(1.0f, 0.0f, 0.0f), axis,
                                                          motech_vec3(0.0f, 1.0f, 0.0f))};
    out->parent_frame = relative(compose(source->bind[parent->joint], parent->box), frame);
    out->child_frame = relative(compose(rest, bone->box), frame);
}

static bool source_ok(const Pack_Fighter *source) {
    if (source->bone_count == 0 || source->bone_count > MOTECH_RAGDOLL_MAX_JOINTS ||
        source->joint_count == 0 || source->joint_count > MOTECH_SKELETON_MAX_JOINTS) {
        return false;
    }
    for (uint32_t i = 0; i < source->bone_count; i++) {
        const Pack_DollBone *bone = &source->bones[i];
        const bool parent =
            i == 0 ? bone->parent == -1 : bone->parent >= 0 && (uint32_t)bone->parent < i;
        if (!parent || bone->joint >= source->joint_count) {
            return false;
        }
    }
    return true;
}

/* The height of a triangle at a place seen from above, or -INFINITY beside it and for one that is no floor. */
static float floor_at(const MoTechLevelMesh *ground, uint32_t triangle, float x, float z) {
    const uint32_t *corner = &ground->indices[(size_t)triangle * 3];
    const MoTechVec3 a = ground->vertices[corner[0]];
    const MoTechVec3 ab = motech_vec3_sub(ground->vertices[corner[1]], a);
    const MoTechVec3 ac = motech_vec3_sub(ground->vertices[corner[2]], a);
    const float up = ab.z * ac.x - ab.x * ac.z; /* the y of the normal */
    if (up <= 0.0f) {
        return -INFINITY;
    }
    const float px = x - a.x, pz = z - a.z;
    const float b = (pz * ac.x - px * ac.z) / up, c = (ab.z * px - ab.x * pz) / up;
    return b < 0.0f || c < 0.0f || b + c > 1.0f ? -INFINITY : a.y + b * ab.y + c * ac.y;
}

/* How far the fighter rises so that no part starts with its middle under the floor. On a slope he
 * stands with level feet, so one of them is inside it. The physics lifts a part that only dips into
 * the ground, and lets one go whose middle is through. */
static float rise_of(const FighterFall *fall) {
    float rise = 0.0f;
    for (uint32_t i = 0; i < fall->source->bone_count; i++) {
        const Pack_DollBone *bone = &fall->source->bones[i];
        const MoTechVec3 at = compose(fall->current[bone->joint], bone->box).position;
        for (uint32_t t = 0; t < fall->ground->triangle_count; t++) {
            const float under = floor_at(fall->ground, t, at.x, at.z) + RISE_OVER - at.y;
            if (under > rise && under <= RISE_MOST) {
                rise = under;
            }
        }
    }
    return rise;
}

/* The description of the ragdoll with each body at its current place and speed. */
static int describe(const FighterFall *fall, size_t slot, MoTechRagdollJoint *joints) {
    const Pack_Fighter *source = fall->source;
    MoTechPose previous[MOTECH_RAGDOLL_MAX_JOINTS], current[MOTECH_RAGDOLL_MAX_JOINTS];
    const float rise = rise_of(fall);
    for (uint32_t i = 0; i < source->bone_count; i++) {
        const Pack_DollBone *bone = &source->bones[i];
        previous[i] = compose(fall->previous[bone->joint], bone->box);
        current[i] = compose(fall->current[bone->joint], bone->box);
        previous[i].position.y += rise;
        current[i].position.y += rise;
        joints[i] = (MoTechRagdollJoint){
            .bone = source->joints[bone->joint].name,
            .parent = bone->parent,
            .kind = bone->kind,
            .swing = bone->swing,
            .twist_min = bone->twist_min,
            .twist_max = bone->twist_max,
            .friction_torque = JOINT_FRICTION,
            .body = {.shape = MOTECH_SHAPE_BOX,
                     .motion = MOTECH_MOTION_FREE,
                     .size = bone->half,
                     .rotation = motech_quat_identity(),
                     .mass = bone->mass,
                     .friction = FRICTION,
                     .damping = DAMPING,
                     .spin_damping = SPIN_DAMPING,
                     .group = (uint16_t)(1u << slot),
                     .mask = (uint16_t)(1u << (DOLL_LIMIT + slot)),
                     .fast = 1}, /* a limb at full speed must not skip through the floor */
        };
        if (bone->parent >= 0) {
            joint_frames(source, bone, &joints[i]);
        }
    }
    const MoTechRagdollEntry entry = {previous, current, source->bone_count, fall->rate, SPIN_MOST};
    int status = motech_ragdoll_enter(&entry, joints, source->bone_count);
    if (status != MOTECH_OK) {
        return status;
    }
    const MoTechRagdollDesc desc = {joints, source->bone_count};
    return motech_ragdoll_validate(&desc);
}

/* Each joint of the skeleton follows the bone that carries it. */
static void seat_riders(FighterDoll *doll, const FighterFall *fall) {
    const Pack_Fighter *source = fall->source;
    uint32_t carriers[MOTECH_SKELETON_MAX_JOINTS];
    Pack_FighterCarriers(source, carriers);
    for (uint32_t j = 0; j < source->joint_count; j++) {
        const Pack_DollBone *ridden = &source->bones[carriers[j]];
        const MoTechPose body = compose(fall->current[ridden->joint], ridden->box);
        doll->riders[j] = (Rider){relative(body, fall->current[j]), carriers[j]};
    }
}

static int lay_ground(FighterDoll *doll, const MoTechLevelMesh *ground) {
    if (ground->triangle_count == 0) {
        return MOTECH_OK;
    }
    const MoTechPhysicsApi *api = doll->dolls->api;
    MoTechPhysicsWorld *world = doll->dolls->world;
    int status = api->mesh_create(world, ground, &doll->mesh);
    if (status != MOTECH_OK) {
        return status;
    }
    const MoTechBodyDesc body = {.shape = MOTECH_SHAPE_MESH,
                                 .motion = MOTECH_MOTION_FIXED,
                                 .mesh = doll->mesh,
                                 .rotation = motech_quat_identity(),
                                 .friction = FRICTION,
                                 .group = (uint16_t)(1u << (DOLL_LIMIT + doll->slot)),
                                 .mask = (uint16_t)(1u << doll->slot)};
    return api->body_create(world, &body, &doll->ground);
}

/* Takes out of the world what a ragdoll put in. The bones go first, then the ground body, then its
 * mesh. */
static void clear_doll(FighterDoll *doll) {
    const MoTechPhysicsApi *api = doll->dolls->api;
    MoTechPhysicsWorld *world = doll->dolls->world;
    if (doll->ragdoll != 0) {
        (void)api->ragdoll_destroy(world, doll->ragdoll);
    }
    if (doll->ground != 0) {
        (void)api->body_destroy(world, doll->ground);
    }
    if (doll->mesh != 0) {
        (void)api->mesh_destroy(world, doll->mesh);
    }
    free(doll);
}

int FighterDolls_Create(const MoTechPhysicsApi *api, FighterDolls **out) {
    if (out == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    int status = motech_physics_api_check(api);
    if (status != MOTECH_OK) {
        return status;
    }
    const uint32_t needed = MOTECH_PHYSICS_CAP_POSE_DRIVE | MOTECH_PHYSICS_CAP_LEVEL_MESH;
    if ((api->capabilities & needed) != needed) {
        return MOTECH_ERR_UNSUPPORTED;
    }
    FighterDolls *dolls = calloc(1, sizeof(*dolls));
    if (dolls == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    dolls->api = api;
    const MoTechPhysicsConfig config = {.table = MOTECH_TABLE_HEADER(MoTechPhysicsConfig),
                                        .tick_rate = WORLD_RATE,
                                        .gravity = {0.0f, -GRAVITY, 0.0f},
                                        .max_bodies = BODY_LIMIT,
                                        .max_ragdolls = DOLL_LIMIT,
                                        .threads = 1,
                                        .max_speed = SPEED_MOST,
                                        .max_spin = SPIN_MOST,
                                        .max_kick = KICK_MOST,
                                        .rest_speed = REST_SPEED,
                                        .rest_seconds = REST_SECONDS,
                                        .state_bytes = STATE_BYTES};
    status = api->world_create(api->self, &config, &dolls->world);
    if (status != MOTECH_OK) {
        free(dolls);
        return status;
    }
    *out = dolls;
    return MOTECH_OK;
}

void FighterDolls_Destroy(FighterDolls *dolls) {
    if (dolls == nullptr) {
        return;
    }
    for (size_t i = 0; i < DOLL_LIMIT; i++) {
        FighterDoll_End(dolls->slots[i]);
    }
    dolls->api->world_destroy(dolls->world);
    free(dolls);
}

int FighterDoll_Start(FighterDolls *dolls, const FighterFall *fall, FighterDoll **out) {
    if (dolls == nullptr || fall == nullptr || out == nullptr || fall->source == nullptr ||
        fall->previous == nullptr || fall->current == nullptr || fall->ground == nullptr ||
        !source_ok(fall->source)) {
        return MOTECH_ERR_INVALID;
    }
    size_t slot = 0;
    while (slot < DOLL_LIMIT && dolls->slots[slot] != nullptr) {
        slot++;
    }
    if (slot == DOLL_LIMIT) {
        return MOTECH_ERR_FULL;
    }
    MoTechRagdollJoint joints[MOTECH_RAGDOLL_MAX_JOINTS];
    int status = describe(fall, slot, joints);
    if (status != MOTECH_OK) {
        return status;
    }
    FighterDoll *doll = calloc(1, sizeof(*doll) + fall->source->joint_count * sizeof(Rider));
    if (doll == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    doll->dolls = dolls;
    doll->source = fall->source;
    doll->slot = slot;
    seat_riders(doll, fall);
    status = lay_ground(doll, fall->ground);
    if (status == MOTECH_OK) {
        const MoTechRagdollDesc desc = {joints, fall->source->bone_count};
        status = dolls->api->ragdoll_create(dolls->world, &desc, &doll->ragdoll);
    }
    if (status != MOTECH_OK) {
        clear_doll(doll);
        return status;
    }
    dolls->slots[slot] = doll;
    *out = doll;
    return MOTECH_OK;
}

void FighterDoll_End(FighterDoll *doll) {
    if (doll == nullptr) {
        return;
    }
    doll->dolls->slots[doll->slot] = nullptr;
    clear_doll(doll);
}

int FighterDoll_Drive(FighterDoll *doll, const MoTechQuat *turns, size_t joint_count, float share) {
    if (doll == nullptr || turns == nullptr || joint_count != doll->source->joint_count) {
        return MOTECH_ERR_INVALID;
    }
    const Pack_Fighter *source = doll->source;
    MoTechQuat whole[MOTECH_SKELETON_MAX_JOINTS]; /* each joint in the space of the model */
    for (size_t j = 0; j < joint_count; j++) {
        const int32_t parent = source->joints[j].parent;
        whole[j] =
            parent < 0 ? turns[j] : motech_quat_normalize(motech_quat_mul(whole[parent], turns[j]));
    }
    MoTechQuat targets[MOTECH_RAGDOLL_MAX_JOINTS];
    float strengths[MOTECH_RAGDOLL_MAX_JOINTS];
    for (uint32_t i = 0; i < source->bone_count; i++) {
        const Pack_DollBone *bone = &source->bones[i];
        targets[i] = motech_quat_identity(); /* the root has no joint */
        strengths[i] = bone->strength * share;
        if (bone->parent < 0) {
            continue;
        }
        const Pack_DollBone *parent = &source->bones[bone->parent];
        const MoTechQuat up = motech_quat_mul(whole[parent->joint], parent->box.rotation);
        const MoTechQuat down = motech_quat_mul(whole[bone->joint], bone->box.rotation);
        targets[i] = motech_quat_normalize(motech_quat_mul(motech_quat_inverse(up), down));
    }
    const MoTechRagdollDrive drive = {targets,     strengths,     source->bone_count,
                                      DRIVE_HERTZ, DRIVE_DAMPING, DRIVE_TORQUE};
    return doll->dolls->api->ragdoll_drive(doll->dolls->world, doll->ragdoll, &drive);
}

int FighterDolls_Step(FighterDolls *dolls, float seconds) {
    if (dolls == nullptr || !isfinite(seconds) || seconds < 0.0f) {
        return MOTECH_ERR_INVALID;
    }
    dolls->owed += seconds;
    while (dolls->owed >= STEP_SECONDS) {
        dolls->owed -= STEP_SECONDS;
        const int status = dolls->api->step(dolls->world);
        if (status != MOTECH_OK) {
            return status;
        }
    }
    return MOTECH_OK;
}

int FighterDoll_Joints(const FighterDoll *doll, MoTechPose *joints, size_t joint_count) {
    if (doll == nullptr || joints == nullptr || joint_count != doll->source->joint_count) {
        return MOTECH_ERR_INVALID;
    }
    MoTechPose bodies[MOTECH_RAGDOLL_MAX_JOINTS];
    const int status = doll->dolls->api->ragdoll_pose(doll->dolls->world, doll->ragdoll, bodies,
                                                      doll->source->bone_count);
    if (status != MOTECH_OK) {
        return status;
    }
    for (size_t j = 0; j < joint_count; j++) {
        joints[j] = compose(bodies[doll->riders[j].bone], doll->riders[j].offset);
    }
    return MOTECH_OK;
}
