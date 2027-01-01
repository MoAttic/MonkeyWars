/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file fighter_doll.c
 * @brief The ragdolls of fallen fighters. Each bone of a doll is the box around the skin it carries.
 * A limb that got through the ground is put back over it.
 * The joints are bound as the fighter stands straight, so no pose of rest or of death gives a limb a reach
 * that a body does not have. All bones are in one collision group and the level is in another. The
 * level lies in square columns, and each is laid once something comes near it.
 */
#include "fighter/fighter_doll.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_doll.h"
#include "fighter/doll_touch.h"
#include "fighter/ragdoll_handoff.h"
#include "motech/animation.h"
#include "motech/ragdoll.h"
#include "motech/ragdoll_anatomy.h"
#include "motech/status.h"

enum { CELLS_MOST = 1024, BODY_LIMIT = 4096 };
/* The parts of a split fighter have a group of their own, so no ray that looks for a ragdoll finds one. */
constexpr uint16_t GROUP_DOLL = 1u, GROUP_LEVEL = 2u, GROUP_PART = 4u;
/* The ground has no thickness and a shin turns fast, so with 60 steps in a second limbs swing through it. */
constexpr uint32_t STEPS = 240;
constexpr double STEP_SECONDS = 1.0 / STEPS;
/* A pile of bodies on uneven ground takes most of a tick on one thread. The world gives the same bits for any number, and wakes
 * the others only for a pile. */
constexpr uint32_t STEP_THREADS = 4;
constexpr MoTechTickRate WORLD_RATE = {STEPS, MOTECH_NS_PER_SECOND};
constexpr float CELL_SIDE = 8.0f;      /* metres */
constexpr float LEVEL_REACH = 1000.0f; /* metres from the origin. No level is that large */
constexpr float CELL_NEAR = 2.5f;      /* farther than a limb at full speed gets in a built frame */
/* A column without level is asked for again after a second: the game may load that part later. */
constexpr uint64_t CELL_AGAIN = STEPS;
constexpr float RISE_REACH = 3.0f; /* metres around the root that are searched for the floor */
constexpr float RISE_MOST = 0.3f;  /* metres. Ground higher than that is a ledge and not the floor */
constexpr float RISE_OVER = 0.02f; /* how far over the ground the middle of a part starts */
constexpr float WAKE_REACH = 6.0f; /* metres between the hips of two bodies that may touch, both as large as any */
constexpr float WAY_LEAST = 0.0001f; /* metres. A shorter way crosses nothing */
constexpr float GRAVITY = 9.81f;
constexpr float SPEED_MOST = 50.0f;
constexpr float SPIN_MOST = 40.0f;
constexpr float KICK_MOST = 20.0f;
constexpr float REST_SPEED = 0.05f;
constexpr float REST_SECONDS = 1.0f;
constexpr size_t STATE_BYTES = 4u << 20u;
constexpr float FRICTION = 0.8f;
/* A fallen body is heavy: little drag holds it in the air, and its limbs soon stop swinging. */
constexpr float DAMPING = 0.02f;
constexpr float SPIN_DAMPING = 0.6f;
constexpr float JOINT_FRICTION = 0.25f; /* newton metres for each kilogram of the limb that the joint turns */
constexpr float TRUNK_REACH = 0.7f;     /* of the reach of a living spine, neck or collar bone. Nothing there flops */
constexpr float CORE_WEIGHT = 1.25f;    /* how the hips and the spine weigh against the pack, before the whole is kept */
constexpr float END_WEIGHT = 0.8f;      /* the same for a hand, a foot and a tail */
constexpr float TOPPLE = 0.5f;        /* metres in a second that the head of a dying body gets, and its feet none */
constexpr float LIGHT_MOST = 1.15f;   /* how much faster than the nominal fighter a light one flies */
constexpr float LIFT_SHARE = 0.7f;    /* of the upward part of a push or a blast */
constexpr float STRUCK_SHARE = 0.35f; /* of a push, on top of it at the bone it struck */
constexpr float SHOT_MASS = 12.0f;    /* kilograms of the fighter that take a shot at the bone */
constexpr float PART_SIDE = 0.02f;   /* metres, the least half side of a part of a split fighter */
constexpr float PART_BOUNCE = 0.35f;
constexpr float PART_DAMPING = 0.05f;
constexpr float PART_SPIN_DAMPING = 0.2f;
/* How long the death animation takes to let go, from its release on. */
constexpr float EASE_SECONDS = 0.6f;
/* The motors stay under a tenth of a second behind the animation, and their torque lifts the chest with the head and
 * both arms. The ticks of a death come from the rate of each fall. */
static const MoTechCharacterBlendConfig BLEND = {.flinch_ticks = 1,
                                                 .flinch_strength = 0.0f,
                                                 .hertz = 10.0f,
                                                 .damping_ratio = 1.0f,
                                                 .max_torque = 200.0f};
static const RagdollHandoffConfig HANDOFF = {.follow_rate = 15.0f, /* a gap is gone in 0.2 seconds */
                                             .climb_most = 3.0f,
                                             .spin_most = 12.0f,
                                             .drag = 3.0f, /* it slides like one who braces */
                                             .launch_speed = 1.0f,
                                             .gravity = GRAVITY,
                                             .lean = 5.0f, /* as on ground that slopes by 27 degrees. It slides at 39 */
                                             .lean_seconds = 4.0f,
                                             .lean_below = 1.0f,
                                             .lies_below = 0.2f}; /* an arm over the chest is no higher */
constexpr float GROUND_BELOW = 0.4f; /* metres under its feet where a held body still finds ground */
constexpr float STANDING_LEAST = 1.0f; /* metres, for one that died low */
constexpr float FLOOR_LEAST = 0.7f; /* the height of the normal of a floor. A steeper face is a wall */
constexpr float CLEAR_SPEED = 3.0f; /* metres in a second that a body leaves a wall it died in at */
constexpr float SLID_LEAST = 0.01f; /* metres. A body that slid less still is where its animation has it */
constexpr float STANDS_WITHIN = 0.1f; /* metres over the ground of its animation where a limb still stands on it */

/* A joint of the skeleton rides on the body of one bone. */
typedef struct Rider {
    MoTechPose offset; /* in the space of that body */
    uint32_t bone;
} Rider;

/* A body that still plays its death animation. */
typedef struct Held {
    bool on;
    uint32_t frames;       /* built frames it played */
    MoTechVec3 slide;      /* the level speed that pushes gave it */
    MoTechVec3 slid;       /* how far that and the walls took it from the animation */
    float sunk;            /* metres that its trunk may still be in a wall. It died in it that deep */
    MoTechVec3 given[MOTECH_RAGDOLL_MAX_JOINTS]; /* the speed each bone was placed with */
    MoTechPose before[MOTECH_SKELETON_MAX_JOINTS], now[MOTECH_SKELETON_MAX_JOINTS]; /* the joints in the world */
} Held;

struct FighterDoll {
    FighterDolls *dolls;
    const Pack_Fighter *source;
    size_t slot;
    MoTechRagdollId ragdoll;
    MoTechBodyId bodies[MOTECH_RAGDOLL_MAX_JOINTS];
    MoTechVec3 anchors[MOTECH_RAGDOLL_MAX_JOINTS]; /* the joint that each body turns about, in its own space */
    int32_t parents[MOTECH_RAGDOLL_MAX_JOINTS];
    float mass;
    float masses[MOTECH_RAGDOLL_MAX_JOINTS]; /* of each bone, as its body has it. They add up to mass */
    MoTechCharacterBlend blend;
    MoTechCharacterBlendConfig blending;
    RagdollHandoff handoff;
    Held held;
    MoTechTickRate rate;
    const MoTechDeathProfile *marks; /* FighterFall.marks */
    uint32_t clip;                   /* FighterFall.clip */
    float frame;    /* seconds of a built frame */
    MoTechVec3 led; /* where the last animation had the root */
    float standing; /* how far the highest limb was over the ground in the first one */
    MoTechVec3 died; /* where the root was then */
    /* A place of the body on the open side of the level. While the animation holds it that is the joint of its hips, which stays
     * with the fighter that no wall lets in. The middle of the box of the hips may lie far behind it, with a tail or a cloak in it. */
    MoTechVec3 outside;
    bool driven;    /* there was one */
    bool freed;     /* the animation holds its root no more */
    bool rests;
    Rider riders[]; /* one for each joint */
};

/* One square column of the level. An empty one has no body. */
typedef struct Cell {
    int32_t x, z;
    MoTechMeshId mesh;
    MoTechBodyId body;
    uint64_t asked; /* the step it was last filled at */
} Cell;

struct FighterDolls {
    const MoTechPhysicsApi *api;
    MoTechPhysicsWorld *world;
    FighterGround ground;
    double owed; /* seconds not yet stepped */
    uint64_t steps;
    FighterDoll *slots[FIGHTER_DOLLS_MOST];
    Cell cells[CELLS_MOST];
    size_t cell_count;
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

static bool source_ok(const Pack_Fighter *source) {
    const bool bones = source->bone_count > 0 && source->bone_count <= MOTECH_RAGDOLL_MAX_JOINTS;
    const bool joints = source->joint_count > 0 && source->joint_count <= MOTECH_SKELETON_MAX_JOINTS;
    if (!bones || !joints || source->stance == nullptr) {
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
static float rise_of(const FighterDolls *dolls, const FighterFall *fall) {
    const MoTechVec3 at = fall->current[fall->source->bones[0].joint].position;
    const float low[3] = {at.x - RISE_REACH, at.y - RISE_REACH, at.z - RISE_REACH};
    const float high[3] = {at.x + RISE_REACH, at.y + RISE_REACH, at.z + RISE_REACH};
    MoTechLevelMesh ground;
    if (!dolls->ground(low, high, &ground)) {
        return 0.0f;
    }
    float rise = 0.0f;
    for (uint32_t i = 0; i < fall->source->bone_count; i++) {
        const Pack_DollBone *bone = &fall->source->bones[i];
        const MoTechVec3 middle = compose(fall->current[bone->joint], bone->box).position;
        for (uint32_t t = 0; t < ground.triangle_count; t++) {
            const float under = floor_at(&ground, t, middle.x, middle.z) + RISE_OVER - middle.y;
            if (under > rise && under <= RISE_MOST) {
                rise = under;
            }
        }
    }
    return rise;
}

/* How the weight of a bone counts against what its pack says. */
static float weight_of_bone(const Pack_DollBone *bone) {
    if (bone->parent < 0) {
        return CORE_WEIGHT;
    }
    switch (bone->anatomy) {
    case MOTECH_ANATOMY_SPINE:
        return CORE_WEIGHT;
    case MOTECH_ANATOMY_WRIST:
    case MOTECH_ANATOMY_ANKLE:
    case MOTECH_ANATOMY_TAIL:
        return END_WEIGHT;
    default:
        return 1.0f;
    }
}

/* Moves the weight of a fighter towards its trunk and keeps the whole. Each joint resists by the weight it turns. */
static void weigh(const Pack_Fighter *source, MoTechRagdollJoint *joints) {
    float packed = 0.0f, shaped = 0.0f;
    for (uint32_t i = 0; i < source->bone_count; i++) {
        packed += source->bones[i].mass;
        shaped += source->bones[i].mass * weight_of_bone(&source->bones[i]);
    }
    for (uint32_t i = 0; i < source->bone_count; i++) {
        const float mass = source->bones[i].mass * weight_of_bone(&source->bones[i]) * packed / shaped;
        joints[i].body.mass = mass;
        joints[i].friction_torque = mass * JOINT_FRICTION;
    }
}

/* Takes from the reach of a joint of the trunk. The straight limb stays within it. */
static void brace(uint32_t anatomy, MoTechRagdollJoint *joint) {
    const bool trunk = anatomy == MOTECH_ANATOMY_SPINE || anatomy == MOTECH_ANATOMY_NECK ||
                       anatomy == MOTECH_ANATOMY_CLAVICLE;
    if (!trunk) {
        return;
    }
    joint->bend_min *= TRUNK_REACH;
    joint->bend_max *= TRUNK_REACH;
    joint->side_min *= TRUNK_REACH;
    joint->side_max *= TRUNK_REACH;
    joint->twist *= TRUNK_REACH;
}

/* The description of the ragdoll with each body at its current place and speed. */
static int describe(const FighterDolls *dolls, const FighterFall *fall, MoTechRagdollJoint *joints) {
    const Pack_Fighter *source = fall->source;
    MoTechPose previous[MOTECH_RAGDOLL_MAX_JOINTS], current[MOTECH_RAGDOLL_MAX_JOINTS];
    const float rise = rise_of(dolls, fall);
    for (uint32_t i = 0; i < source->bone_count; i++) {
        const Pack_DollBone *bone = &source->bones[i];
        previous[i] = compose(fall->previous[bone->joint], bone->box);
        current[i] = compose(fall->current[bone->joint], bone->box);
        previous[i].position.y += rise;
        current[i].position.y += rise;
        joints[i] = (MoTechRagdollJoint){
            .bone = source->joints[bone->joint].name,
            .parent = bone->parent,
            .body = {.shape = MOTECH_SHAPE_BOX,
                     .motion = MOTECH_MOTION_FREE,
                     .size = bone->half,
                     .rotation = motech_quat_identity(),
                     .friction = FRICTION,
                     .damping = DAMPING,
                     .spin_damping = SPIN_DAMPING,
                     .group = GROUP_DOLL,
                     .mask = (uint16_t)((uint32_t)GROUP_DOLL | GROUP_LEVEL),
                     .fast = 1}, /* a limb at full speed must not skip through the floor */
        };
        if (bone->parent < 0) {
            continue;
        }
        int bound = Pack_DollBind(source, i, &joints[i]);
        if (bound == MOTECH_OK) { /* the roll of a limb in this pose does not snap back */
            bound = motech_joint_settle(&current[bone->parent], &current[i], &joints[i]);
        }
        if (bound != MOTECH_OK) {
            return bound;
        }
        brace(bone->anatomy, &joints[i]);
        /* the joint is where the limb is now, since not every limb turns about its own joint in an animation */
        const MoTechVec3 anchor = compose(current[i], joints[i].child_frame).position;
        joints[i].parent_frame.position = relative(current[bone->parent], (MoTechPose){anchor, motech_quat_identity()}).position;
    }
    weigh(source, joints);
    const MoTechRagdollEntry entry ={previous, current, source->bone_count, fall->rate, SPIN_MOST};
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

/* Puts the level of a column into the world, if there is any. */
static int fill_cell(FighterDolls *dolls, Cell *cell) {
    const float low[3] = {(float)cell->x * CELL_SIDE, -LEVEL_REACH, (float)cell->z * CELL_SIDE};
    const float high[3] = {low[0] + CELL_SIDE, LEVEL_REACH, low[2] + CELL_SIDE};
    MoTechLevelMesh ground;
    cell->asked = dolls->steps;
    if (!dolls->ground(low, high, &ground)) {
        return MOTECH_OK;
    }
    int status = dolls->api->mesh_create(dolls->world, &ground, &cell->mesh);
    if (status != MOTECH_OK) {
        return status;
    }
    const MoTechBodyDesc body = {.shape = MOTECH_SHAPE_MESH,
                                 .motion = MOTECH_MOTION_FIXED,
                                 .mesh = cell->mesh,
                                 .rotation = motech_quat_identity(),
                                 .friction = FRICTION,
                                 .group = GROUP_LEVEL,
                                 .mask = (uint16_t)((uint32_t)GROUP_DOLL | GROUP_PART)};
    status = dolls->api->body_create(dolls->world, &body, &cell->body);
    if (status != MOTECH_OK) {
        (void)dolls->api->mesh_destroy(dolls->world, cell->mesh);
        cell->mesh = 0;
        cell->body = 0;
    }
    return status;
}

static int lay_cell(FighterDolls *dolls, int32_t x, int32_t z) {
    for (size_t i = 0; i < dolls->cell_count; i++) {
        Cell *cell = &dolls->cells[i];
        if (cell->x == x && cell->z == z) {
            const bool ask = cell->body == 0 && dolls->steps - cell->asked >= CELL_AGAIN;
            return ask ? fill_cell(dolls, cell) : MOTECH_OK;
        }
    }
    if (dolls->cell_count == CELLS_MOST) {
        return MOTECH_ERR_FULL;
    }
    Cell *cell = &dolls->cells[dolls->cell_count++];
    *cell = (Cell){.x = x, .z = z};
    return fill_cell(dolls, cell);
}

int FighterDolls_Near(FighterDolls *dolls, MoTechVec3 place, float reach) {
    const bool near = reach >= 0.0f && reach <= CELL_SIDE;
    if (dolls == nullptr || !(motech_vec3_largest(place) < LEVEL_REACH) || !near) {
        return MOTECH_ERR_INVALID;
    }
    const int32_t left = (int32_t)(floorf((place.x - reach) / CELL_SIDE));
    const int32_t right = (int32_t)(floorf((place.x + reach) / CELL_SIDE));
    const int32_t back = (int32_t)(floorf((place.z - reach) / CELL_SIDE));
    const int32_t front = (int32_t)(floorf((place.z + reach) / CELL_SIDE));
    for (int32_t z = back; z <= front; z++) {
        for (int32_t x = left; x <= right; x++) {
            const int status = lay_cell(dolls, x, z);
            if (status != MOTECH_OK) {
                return status;
            }
        }
    }
    return MOTECH_OK;
}

MoTechCharacterWorld FighterDolls_World(const FighterDolls *dolls) {
    return (MoTechCharacterWorld){dolls->api, dolls->world};
}

uint32_t FighterDolls_LevelGroup(void) {
    return GROUP_LEVEL;
}

MoTechBodyDesc FighterDolls_PartBody(void) {
    return (MoTechBodyDesc){.shape = MOTECH_SHAPE_BOX,
                            .motion = MOTECH_MOTION_FREE,
                            .size = {PART_SIDE, PART_SIDE, PART_SIDE},
                            .rotation = motech_quat_identity(),
                            .mass = FIGHTER_NOMINAL_MASS,
                            .friction = FRICTION,
                            .bounce = PART_BOUNCE,
                            .damping = PART_DAMPING,
                            .spin_damping = PART_SPIN_DAMPING,
                            .group = GROUP_PART,
                            .mask = GROUP_LEVEL,
                            .fast = 1};
}

int FighterDolls_Create(const MoTechPhysicsApi *api, FighterGround ground, FighterDolls **out) {
    if (ground == nullptr || out == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    int status = motech_physics_api_check(api);
    if (status != MOTECH_OK) {
        return status;
    }
    const uint32_t needed = MOTECH_PHYSICS_CAP_RAGDOLL | MOTECH_PHYSICS_CAP_POSE_DRIVE |
                            MOTECH_PHYSICS_CAP_LEVEL_MESH | MOTECH_PHYSICS_CAP_OWN_CONTACTS;
    if ((api->capabilities & needed) != needed) {
        return MOTECH_ERR_UNSUPPORTED;
    }
    FighterDolls *dolls = calloc(1, sizeof(*dolls));
    if (dolls == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    dolls->api = api;
    dolls->ground = ground;
    const MoTechPhysicsConfig config = {.table = MOTECH_TABLE_HEADER(MoTechPhysicsConfig),
                                        .tick_rate = WORLD_RATE,
                                        .gravity = {0.0f, -GRAVITY, 0.0f},
                                        .max_bodies = BODY_LIMIT,
                                        .max_ragdolls = FIGHTER_DOLLS_MOST,
                                        .threads = STEP_THREADS,
                                        .max_speed = SPEED_MOST,
                                        .max_spin = SPIN_MOST,
                                        .max_kick = KICK_MOST,
                                        .rest_speed = REST_SPEED,
                                        .rest_seconds = REST_SECONDS,
                                        .state_bytes = STATE_BYTES,
                                        .collision_steps = (60 + STEPS - 1) / STEPS};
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
    for (size_t i = 0; i < FIGHTER_DOLLS_MOST; i++) {
        FighterDoll_End(dolls->slots[i]);
    }
    for (size_t i = 0; i < dolls->cell_count; i++) {
        if (dolls->cells[i].body != 0) {
            (void)dolls->api->body_destroy(dolls->world, dolls->cells[i].body);
            (void)dolls->api->mesh_destroy(dolls->world, dolls->cells[i].mesh);
        }
    }
    dolls->api->world_destroy(dolls->world);
    free(dolls);
}

/* The bone whose middle is nearest to a place. */
static uint32_t bone_at(const FighterFall *fall, MoTechVec3 place) {
    uint32_t nearest = 0;
    float least = INFINITY;
    for (uint32_t i = 0; i < fall->source->bone_count; i++) {
        const Pack_DollBone *bone = &fall->source->bones[i];
        const MoTechVec3 middle = compose(fall->current[bone->joint], bone->box).position;
        const float away = motech_vec3_length(motech_vec3_sub(middle, place));
        if (away < least) {
            least = away;
            nearest = i;
        }
    }
    return nearest;
}

/* Starts the blend out of the death animation, with the struck limb. */
static int start_blend(FighterDoll *doll, const FighterFall *fall) {
    for (uint32_t i = 0; i < doll->source->bone_count; i++) {
        doll->parents[i] = doll->source->bones[i].parent;
    }
    const int status = motech_character_blend_init(&doll->blend, 1);
    if (status != MOTECH_OK) {
        return status;
    }
    const MoTechCharacterRig rig = {doll->parents, doll->source->bone_count};
    /* every bone hangs on the root, so a hit there struck no limb and the whole body keeps its time */
    const uint32_t bone = fall->struck != nullptr ? bone_at(fall, *fall->struck) : 0;
    const int32_t struck = bone != 0 ? (int32_t)bone : -1;
    const int killed = motech_character_blend_kill(&doll->blend, &rig, struck);
    return killed < 0 ? killed : MOTECH_OK;
}

/* The level way a dying body topples: on along its steps, or the way it faces when it stood still. */
static MoTechVec3 topple_of(const MoTechBodyDesc *root) {
    const MoTechVec3 front = motech_quat_rotate(root->rotation, motech_vec3(0.0f, 0.0f, 1.0f));
    const MoTechVec3 side = motech_quat_rotate(root->rotation, motech_vec3(1.0f, 0.0f, 0.0f));
    const MoTechVec3 ways[] = {root->velocity, front, side}; /* the front and the side are never both upright */
    MoTechVec3 way = {0.0f, 0.0f, 0.0f};
    for (size_t i = 0; i < sizeof(ways) / sizeof(ways[0]) && motech_vec3_length(way) < TOPPLE; i++) {
        way = motech_vec3(ways[i].x, 0.0f, ways[i].z);
    }
    return motech_vec3_scale(motech_vec3_normalize(way), TOPPLE);
}

/* Lets a new ragdoll go with the speed the fighter had and a push that topples it. */
static int release(FighterDoll *doll, const MoTechRagdollJoint *joints) {
    MoTechPose places[MOTECH_RAGDOLL_MAX_JOINTS];
    for (uint32_t i = 0; i < doll->source->bone_count; i++) {
        places[i] = (MoTechPose){joints[i].body.position, joints[i].body.rotation};
    }
    const MoTechCharacterRig rig = {doll->parents, doll->source->bone_count};
    const MoTechCharacterFrame frame = {
        .rig = &rig, .config = &doll->blending, .blend = &doll->blend, .animation = places};
    const MoTechCharacterWorld world = FighterDolls_World(doll->dolls);
    const MoTechCharacterRelease release = {.bones = doll->bodies,
                                            .count = doll->source->bone_count,
                                            .velocity = joints[0].body.velocity,
                                            .topple = topple_of(&joints[0].body),
                                            .up = {0.0f, 1.0f, 0.0f}};
    const int released = motech_character_blend_release(&frame, &world, &release);
    return released < 0 ? released : MOTECH_OK;
}

/* Puts the ragdoll into the world, finds the body of each bone and tells the physics which of them stop at each other. */
static int enter_world(FighterDoll *doll, const MoTechRagdollJoint *joints) {
    const FighterDolls *dolls = doll->dolls;
    const MoTechRagdollDesc desc = {joints, doll->source->bone_count};
    DollBox boxes[MOTECH_RAGDOLL_MAX_JOINTS];
    uint64_t touches[MOTECH_RAGDOLL_MAX_JOINTS];
    int status = dolls->api->ragdoll_create(dolls->world, &desc, &doll->ragdoll);
    doll->mass = 0.0f;
    for (uint32_t i = 0; i < doll->source->bone_count; i++) {
        doll->masses[i] = joints[i].body.mass;
        doll->mass += joints[i].body.mass;
    }
    for (uint32_t i = 0; status == MOTECH_OK && i < doll->source->bone_count; i++) {
        status = dolls->api->ragdoll_bone(dolls->world, doll->ragdoll, joints[i].bone, &doll->bodies[i]);
        doll->anchors[i] = joints[i].child_frame.position;
        boxes[i] = (DollBox){{joints[i].body.position, joints[i].body.rotation}, joints[i].body.size, joints[i].parent};
    }
    if (status != MOTECH_OK) {
        return status;
    }
    DollTouch_List(boxes, doll->source->bone_count, touches);
    return dolls->api->ragdoll_contacts(dolls->world, doll->ragdoll, touches, doll->source->bone_count);
}

/* The joint of the hips. */
static MoTechVec3 hips_of(const FighterDoll *doll, const MoTechPose *joints) {
    return joints[doll->source->bones[0].joint].position;
}

/* Starts the ragdoll, lays the level under it and notes the speed of each bone, so a push stands out. */
static int make_doll(FighterDoll *doll, const FighterFall *fall, const MoTechRagdollJoint *joints) {
    FighterDolls *dolls = doll->dolls;
    doll->outside = hips_of(doll, fall->current);
    int status = start_blend(doll, fall);
    if (status == MOTECH_OK) {
        status = enter_world(doll, joints);
    }
    if (status == MOTECH_OK) {
        status = release(doll, joints);
    }
    for (uint32_t i = 0; status == MOTECH_OK && i < doll->source->bone_count; i++) {
        MoTechBodyState state;
        status = dolls->api->body_state(dolls->world, doll->bodies[i], &state);
        doll->held.given[i] = state.velocity;
    }
    return status == MOTECH_OK ? FighterDolls_Near(dolls, joints[0].body.position, CELL_NEAR)
                               : status;
}

static bool fall_ok(const FighterFall *fall) {
    if (fall->source == nullptr || fall->previous == nullptr || fall->current == nullptr) {
        return false;
    }
    uint32_t release = 0;
    return motech_death_release_ticks(fall->marks, fall->clip, fall->rate, &release) == MOTECH_OK &&
           source_ok(fall->source);
}

/* Notes which clip a fall plays and how the ragdoll leaves it after its release. The limb that was struck leaves it after
 * half of that time. */
static void time_release(FighterDoll *doll, const FighterFall *fall) {
    const uint32_t ticks = (uint32_t)lroundf(EASE_SECONDS / doll->frame);
    doll->marks = fall->marks;
    doll->clip = fall->clip;
    doll->blending = BLEND;
    doll->blending.death_ticks = ticks > 2 ? ticks : 2;
    doll->blending.death_limb_ticks = doll->blending.death_ticks / 2;
}

int FighterDoll_Start(FighterDolls *dolls, const FighterFall *fall, FighterDoll **out) {
    if (dolls == nullptr || fall == nullptr || out == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    if (!fall_ok(fall)) {
        return MOTECH_ERR_INVALID;
    }
    size_t slot = 0;
    while (slot < FIGHTER_DOLLS_MOST && dolls->slots[slot] != nullptr) {
        slot++;
    }
    if (slot == FIGHTER_DOLLS_MOST) {
        return MOTECH_ERR_FULL;
    }
    MoTechRagdollJoint joints[MOTECH_RAGDOLL_MAX_JOINTS];
    int status = describe(dolls, fall, joints);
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
    doll->rate = fall->rate;
    doll->frame = (float)(1.0 / motech_tick_rate_hz(fall->rate));
    time_release(doll, fall);
    seat_riders(doll, fall);
    dolls->slots[slot] = doll;
    status = make_doll(doll, fall, joints);
    if (status != MOTECH_OK) {
        FighterDoll_End(doll);
        return status;
    }
    *out = doll;
    return MOTECH_OK;
}

/* Wakes the bodies near one that goes. The physics lets them sleep on, and what lay on it would hang in the air for good. */
static void wake_around(const FighterDoll *gone) {
    const FighterDolls *dolls = gone->dolls;
    MoTechBodyState root, other;
    if (dolls->api->body_state(dolls->world, gone->bodies[0], &root) != MOTECH_OK) {
        return; /* it never got into the world */
    }
    for (size_t i = 0; i < FIGHTER_DOLLS_MOST; i++) {
        FighterDoll *doll = dolls->slots[i];
        if (doll == nullptr || dolls->api->body_state(dolls->world, doll->bodies[0], &other) != MOTECH_OK) {
            continue;
        }
        if (motech_vec3_length(motech_vec3_sub(other.position, root.position)) < WAKE_REACH) {
            other.resting = 0; /* a body that is set awake wakes the rest through its joints */
            doll->rests = dolls->api->body_set_state(dolls->world, doll->bodies[0], &other) != MOTECH_OK && doll->rests;
        }
    }
}

void FighterDoll_End(FighterDoll *doll) {
    if (doll == nullptr) {
        return;
    }
    doll->dolls->slots[doll->slot] = nullptr;
    wake_around(doll);
    if (doll->ragdoll != 0) {
        (void)doll->dolls->api->ragdoll_destroy(doll->dolls->world, doll->ragdoll);
    }
    free(doll);
}

bool FighterDoll_Limp(const FighterDoll *doll) {
    return motech_character_blend_active(&doll->blend, &doll->blending) != 1;
}

bool FighterDoll_Rests(const FighterDoll *doll) {
    return doll->rests;
}

/* The turn of each bone in the space of its parent bone, from the places of the joints. */
static void bone_turns(const Pack_Fighter *source, const MoTechPose *animation, MoTechQuat *targets) {
    for (uint32_t i = 0; i < source->bone_count; i++) {
        const Pack_DollBone *bone = &source->bones[i];
        targets[i] = motech_quat_identity(); /* the root has no joint */
        if (bone->parent < 0) {
            continue;
        }
        const Pack_DollBone *parent = &source->bones[bone->parent];
        const MoTechPose up = compose(animation[parent->joint], parent->box);
        const MoTechPose down = compose(animation[bone->joint], bone->box);
        targets[i] = relative(up, down).rotation;
    }
}

/* The lowest place of the box of a bone. */
static float lowest_of(const Pack_DollBone *bone, MoTechPose box) {
    const MoTechVec3 up = motech_quat_rotate(motech_quat_inverse(box.rotation), motech_vec3(0.0f, 1.0f, 0.0f));
    return box.position.y - fabsf(up.x) * bone->half.x - fabsf(up.y) * bone->half.y - fabsf(up.z) * bone->half.z;
}

/* How far the highest limb of an animation is over its ground. */
static float highest_limb(const Pack_Fighter *source, const MoTechPose *animation) {
    float highest = STANDING_LEAST;
    for (uint32_t i = 0; i < source->bone_count; i++) {
        const Pack_DollBone *bone = &source->bones[i];
        highest = fmaxf(highest, lowest_of(bone, compose(animation[bone->joint], bone->box)));
    }
    return highest;
}

/* Marks the bones that carry the body in an animation: each that stands on the ground and all from there up to the root.
 * False when nothing stands, so nothing carries it. */
static bool find_bearing(const Pack_Fighter *source, const MoTechPose *animation, bool *bears) {
    bool stands = false;
    for (uint32_t i = source->bone_count; i-- > 0;) { /* a parent stands before its bones */
        const Pack_DollBone *bone = &source->bones[i];
        bears[i] = bears[i] || lowest_of(bone, compose(animation[bone->joint], bone->box)) <= STANDS_WITHIN;
        if (bears[i] && bone->parent >= 0) {
            bears[bone->parent] = true;
        }
        stands = stands || bears[i];
    }
    return stands;
}

/* Moves and turns the whole body about its root: each bone gets its share of both velocities. */
static int kick_all(const FighterDoll *doll, MoTechVec3 middle, const RagdollHandoffKick *kick) {
    const MoTechPhysicsApi *api = doll->dolls->api;
    for (uint32_t i = 0; i < doll->source->bone_count; i++) {
        MoTechBodyState state;
        int status = api->body_state(doll->dolls->world, doll->bodies[i], &state);
        if (status != MOTECH_OK) {
            return status;
        }
        const MoTechVec3 arm = motech_vec3_sub(state.position, middle);
        const MoTechVec3 swung = motech_vec3_cross(kick->spin, arm);
        state.velocity = motech_vec3_add(state.velocity, motech_vec3_add(kick->velocity, swung));
        state.spin = motech_vec3_add(state.spin, kick->spin);
        state.resting = 0; /* a body that is moved is awake */
        status = api->body_set_state(doll->dolls->world, doll->bodies[i], &state);
        if (status != MOTECH_OK) {
            return status;
        }
    }
    return MOTECH_OK;
}

/* Carries the ragdoll along the root of the animation, over the ground that lies under it now. An animation that stands on
 * nothing carries nobody. */
static int carry(FighterDoll *doll, const MoTechPose *animation, MoTechVec3 feet, bool stands, float share) {
    const FighterDolls *dolls = doll->dolls;
    const Pack_DollBone *bone = &doll->source->bones[0];
    const MoTechPose wanted = compose(animation[bone->joint], bone->box);
    MoTechBodyState root;
    int status = dolls->api->body_state(dolls->world, doll->bodies[0], &root);
    if (status != MOTECH_OK) {
        return status;
    }
    const float reach = fmaxf(wanted.position.y, 0.0f) + GROUND_BELOW;
    const MoTechRay down = {root.position, {0.0f, -1.0f, 0.0f}, reach, GROUP_LEVEL};
    MoTechRayHit ground = {0};
    const int found = dolls->api->raycast(dolls->world, &down, &ground);
    if (found < 0) {
        return found;
    }
    RagdollHandoffGoal goal = {.rotation = wanted.rotation,
                               .height = ground.point.y + wanted.position.y,
                               .grounded = stands && found == 1};
    const MoTechVec3 at = motech_vec3_add(wanted.position, feet);
    goal.lead = motech_vec3_scale(motech_vec3_sub(at, doll->led), 1.0f / doll->frame);
    doll->led = at;
    RagdollHandoffKick kick;
    status = RagdollHandoff_Step(&doll->handoff, &HANDOFF, &goal, &root, share, doll->frame, &kick);
    return status != MOTECH_OK ? status : kick_all(doll, root.position, &kick);
}

/* The first face of the level between two places, 1 when the way goes into it from outside and 0 for none. */
static int way_in(const FighterDolls *dolls, MoTechVec3 from, MoTechVec3 to, MoTechRayHit *out) {
    const MoTechVec3 way = motech_vec3_sub(to, from);
    const float length = motech_vec3_length(way);
    if (length < WAY_LEAST) {
        return 0;
    }
    const MoTechRay ray = {from, motech_vec3_normalize(way), length, GROUP_LEVEL};
    const int found = dolls->api->raycast(dolls->world, &ray, out);
    return found == 1 && motech_vec3_dot(out->normal, way) >= 0.0f ? 0 : found;
}

/* A vector no longer than a length. */
static MoTechVec3 shortened(MoTechVec3 v, float most) {
    const float length = motech_vec3_length(v);
    return length > most ? motech_vec3_scale(v, most / length) : v;
}

/* ---- the animation before its release ---- */

/* Puts each bone where the animation has it, with the speed it moves there. */
static int place_bodies(FighterDoll *doll) {
    const FighterDolls *dolls = doll->dolls;
    Held *held = &doll->held;
    for (uint32_t i = 0; i < doll->source->bone_count; i++) {
        const Pack_DollBone *bone = &doll->source->bones[i];
        const MoTechPose now = compose(held->now[bone->joint], bone->box);
        const MoTechPose before = compose(held->before[bone->joint], bone->box);
        MoTechBodyState state;
        int status = dolls->api->body_state(dolls->world, doll->bodies[i], &state);
        if (status != MOTECH_OK) {
            return status;
        }
        state.position = now.position;
        state.rotation = now.rotation;
        state.velocity = motech_vec3_scale(motech_vec3_sub(now.position, before.position), 1.0f / doll->frame);
        state.velocity = shortened(state.velocity, SPEED_MOST);
        state.spin = motech_vec3(0.0f, 0.0f, 0.0f);
        state.resting = 0;
        held->given[i] = state.velocity;
        status = dolls->api->body_set_state(dolls->world, doll->bodies[i], &state);
        if (status != MOTECH_OK) {
            return status;
        }
    }
    doll->outside = hips_of(doll, held->now);
    return MOTECH_OK;
}

/* What pushes gave each bone since the animation placed it, and what that is for the whole body. */
static int read_shoves(const FighterDoll *doll, MoTechVec3 *shoves, MoTechVec3 *whole) {
    *whole = motech_vec3(0.0f, 0.0f, 0.0f);
    for (uint32_t i = 0; i < doll->source->bone_count; i++) {
        MoTechBodyState state;
        const int status = doll->dolls->api->body_state(doll->dolls->world, doll->bodies[i], &state);
        if (status != MOTECH_OK) {
            return status;
        }
        shoves[i] = motech_vec3_sub(state.velocity, doll->held.given[i]);
        *whole = motech_vec3_add(*whole, motech_vec3_scale(shoves[i], doll->masses[i] / doll->mass));
    }
    return MOTECH_OK;
}

/* The ground under a place no lower than a reach. 1 when there is some. */
static int ground_under(const FighterDolls *dolls, MoTechVec3 place, float reach, float *height) {
    const MoTechRay down = {place, {0.0f, -1.0f, 0.0f}, reach, GROUP_LEVEL};
    MoTechRayHit ground = {0};
    const int found = dolls->api->raycast(dolls->world, &down, &ground);
    *height = ground.point.y;
    return found;
}

/* Lifts a body that a push slid aside by what the ground rises there. 0 when it slid over an edge. */
static int slide_on_ground(const FighterDoll *doll, MoTechVec3 root, float over_feet, MoTechVec3 *slid) {
    const float reach = fmaxf(over_feet, 0.0f) + GROUND_BELOW;
    float here, there;
    int found = ground_under(doll->dolls, root, reach, &here);
    if (found != 1) {
        return found < 0 ? found : 1; /* the animation has it in the air, so nothing lifts it */
    }
    found = ground_under(doll->dolls, motech_vec3_add(root, *slid), reach, &there);
    if (found != 1) {
        return found;
    }
    const float rise = there - here;
    if (fabsf(rise - slid->y) > RISE_MOST) {
        return 0;
    }
    slid->y = rise;
    return 1;
}

/* The middle of the weight of a body whose joints are at these places. */
static MoTechVec3 weight_of(const FighterDoll *doll, const MoTechPose *joints) {
    MoTechVec3 middle = {0.0f, 0.0f, 0.0f};
    for (uint32_t i = 0; i < doll->source->bone_count; i++) {
        const Pack_DollBone *bone = &doll->source->bones[i];
        const MoTechVec3 at = compose(joints[bone->joint], bone->box).position;
        middle = motech_vec3_add(middle, motech_vec3_scale(at, doll->masses[i] / doll->mass));
    }
    return middle;
}

/* 1 when the trunk goes into no wall or ceiling on its way to the next places. A limb may graze one, as that of a living
 * fighter does. The floor stops nobody: the animation lies on it. */
static int way_is_free(const FighterDoll *doll, const MoTechPose *next) {
    const MoTechVec3 from[] = {hips_of(doll, doll->held.now), weight_of(doll, doll->held.now)};
    const MoTechVec3 to[] = {hips_of(doll, next), weight_of(doll, next)};
    for (size_t i = 0; i < sizeof(from) / sizeof(from[0]); i++) {
        MoTechRayHit face;
        const int found = way_in(doll->dolls, from[i], to[i], &face);
        if (found < 0) {
            return found;
        }
        if (found == 1 && face.normal.y < FLOOR_LEAST) {
            return 0;
        }
    }
    return 1;
}

/* Moves every joint of a pose. */
static void shift(const FighterDoll *doll, MoTechPose *joints, MoTechVec3 way) {
    for (uint32_t j = 0; j < doll->source->joint_count; j++) {
        joints[j].position = motech_vec3_add(joints[j].position, way);
    }
}

/* How far one corner of a box is in a wall, seen from an open place, as the level way out of it. A floor and a ceiling are no walls. */
static int corner_in_wall(const FighterDoll *doll, MoTechVec3 open, MoTechVec3 corner, MoTechVec3 *out) {
    MoTechRayHit face;
    *out = motech_vec3(0.0f, 0.0f, 0.0f);
    const int found = way_in(doll->dolls, open, corner, &face);
    if (found != 1) {
        return found;
    }
    const float level = hypotf(face.normal.x, face.normal.z);
    if (fabsf(face.normal.y) >= FLOOR_LEAST || level <= 0.0f) {
        return MOTECH_OK;
    }
    const float deep = motech_vec3_dot(motech_vec3_sub(face.point, corner), face.normal) / level;
    *out = motech_vec3_scale(motech_vec3(face.normal.x / level, 0.0f, face.normal.z / level), fmaxf(deep, 0.0f));
    return MOTECH_OK;
}

/* One of the eight corners of the box of a bone that lies at a place. */
static MoTechVec3 corner_of(const Pack_DollBone *bone, MoTechPose box, unsigned corner) {
    const float x = (corner & 1u) != 0 ? bone->half.x : -bone->half.x;
    const float y = (corner & 2u) != 0 ? bone->half.y : -bone->half.y;
    const float z = (corner & 4u) != 0 ? bone->half.z : -bone->half.z;
    return motech_vec3_add(box.position, motech_quat_rotate(box.rotation, motech_vec3(x, y, z)));
}

/* The level way that takes the deepest corner of the trunk out of a wall, seen from an open place. Zero when none is in one. */
static int trunk_in_wall(const FighterDoll *doll, MoTechVec3 open, const MoTechPose *joints, MoTechVec3 *out) {
    *out = motech_vec3(0.0f, 0.0f, 0.0f);
    for (uint32_t i = 0; i < doll->source->bone_count; i++) {
        const Pack_DollBone *bone = &doll->source->bones[i];
        if (bone->parent >= 0 && bone->anatomy != MOTECH_ANATOMY_SPINE) {
            continue;
        }
        const MoTechPose box = compose(joints[bone->joint], bone->box);
        for (unsigned c = 0; c < 8; c++) {
            MoTechVec3 way;
            const int status = corner_in_wall(doll, open, corner_of(bone, box, c), &way);
            if (status < 0) {
                return status;
            }
            if (motech_vec3_length(way) > motech_vec3_length(*out)) {
                *out = way;
            }
        }
    }
    return MOTECH_OK;
}

/* Keeps the trunk of the next places out of the walls. A clip carries the hips far from where the fighter stood, so the body stops
 * at the wall while the clip plays on. A body that died with its back in a wall leaves it at an even speed. */
static int clear_walls(FighterDoll *doll, MoTechPose *next, MoTechVec3 *slid) {
    enum { WALLS = 2 }; /* that meet in a corner */
    Held *held = &doll->held;
    held->sunk = fmaxf(held->sunk - CLEAR_SPEED * doll->frame, 0.0f);
    for (int wall = 0; wall < WALLS; wall++) {
        MoTechVec3 way;
        const int status = trunk_in_wall(doll, doll->outside, next, &way);
        const float deep = motech_vec3_length(way);
        if (status != MOTECH_OK || deep <= held->sunk) {
            return status;
        }
        way = motech_vec3_scale(way, (deep - held->sunk) / deep);
        shift(doll, next, way);
        *slid = motech_vec3_add(*slid, way);
    }
    return MOTECH_OK;
}

/* Takes the last two places of the animation out of a wall that the trunk is still in. True when they moved. */
static int leave_wall(FighterDoll *doll, bool *moved) {
    MoTechVec3 way;
    const int status = trunk_in_wall(doll, doll->outside, doll->held.now, &way);
    *moved = status == MOTECH_OK && motech_vec3_length(way) > 0.0f;
    if (*moved) {
        shift(doll, doll->held.now, way);
        shift(doll, doll->held.before, way);
    }
    return status;
}

/* Makes the ragdoll anew from the last two places of the animation, so it starts in that pose and with that speed. What
 * pushed the body in this frame goes on top. */
static int let_go(FighterDoll *doll, const MoTechVec3 *shoves) {
    Held *held = &doll->held;
    held->on = false;
    bool moved;
    const int left = leave_wall(doll, &moved);
    const bool as_begun = held->frames == 0 && !moved;
    if (left != MOTECH_OK || as_begun) {
        return left; /* it still is the ragdoll it began as */
    }
    const FighterFall fall = {
        .source = doll->source, .previous = held->before, .current = held->now, .rate = doll->rate};
    const FighterDolls *dolls = doll->dolls;
    MoTechRagdollJoint joints[MOTECH_RAGDOLL_MAX_JOINTS];
    int status = describe(dolls, &fall, joints);
    if (status == MOTECH_OK) {
        status = dolls->api->ragdoll_destroy(dolls->world, doll->ragdoll);
    }
    if (status == MOTECH_OK) {
        doll->ragdoll = 0;
        status = enter_world(doll, joints);
    }
    for (uint32_t i = 0; status == MOTECH_OK && i < doll->source->bone_count; i++) {
        MoTechBodyState state;
        status = dolls->api->body_state(dolls->world, doll->bodies[i], &state);
        if (status == MOTECH_OK) {
            state.velocity = shortened(motech_vec3_add(state.velocity, shoves[i]), SPEED_MOST);
            state.resting = 0;
            status = dolls->api->body_set_state(dolls->world, doll->bodies[i], &state);
        }
    }
    seat_riders(doll, &fall);
    doll->outside = hips_of(doll, held->now);
    doll->handoff.given = joints[0].body.velocity;
    return status;
}

/* Plays one frame of the animation, or lets go of the body. */
static int follow(FighterDoll *doll, const MoTechPose *animation, MoTechVec3 feet) {
    Held *held = &doll->held;
    MoTechVec3 shoves[MOTECH_RAGDOLL_MAX_JOINTS], whole;
    int status = read_shoves(doll, shoves, &whole);
    if (status != MOTECH_OK) {
        return status;
    }
    MoTechDeathStage stage;
    status = motech_death_stage(doll->marks, doll->clip, doll->rate, held->frames, &stage);
    if (status != MOTECH_OK) {
        return status;
    }
    if (stage != MOTECH_DEATH_CLIP || whole.y > HANDOFF.launch_speed) {
        return let_go(doll, shoves);
    }
    const float kept = 1.0f - fminf(HANDOFF.drag * doll->frame, 1.0f);
    held->slide = motech_vec3_scale(motech_vec3_add(held->slide, motech_vec3(whole.x, 0.0f, whole.z)), kept);
    MoTechVec3 slid = motech_vec3_add(held->slid, motech_vec3_scale(held->slide, doll->frame));
    const MoTechVec3 root = compose(animation[doll->source->bones[0].joint], doll->source->bones[0].box).position;
    int free = 1;
    if (motech_vec3_length(slid) > SLID_LEAST) {
        free = slide_on_ground(doll, motech_vec3_add(root, feet), root.y, &slid);
    }
    MoTechPose next[MOTECH_SKELETON_MAX_JOINTS];
    for (uint32_t j = 0; j < doll->source->joint_count; j++) {
        next[j] = (MoTechPose){motech_vec3_add(motech_vec3_add(animation[j].position, feet), slid), animation[j].rotation};
    }
    if (free == 1) {
        status = clear_walls(doll, next, &slid);
        free = status == MOTECH_OK ? way_is_free(doll, next) : status;
    }
    if (free != 1) {
        return free < 0 ? free : let_go(doll, shoves);
    }
    const size_t bytes = doll->source->joint_count * sizeof(next[0]);
    memcpy(held->before, held->frames == 0 ? next : held->now, bytes);
    memcpy(held->now, next, bytes);
    held->slid = slid;
    held->frames++;
    doll->led = motech_vec3_add(root, feet);
    return place_bodies(doll);
}

/* Notes how a body begins: where its root is, how high it stands and that it plays its animation. */
static int begin(FighterDoll *doll, const MoTechPose *animation, MoTechVec3 feet) {
    const Pack_DollBone *bone = &doll->source->bones[0];
    doll->standing = highest_limb(doll->source, animation);
    doll->led = motech_vec3_add(compose(animation[bone->joint], bone->box).position, feet);
    doll->driven = true;
    doll->held.on = true; /* a mark of 0 lets go in the first frame */
    for (uint32_t j = 0; j < doll->source->joint_count; j++) {
        doll->held.now[j] = (MoTechPose){motech_vec3_add(animation[j].position, feet), animation[j].rotation};
        doll->held.before[j] = doll->held.now[j];
    }
    doll->outside = hips_of(doll, doll->held.now);
    MoTechVec3 way;
    const int status = trunk_in_wall(doll, doll->outside, doll->held.now, &way);
    doll->held.sunk = motech_vec3_length(way);
    return status != MOTECH_OK ? status : FighterDoll_Middle(doll, &doll->died);
}

/* The drive strength of each bone from its share of the blend. Legs that stay stiff would hold the body up on their own,
 * so they give way as its weight comes back. */
static void stiffen(const Pack_Fighter *source, const bool *bears, float *strengths) {
    for (uint32_t i = 0; i < source->bone_count; i++) {
        const float held = bears[i] ? RagdollHandoff_Grip(strengths[i]) : strengths[i];
        strengths[i] = held * source->bones[i].strength;
    }
}

int FighterDoll_Drive(FighterDoll *doll, const MoTechPose *animation, MoTechVec3 feet, size_t joint_count) {
    if (doll == nullptr || animation == nullptr || joint_count != doll->source->joint_count) {
        return MOTECH_ERR_INVALID;
    }
    if (FighterDoll_Limp(doll)) {
        return MOTECH_OK;
    }
    int status = doll->driven ? MOTECH_OK : begin(doll, animation, feet);
    if (status == MOTECH_OK && doll->held.on) {
        status = follow(doll, animation, feet);
    }
    if (status != MOTECH_OK || doll->held.on) {
        return status;
    }
    const Pack_Fighter *source = doll->source;
    const MoTechCharacterRig rig = {doll->parents, source->bone_count};
    const MoTechCharacterFrame frame = {.rig = &rig, .config = &doll->blending, .blend = &doll->blend};
    MoTechQuat targets[MOTECH_RAGDOLL_MAX_JOINTS];
    float strengths[MOTECH_RAGDOLL_MAX_JOINTS];
    bool bears[MOTECH_RAGDOLL_MAX_JOINTS] = {false};
    status = motech_character_blend_strengths(&frame, strengths);
    if (status != MOTECH_OK) {
        return status;
    }
    for (uint32_t i = 0; i < source->bone_count; i++) {
        strengths[i] = RagdollHandoff_Share(strengths[i]);
    }
    doll->freed = RagdollHandoff_Grip(strengths[0]) == 0.0f;
    status = carry(doll, animation, feet, find_bearing(source, animation, bears), strengths[0]);
    if (status != MOTECH_OK) {
        return status;
    }
    stiffen(source, bears, strengths);
    bone_turns(source, animation, targets);
    const MoTechRagdollDrive drive = {targets,     strengths,           source->bone_count,
                                      BLEND.hertz, BLEND.damping_ratio, BLEND.max_torque};
    status = doll->dolls->api->ragdoll_drive(doll->dolls->world, doll->ragdoll, &drive);
    return status != MOTECH_OK ? status : motech_character_blend_step(&doll->blend, &doll->blending);
}

/* How much of a push meant for the nominal fighter this one takes. */
static float share_of(const FighterDoll *doll) {
    return fminf(FIGHTER_NOMINAL_MASS / doll->mass, LIGHT_MOST);
}

int FighterDoll_Push(FighterDoll *doll, MoTechVec3 velocity, const MoTechVec3 *place) {
    if (doll == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    const MoTechPhysicsApi *api = doll->dolls->api;
    MoTechPhysicsWorld *world = doll->dolls->world;
    MoTechVec3 whole = motech_vec3_scale(velocity, share_of(doll));
    whole.y *= whole.y > 0.0f ? LIFT_SHARE : 1.0f;
    uint32_t struck = 0;
    float least = INFINITY;
    for (uint32_t i = 0; i < doll->source->bone_count; i++) {
        MoTechBodyState state;
        int status = api->body_state(world, doll->bodies[i], &state);
        if (status == MOTECH_OK) {
            status = api->body_impulse(world, doll->bodies[i],
                                       motech_vec3_scale(whole, doll->masses[i]), nullptr);
        }
        if (status != MOTECH_OK) {
            return status;
        }
        const float away =
            place != nullptr ? motech_vec3_length(motech_vec3_sub(state.position, *place)) : 0.0f;
        if (away < least) {
            least = away;
            struck = i;
        }
    }
    doll->rests = false;
    return place == nullptr
               ? MOTECH_OK
               : api->body_impulse(world, doll->bodies[struck],
                                   motech_vec3_scale(whole, doll->masses[struck] * STRUCK_SHARE),
                                   nullptr);
}

int FighterDoll_Blast(FighterDoll *doll, const MoTechBlast *blast) {
    if (doll == nullptr || blast == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    /* A blast pushes every body alike, so each bone gets one of its own weight and they fly as one. */
    for (uint32_t i = 0; i < doll->source->bone_count; i++) {
        const float weight = doll->masses[i] * share_of(doll);
        MoTechBlast own = *blast;
        own.lift *= LIFT_SHARE;
        own.impulse *= weight;
        own.max_impulse *= weight;
        const int reached = motech_physics_blast_impulse(doll->dolls->api, doll->dolls->world, &own,
                                                         &doll->bodies[i], 1);
        if (reached < 0) {
            return reached;
        }
        doll->rests = doll->rests && reached == 0;
    }
    return MOTECH_OK;
}

int FighterDolls_Shoot(FighterDolls *dolls, const FighterShot *shot, FighterStruck *out) {
    if (dolls == nullptr || shot == nullptr || out == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    const MoTechVec3 way = motech_vec3_sub(shot->to, shot->from);
    const float length = motech_vec3_length(way);
    if (length == 0.0f) {
        return 0; /* it stands still */
    }
    const MoTechRay ray = {shot->from, way, length, GROUP_DOLL};
    MoTechRayHit hit;
    const int found = motech_physics_hit_impulse(dolls->api, dolls->world, &ray,
                                                 shot->speed * SHOT_MASS, &hit);
    if (found != 1) {
        return found;
    }
    for (size_t i = 0; i < FIGHTER_DOLLS_MOST; i++) {
        FighterDoll *doll = dolls->slots[i];
        if (doll != nullptr && doll->ragdoll == hit.ragdoll) {
            doll->rests = false;
            *out = (FighterStruck){doll, hit.point, hit.normal};
            return 1;
        }
    }
    return MOTECH_ERR_NOT_FOUND;
}

static bool over_face(const MoTechRayHit *face, MoTechVec3 place) {
    return motech_vec3_dot(motech_vec3_sub(place, face->point), face->normal) > 0.0f;
}

/* Puts the middle of a bone back over the face it went through, and takes its speed into that face. */
static int put_back(const FighterDoll *doll, uint32_t bone, const MoTechRayHit *face, MoTechVec3 *place) {
    const FighterDolls *dolls = doll->dolls;
    MoTechBodyState state;
    const int status = dolls->api->body_state(dolls->world, doll->bodies[bone], &state);
    if (status != MOTECH_OK) {
        return status;
    }
    const float under = motech_vec3_dot(motech_vec3_sub(face->point, state.position), face->normal);
    const float into = fminf(motech_vec3_dot(state.velocity, face->normal), 0.0f);
    state.position = motech_vec3_add(state.position, motech_vec3_scale(face->normal, under + RISE_OVER));
    state.velocity = motech_vec3_sub(state.velocity, motech_vec3_scale(face->normal, into));
    *place = state.position;
    state.resting = 0;
    return dolls->api->body_set_state(dolls->world, doll->bodies[bone], &state);
}

/* The level stops a body from outside alone, so a limb whose middle got through it would hang there for good. The way from
 * the middle of its parent over the joint to its own stays inside both bodies. When that enters the level, the limb is
 * through. A parent stands before its bones, so it is back outside when they are looked at. */
static int keep_outside(FighterDoll *doll, MoTechPose *bodies) {
    const Pack_Fighter *source = doll->source;
    for (uint32_t i = 0; i < source->bone_count; i++) {
        const Pack_DollBone *bone = &source->bones[i];
        const MoTechVec3 middle = bodies[i].position;
        MoTechVec3 from = doll->outside;
        MoTechRayHit face;
        int found = 0;
        if (bone->parent >= 0) {
            const MoTechVec3 joint = compose(bodies[i], (MoTechPose){doll->anchors[i], motech_quat_identity()}).position;
            found = way_in(doll->dolls, bodies[bone->parent].position, joint, &face);
            /* a joint may dip into the ground while its limb lies over it */
            found = found == 1 && over_face(&face, middle) ? 0 : found;
            from = joint;
        }
        if (found == 0) {
            found = way_in(doll->dolls, from, middle, &face);
        }
        const int status = found == 1 ? put_back(doll, i, &face, &bodies[i].position) : found;
        if (status != MOTECH_OK) {
            return status;
        }
    }
    doll->outside = bodies[0].position;
    return MOTECH_OK;
}

/* How far the highest limb of a body is over the ground under it. 1 when there is ground under any, 0 for none. */
static int limbs_over(const FighterDoll *doll, const MoTechPose *bodies, float *out) {
    const FighterDolls *dolls = doll->dolls;
    int any = 0;
    *out = 0.0f;
    for (uint32_t i = 0; i < doll->source->bone_count; i++) {
        const MoTechRay down = {bodies[i].position, {0.0f, -1.0f, 0.0f}, doll->standing + GROUND_BELOW, GROUP_LEVEL};
        MoTechRayHit ground = {0};
        const int found = dolls->api->raycast(dolls->world, &down, &ground);
        if (found < 0) {
            return found;
        }
        if (found == 1) {
            any = 1;
            *out = fmaxf(*out, lowest_of(&doll->source->bones[i], bodies[i]) - ground.point.y);
        }
    }
    return any;
}

/* Tips a ragdoll that its animation left on its feet or its knees. One in the air falls on its own. */
static int tip(FighterDoll *doll, const MoTechBodyState *root, const MoTechPose *bodies, float seconds) {
    if (doll->handoff.lies || !doll->freed || doll->held.on) {
        return MOTECH_OK;
    }
    float height;
    const int found = limbs_over(doll, bodies, &height);
    if (found != 1) {
        return found;
    }
    const RagdollStand stand = {height, doll->standing, motech_vec3_sub(root->position, doll->died)};
    RagdollHandoffKick kick = {0};
    const int status =
        RagdollHandoff_Tip(&doll->handoff, &HANDOFF, &stand, root->velocity, seconds, &kick.velocity);
    const bool tips = motech_vec3_length(kick.velocity) > 0.0f;
    return status == MOTECH_OK && tips ? kick_all(doll, root->position, &kick) : status;
}

/* Reads whether a ragdoll sleeps. One that moves gets the level under it and its limbs back out of that. */
static int look_after(FighterDoll *doll, float seconds) {
    FighterDolls *dolls = doll->dolls;
    MoTechPose bodies[MOTECH_RAGDOLL_MAX_JOINTS];
    MoTechBodyState root;
    int status = dolls->api->body_state(dolls->world, doll->bodies[0], &root);
    if (status != MOTECH_OK) {
        return status;
    }
    doll->rests = root.resting != 0 && !doll->held.on;
    if (doll->rests) {
        return MOTECH_OK;
    }
    status = dolls->api->ragdoll_pose(dolls->world, doll->ragdoll, bodies, doll->source->bone_count);
    if (status == MOTECH_OK) {
        status = tip(doll, &root, bodies, seconds);
    }
    bool there = true;
    for (uint32_t i = 0; status == MOTECH_OK && i < doll->source->bone_count; i++) {
        /* one that left the level falls on until the game takes it away */
        if (motech_vec3_largest(bodies[i].position) < LEVEL_REACH) {
            status = FighterDolls_Near(dolls, bodies[i].position, CELL_NEAR);
        } else {
            there = false;
        }
    }
    return status == MOTECH_OK && there && !doll->held.on ? keep_outside(doll, bodies) : status;
}

int FighterDolls_Step(FighterDolls *dolls, float seconds) {
    if (dolls == nullptr || !isfinite(seconds) || seconds < 0.0f) {
        return MOTECH_ERR_INVALID;
    }
    for (size_t i = 0; i < FIGHTER_DOLLS_MOST; i++) {
        const int status = dolls->slots[i] != nullptr ? look_after(dolls->slots[i], seconds) : MOTECH_OK;
        if (status != MOTECH_OK) {
            return status;
        }
    }
    dolls->owed += (double)seconds;
    while (dolls->owed >= STEP_SECONDS) {
        dolls->owed -= STEP_SECONDS;
        dolls->steps++;
        const int status = dolls->api->step(dolls->world);
        /* A pile with more contacts than the world holds loses the last of them for this step. */
        if (status != MOTECH_OK && status != MOTECH_ERR_FULL) {
            return status;
        }
    }
    for (size_t i = 0; i < FIGHTER_DOLLS_MOST; i++) {
        FighterDoll *doll = dolls->slots[i];
        const int status = doll != nullptr && doll->held.on ? place_bodies(doll) : MOTECH_OK;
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
    if (doll->held.on) {
        memcpy(joints, doll->held.now, joint_count * sizeof(*joints));
        return MOTECH_OK;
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

bool FighterDoll_Held(const FighterDoll *doll) {
    return doll->held.on;
}

int FighterDoll_Velocity(const FighterDoll *doll, MoTechVec3 *out) {
    if (doll == nullptr || out == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    MoTechVec3 momentum = {0.0f, 0.0f, 0.0f};
    float mass = 0.0f;
    for (uint32_t i = 0; i < doll->source->bone_count; i++) {
        MoTechBodyState state;
        const int status = doll->dolls->api->body_state(doll->dolls->world, doll->bodies[i], &state);
        if (status != MOTECH_OK) {
            return status;
        }
        momentum = motech_vec3_add(momentum, motech_vec3_scale(state.velocity, doll->masses[i]));
        mass += doll->masses[i];
    }
    *out = motech_vec3_scale(momentum, 1.0f / mass);
    return MOTECH_OK;
}

int FighterDoll_Middle(const FighterDoll *doll, MoTechVec3 *out) {
    if (doll == nullptr || out == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    MoTechBodyState root;
    const int status = doll->dolls->api->body_state(doll->dolls->world, doll->bodies[0], &root);
    if (status == MOTECH_OK) {
        *out = root.position;
    }
    return status;
}
