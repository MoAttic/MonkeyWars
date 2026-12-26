/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file fighter_pose.c
 * @brief The pose of pack characters. The motion clips blend by weights that move with time, pain
 * takes over the upper body once, shoot adds to it once, and two aim solves turn the chest and the
 * head to the pitch of the look. The feet may stand on the level under them.
 */
#include "fighter/fighter_pose.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "motech/status.h"

enum {
    MOVE_IDLE, MOVE_RUN, MOVE_BACK, MOVE_LEFT, MOVE_RIGHT, MOVE_JUMP, MOVE_CLIMB, MOVE_SWIM_IDLE,
    MOVE_SWIM_FORWARD, MOVE_COUNT
};
/* The sample buffers: one for each motion, then these. */
enum { SAMPLE_PAIN = MOVE_COUNT, SAMPLE_SHOOT, SAMPLE_DEATH, SAMPLE_RESULT, SAMPLE_COUNT };
enum { LEGS_MOST = 4 };

static const Pack_ClipId MOVE_CLIPS[MOVE_COUNT] = {
    PACK_CLIP_IDLE_BREATH,  PACK_CLIP_RUN,  PACK_CLIP_RUN_BACK, PACK_CLIP_STRAFE_LEFT,
    PACK_CLIP_STRAFE_RIGHT, PACK_CLIP_JUMP, PACK_CLIP_CLIMB,    PACK_CLIP_SWIM_IDLE,
    PACK_CLIP_SWIM_FORWARD};
static const char *const CLIP_NAMES[PACK_CLIP_COUNT] = {
    "portrait",     "idle_breath", "run",   "run_back",  "strafe_left",
    "strafe_right", "jump",        "climb", "swim_idle", "swim_forward",
    "shoot",        "pain",        "death"};

constexpr float BLEND_SECONDS = 0.15f;
constexpr float RATE_LEAST = 0.4f;
constexpr float AIM_METRES = 20.0f;
constexpr float CHEST_WEIGHT = 0.8f;
constexpr float HEAD_WEIGHT = 0.6f;
constexpr float PITCH_MOST = 1.04719755f; /* 60 degrees */
constexpr float STOPPED = -1.0f;          /* the time of a clip that does not play */
constexpr float FOOT_ABOVE = 0.6f;        /* metres a foot looks for ground above and below it */
constexpr float FOOT_BELOW = 0.4f;
constexpr float KNEE_SOFTEN = 1.0f;       /* a fighter stands on straight legs, so no knee eases before that */

/* One leg: thigh, shin and foot, and the axis in the space of the shin that opens the knee. */
typedef struct Leg {
    uint32_t hip, knee, foot;
    MoTechVec3 axis;
} Leg;

struct FighterRig {
    const MoTechAnimationApi *api;
    const Pack_Fighter *source;
    MoTechSkeletonId skeleton;
    MoTechClipId clips[PACK_CLIP_COUNT];
    float seconds[PACK_CLIP_COUNT];
    float *under;             /* the weight of each joint below a layer of the upper body */
    MoTechTransform *scratch; /* one pose for the death clip */
    float (*inverse)[16];     /* the inverse bind matrices. The model itself goes to the renderer */
    int32_t *parents;
    Leg legs[LEGS_MOST];
    size_t leg_count;
};

struct FighterPose {
    const FighterRig *rig;
    float weight[MOVE_COUNT], time[MOVE_COUNT];
    float shoot, pain, portrait, death;
    uint32_t shots, hurts;
    bool fresh;               /* no step since the reset */
    MoTechTransform *samples; /* SAMPLE_COUNT poses */
    MoTechPose *joints, *before;
};

/* The place of b, given in the space of a, in the space that holds a. */
static MoTechPose compose(MoTechPose a, MoTechPose b) {
    return (MoTechPose){motech_vec3_add(a.position, motech_quat_rotate(a.rotation, b.position)),
                        motech_quat_normalize(motech_quat_mul(a.rotation, b.rotation))};
}

static int refuse(char *why, size_t capacity, const char *reason, int status) {
    if (why != nullptr && capacity > 0) {
        (void)snprintf(why, capacity, "fighter pose: %s (%d)", reason, status);
    }
    return status;
}

/* A looping clip gets its first frame again at the end, so it closes without a jump. */
static int make_clip(FighterRig *rig, int id) {
    const Pack_Clip *clip = &rig->source->clips[id];
    const size_t joints = rig->source->joint_count;
    if (clip->frames == 0 || !(clip->rate > 0.0f) || clip->keys == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    const size_t count = (size_t)clip->frames + (clip->loop ? 1u : 0u);
    MoTechClipTrack *tracks = calloc(joints, sizeof(*tracks));
    MoTechVec3Key *positions = calloc(joints * count, sizeof(*positions));
    MoTechQuatKey *rotations = calloc(joints * count, sizeof(*rotations));
    int status = MOTECH_ERR_NOMEM;
    if (tracks != nullptr && positions != nullptr && rotations != nullptr) {
        for (size_t j = 0; j < joints; j++) {
            for (size_t k = 0; k < count; k++) {
                const float *row = clip->keys[(k % clip->frames) * joints + j];
                const float at = (float)k / clip->rate;
                positions[j * count + k] = (MoTechVec3Key){at, motech_vec3(row[0], row[1], row[2])};
                rotations[j * count + k] = (MoTechQuatKey){
                    at, motech_quat_normalize(motech_quat(row[3], row[4], row[5], row[6]))};
            }
            tracks[j] = (MoTechClipTrack){.positions = &positions[j * count],
                                          .rotations = &rotations[j * count],
                                          .position_count = (uint32_t)count,
                                          .rotation_count = (uint32_t)count};
        }
        /* one frame that does not loop still lasts a frame */
        rig->seconds[id] = (float)(count > 1 ? count - 1 : 1) / clip->rate;
        const MoTechClipDesc desc = {rig->skeleton, rig->seconds[id], tracks, joints};
        status = rig->api->clip_create(rig->api->self, &desc, &rig->clips[id]);
    }
    free(tracks);
    free(positions);
    free(rotations);
    return status;
}

/* The first joint below another, or the count of joints when there is none. */
static uint32_t child_of(const Pack_Fighter *source, uint32_t joint) {
    uint32_t j = joint + 1;
    while (j < source->joint_count && source->joints[j].parent != (int32_t)joint) {
        j++;
    }
    return j;
}

/* A hinge of the lower body with a joint above and below it is a knee. It bends the foot back, so the turn that opens
 * it goes around -x of a fighter that faces +z. */
static void find_legs(FighterRig *rig) {
    const Pack_Fighter *source = rig->source;
    for (uint32_t i = 0; i < source->bone_count && rig->leg_count < LEGS_MOST; i++) {
        const Pack_DollBone *bone = &source->bones[i];
        const int32_t hip = source->joints[bone->joint].parent;
        const uint32_t foot = child_of(source, bone->joint);
        if (bone->kind != MOTECH_JOINT_HINGE || source->upper[bone->joint] > 0.0f || hip < 0 ||
            foot == source->joint_count) {
            continue;
        }
        const MoTechVec3 hinge = motech_quat_rotate(source->bind[bone->joint].rotation, bone->hinge);
        rig->legs[rig->leg_count++] =
            (Leg){(uint32_t)hip, bone->joint, foot,
                  motech_vec3_scale(bone->hinge, hinge.x > 0.0f ? -1.0f : 1.0f)};
    }
}

int FighterRig_Create(const MoTechAnimationApi *api, const Pack_Fighter *source, FighterRig **out,
                      char *why, size_t capacity) {
    if (out != nullptr) {
        *out = nullptr;
    }
    if (api == nullptr || source == nullptr || out == nullptr) {
        return refuse(why, capacity, "a null argument", MOTECH_ERR_INVALID);
    }
    if ((api->capabilities & MOTECH_ANIMATION_CAP_IK) == 0) {
        return refuse(why, capacity, "the animation plugin has no aim", MOTECH_ERR_CONTRACT);
    }
    const uint32_t joints = source->joint_count;
    if (joints == 0 || source->model.bone_count != joints) {
        return refuse(why, capacity, "the model and the rig differ in bones", MOTECH_ERR_FORMAT);
    }
    for (int tag = 0; tag < PACK_TAG_COUNT; tag++) {
        if (source->tags[tag].joint >= joints) {
            return refuse(why, capacity, "a tag names no joint", MOTECH_ERR_FORMAT);
        }
    }
    FighterRig *rig = calloc(1, sizeof(*rig));
    if (rig == nullptr) {
        return refuse(why, capacity, "no memory", MOTECH_ERR_NOMEM);
    }
    rig->api = api;
    rig->source = source;
    rig->under = calloc(joints, sizeof(*rig->under));
    rig->scratch = calloc(joints, sizeof(*rig->scratch));
    rig->inverse = calloc(joints, sizeof(*rig->inverse));
    rig->parents = calloc(joints, sizeof(*rig->parents));
    int status = MOTECH_ERR_NOMEM;
    const char *reason = "no memory";
    if (rig->under != nullptr && rig->scratch != nullptr && rig->inverse != nullptr &&
        rig->parents != nullptr) {
        memcpy(rig->inverse, source->model.bind, joints * sizeof(*rig->inverse));
        for (uint32_t j = 0; j < joints; j++) {
            rig->under[j] = fmaxf(0.0f, 1.0f - source->upper[j]);
            rig->parents[j] = source->joints[j].parent;
        }
        find_legs(rig);
        const MoTechSkeletonDesc desc = {source->joints, joints};
        status = api->skeleton_create(api->self, &desc, &rig->skeleton);
        reason = "the skeleton is refused";
        for (int id = 0; status == MOTECH_OK && id < PACK_CLIP_COUNT; id++) {
            status = make_clip(rig, id);
            reason = CLIP_NAMES[id];
        }
    }
    if (status != MOTECH_OK) {
        FighterRig_Destroy(rig);
        return refuse(why, capacity, reason, status);
    }
    *out = rig;
    return MOTECH_OK;
}

void FighterRig_Destroy(FighterRig *rig) {
    if (rig == nullptr) {
        return;
    }
    for (int id = 0; id < PACK_CLIP_COUNT; id++) {
        if (rig->clips[id] != 0) {
            (void)rig->api->clip_destroy(rig->api->self, rig->clips[id]);
        }
    }
    if (rig->skeleton != 0) {
        (void)rig->api->skeleton_destroy(rig->api->self, rig->skeleton);
    }
    free(rig->under);
    free(rig->scratch);
    free(rig->inverse);
    free(rig->parents);
    free(rig);
}

int FighterPose_Create(const FighterRig *rig, FighterPose **out) {
    if (rig == nullptr || out == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    *out = nullptr;
    const size_t joints = rig->source->joint_count;
    FighterPose *pose = calloc(1, sizeof(*pose));
    if (pose == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    pose->rig = rig;
    pose->samples = calloc(joints * SAMPLE_COUNT, sizeof(*pose->samples));
    pose->joints = calloc(joints, sizeof(*pose->joints));
    pose->before = calloc(joints, sizeof(*pose->before));
    if (pose->samples == nullptr || pose->joints == nullptr || pose->before == nullptr) {
        FighterPose_Destroy(pose);
        return MOTECH_ERR_NOMEM;
    }
    FighterPose_Reset(pose);
    *out = pose;
    return MOTECH_OK;
}

void FighterPose_Destroy(FighterPose *pose) {
    if (pose == nullptr) {
        return;
    }
    free(pose->samples);
    free(pose->joints);
    free(pose->before);
    free(pose);
}

static void stand_idle(FighterPose *pose) {
    for (int i = 0; i < MOVE_COUNT; i++) {
        pose->weight[i] = i == MOVE_IDLE ? 1.0f : 0.0f;
        pose->time[i] = 0.0f;
    }
    pose->shoot = STOPPED;
    pose->pain = STOPPED;
}

void FighterPose_Reset(FighterPose *pose) {
    const Pack_Fighter *source = pose->rig->source;
    stand_idle(pose);
    pose->portrait = STOPPED;
    pose->death = STOPPED;
    pose->fresh = true;
    memcpy(pose->joints, source->bind, source->joint_count * sizeof(*pose->joints));
    memcpy(pose->before, source->bind, source->joint_count * sizeof(*pose->before));
}

/* A time folded into a looping clip, or held at the ends of one that plays once. */
static float fold(const FighterRig *rig, Pack_ClipId id, float time) {
    const float length = rig->seconds[id];
    if (!rig->source->clips[id].loop) {
        return fminf(fmaxf(time, 0.0f), length);
    }
    const float left = fmodf(time, length);
    return left < 0.0f ? left + length : left;
}

static MoTechTransform *buffer(const FighterPose *pose, int sample) {
    return &pose->samples[(size_t)sample * pose->rig->source->joint_count];
}

static int sample(const FighterPose *pose, Pack_ClipId id, float time, int into) {
    const FighterRig *rig = pose->rig;
    return rig->api->sample(rig->api->self, rig->clips[id], time, buffer(pose, into),
                            rig->source->joint_count);
}

/* The speed as a share of the fastest run, whatever its direction. */
static float speed_share(const FighterInput *input) {
    return fminf(hypotf(input->along, input->side), 1.0f);
}

/* The share of each motion that the input asks for. A ladder comes before water, water before air. */
static void wanted(const FighterInput *input, float out[MOVE_COUNT]) {
    memset(out, 0, MOVE_COUNT * sizeof(*out));
    const float move = speed_share(input);
    if (input->climbing) {
        out[MOVE_CLIMB] = 1.0f;
        return;
    }
    if (input->swimming) {
        out[MOVE_SWIM_IDLE] = 1.0f - move;
        out[MOVE_SWIM_FORWARD] = move;
        return;
    }
    if (!input->grounded) {
        out[MOVE_JUMP] = 1.0f;
        return;
    }
    const float along = fabsf(input->along), side = fabsf(input->side);
    out[MOVE_IDLE] = 1.0f - move;
    if (move > 0.0f) {
        const float share = move / (along + side);
        out[input->along < 0.0f ? MOVE_BACK : MOVE_RUN] = along * share;
        out[input->side > 0.0f ? MOVE_RIGHT : MOVE_LEFT] = side * share;
    }
}

/* How fast a motion plays. No clip plays backward, and climb stands still while the fighter does. */
static float play_rate(int move, const FighterInput *input) {
    const float share = speed_share(input);
    const float pace = fmaxf(RATE_LEAST, share);
    switch (move) {
    case MOVE_RUN:
    case MOVE_BACK:
    case MOVE_LEFT:
    case MOVE_RIGHT:
    case MOVE_SWIM_FORWARD:
        return pace;
    case MOVE_CLIMB:
        return share > 0.0f ? pace : 0.0f;
    default:
        return 1.0f;
    }
}

static void move_weights(FighterPose *pose, const FighterInput *input, float seconds) {
    float target[MOVE_COUNT];
    wanted(input, target);
    const float step = seconds / BLEND_SECONDS;
    for (int i = 0; i < MOVE_COUNT; i++) {
        const bool silent = pose->weight[i] == 0.0f;
        const float gap = target[i] - pose->weight[i];
        pose->weight[i] = fabsf(gap) <= step ? target[i] : pose->weight[i] + copysignf(step, gap);
        /* a motion that comes in starts at its first frame */
        pose->time[i] = silent ? 0.0f
                               : fold(pose->rig, MOVE_CLIPS[i],
                                      pose->time[i] + seconds * play_rate(i, input));
    }
}

/* shoot and pain play once from the step that sees their counter change. */
static float once(const FighterPose *pose, Pack_ClipId id, float time, float seconds,
                  bool started) {
    if (started) {
        return 0.0f;
    }
    if (time < 0.0f || time + seconds > pose->rig->seconds[id]) {
        return STOPPED;
    }
    return time + seconds;
}

static int blend_body(FighterPose *pose) {
    const FighterRig *rig = pose->rig;
    const float *under = pose->pain >= 0.0f ? rig->under : nullptr;
    MoTechBlendLayer layers[MOVE_COUNT + 2];
    size_t count = 0;
    for (int i = 0; i < MOVE_COUNT; i++) {
        if (pose->weight[i] > 0.0f) {
            const int status = sample(pose, MOVE_CLIPS[i], pose->time[i], i);
            if (status != MOTECH_OK) {
                return status;
            }
            layers[count++] = (MoTechBlendLayer){buffer(pose, i), under, pose->weight[i], 0};
        }
    }
    if (pose->pain >= 0.0f) {
        const int status = sample(pose, PACK_CLIP_PAIN, pose->pain, SAMPLE_PAIN);
        if (status != MOTECH_OK) {
            return status;
        }
        layers[count++] =
            (MoTechBlendLayer){buffer(pose, SAMPLE_PAIN), rig->source->upper, 1.0f, 0};
    }
    if (pose->shoot >= 0.0f) {
        const int status = sample(pose, PACK_CLIP_SHOOT, pose->shoot, SAMPLE_SHOOT);
        if (status != MOTECH_OK) {
            return status;
        }
        layers[count++] =
            (MoTechBlendLayer){buffer(pose, SAMPLE_SHOOT), rig->source->upper, 1.0f, 1};
    }
    return rig->api->blend(rig->api->self, rig->skeleton, layers, count,
                           buffer(pose, SAMPLE_RESULT), rig->source->joint_count);
}

/* The places in the space of the model from the places in the space of the parents. */
static void place(FighterPose *pose) {
    const Pack_Fighter *source = pose->rig->source;
    const MoTechTransform *local = buffer(pose, SAMPLE_RESULT);
    for (uint32_t j = 0; j < source->joint_count; j++) {
        const MoTechPose own = {local[j].position, local[j].rotation};
        const int32_t parent = source->joints[j].parent;
        pose->joints[j] = parent < 0 ? own : compose(pose->joints[parent], own);
    }
}

/* One aim solve: the tag that turns, the tag the line starts at and its weight. */
typedef struct AimAt {
    Pack_TagId aimed, start;
    float weight;
} AimAt;

static const AimAt CHEST_AIM = {PACK_TAG_CHEST, PACK_TAG_MUZZLE, CHEST_WEIGHT};
static const AimAt HEAD_AIM = {PACK_TAG_HEAD, PACK_TAG_HEAD, HEAD_WEIGHT};

/* Turns the joint of a tag so that the line from the start tag along the facing of the joint runs
 * at the pitch. The turn of the aimed tag holds the axes of the model at rest. */
static int aim(FighterPose *pose, const AimAt *at, float pitch) {
    const FighterRig *rig = pose->rig;
    const Pack_Tag *tag = &rig->source->tags[at->aimed];
    MoTechPose from;
    FighterRig_Tag(rig, pose->joints, at->start, &from);
    const MoTechPose joint = pose->joints[tag->joint];
    const MoTechVec3 way = motech_vec3(0.0f, sinf(pitch), cosf(pitch));
    const MoTechAimIk ik = {
        .joint = tag->joint,
        .target = motech_vec3_add(from.position, motech_vec3_scale(way, AIM_METRES)),
        .pole = motech_vec3(0.0f, 1.0f, 0.0f),
        .forward = motech_quat_rotate(tag->rotation, motech_vec3(0.0f, 0.0f, 1.0f)),
        .up = motech_quat_rotate(tag->rotation, motech_vec3(0.0f, 1.0f, 0.0f)),
        .offset = motech_quat_rotate(motech_quat_inverse(joint.rotation),
                                     motech_vec3_sub(from.position, joint.position)),
        .weight = at->weight};
    const int status = rig->api->aim_ik(rig->api->self, rig->skeleton, &ik,
                                        buffer(pose, SAMPLE_RESULT), rig->source->joint_count);
    if (status < 0) {
        return status;
    }
    place(pose);
    return MOTECH_OK;
}

static int step_match(FighterPose *pose, const FighterInput *input, float seconds) {
    pose->portrait = STOPPED;
    pose->death = STOPPED;
    move_weights(pose, input, seconds);
    pose->shoot = once(pose, PACK_CLIP_SHOOT, pose->shoot, seconds,
                       !pose->fresh && input->shots != pose->shots);
    pose->pain = once(pose, PACK_CLIP_PAIN, pose->pain, seconds,
                      !pose->fresh && input->hurts != pose->hurts);
    int status = blend_body(pose);
    if (status != MOTECH_OK) {
        return status;
    }
    place(pose);
    const float pitch = fminf(fmaxf(input->pitch, -PITCH_MOST), PITCH_MOST);
    status = aim(pose, &CHEST_AIM, pitch);
    return status != MOTECH_OK ? status
                               : aim(pose, &HEAD_AIM, pitch);
}

/* death takes over from the motions that ran, plays once and holds its last frame. */
static int step_death(FighterPose *pose, float seconds) {
    const FighterRig *rig = pose->rig;
    pose->death = pose->death < 0.0f ? 0.0f : fold(rig, PACK_CLIP_DEATH, pose->death + seconds);
    const float share = fminf(pose->death / BLEND_SECONDS, 1.0f);
    MoTechBlendLayer layers[MOVE_COUNT + 1];
    size_t count = 0;
    int status = sample(pose, PACK_CLIP_DEATH, pose->death, SAMPLE_DEATH);
    for (int i = 0; status == MOTECH_OK && i < MOVE_COUNT; i++) {
        if (pose->weight[i] > 0.0f && share < 1.0f) {
            status = sample(pose, MOVE_CLIPS[i], pose->time[i], i);
            layers[count++] =
                (MoTechBlendLayer){buffer(pose, i), nullptr, pose->weight[i] * (1.0f - share), 0};
        }
    }
    if (status != MOTECH_OK) {
        return status;
    }
    layers[count++] = (MoTechBlendLayer){buffer(pose, SAMPLE_DEATH), nullptr, share, 0};
    status = rig->api->blend(rig->api->self, rig->skeleton, layers, count,
                             buffer(pose, SAMPLE_RESULT), rig->source->joint_count);
    if (status == MOTECH_OK) {
        place(pose);
    }
    return status;
}

/* portrait plays alone, with no aim. */
static int step_portrait(FighterPose *pose, float seconds) {
    pose->portrait = pose->portrait < 0.0f
                         ? 0.0f
                         : fold(pose->rig, PACK_CLIP_PORTRAIT, pose->portrait + seconds);
    stand_idle(pose);
    const int status = sample(pose, PACK_CLIP_PORTRAIT, pose->portrait, SAMPLE_RESULT);
    if (status != MOTECH_OK) {
        return status;
    }
    place(pose);
    return MOTECH_OK;
}

int FighterPose_Step(FighterPose *pose, const FighterInput *input, float seconds) {
    if (pose == nullptr || input == nullptr || !isfinite(seconds) || seconds < 0.0f ||
        !isfinite(input->along) || !isfinite(input->side) || !isfinite(input->pitch)) {
        return MOTECH_ERR_INVALID;
    }
    const size_t bytes = pose->rig->source->joint_count * sizeof(*pose->joints);
    memcpy(pose->before, pose->joints, bytes);
    const int status = input->portrait ? step_portrait(pose, seconds)
                       : input->dead   ? step_death(pose, seconds)
                                       : step_match(pose, input, seconds);
    if (status != MOTECH_OK) {
        return status;
    }
    if (pose->fresh) {
        memcpy(pose->before, pose->joints, bytes);
        pose->fresh = false;
    }
    pose->shots = input->shots;
    pose->hurts = input->hurts;
    return MOTECH_OK;
}

int FighterPose_Plant(FighterPose *pose, const FighterStand *stand) {
    if (pose == nullptr || stand == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    const FighterRig *rig = pose->rig;
    const MoTechCharacterFigure figure = {rig->parents, buffer(pose, SAMPLE_RESULT),
                                          rig->source->joint_count};
    MoTechCharacterBlend living;
    int status = motech_character_blend_init(&living, 1);
    int planted = 0;
    for (size_t i = 0; status >= 0 && i < rig->leg_count; i++) {
        const Leg *leg = &rig->legs[i];
        const MoTechCharacterFoot foot = {.leg = {.start = leg->hip,
                                                  .middle = leg->knee,
                                                  .end = leg->foot,
                                                  .pole = motech_vec3(0.0f, 0.0f, 1.0f),
                                                  .middle_axis = leg->axis,
                                                  .soften = KNEE_SOFTEN,
                                                  .weight = 1.0f},
                                          .model = stand->model,
                                          .up = motech_vec3(0.0f, 1.0f, 0.0f),
                                          .above = FOOT_ABOVE,
                                          .below = FOOT_BELOW,
                                          .mask = stand->level};
        status = motech_character_blend_foot(&living, &figure, &foot, &stand->world);
        planted += status == 1 ? 1 : 0;
    }
    if (status < 0) {
        return status;
    }
    place(pose);
    return planted;
}

const MoTechPose *FighterPose_Joints(const FighterPose *pose) {
    return pose->joints;
}

const MoTechPose *FighterPose_Before(const FighterPose *pose) {
    return pose->before;
}

int FighterRig_Death(const FighterRig *rig, float seconds, MoTechQuat *turns, size_t joint_count) {
    if (rig == nullptr || turns == nullptr || joint_count != rig->source->joint_count ||
        !isfinite(seconds) || seconds < 0.0f) {
        return MOTECH_ERR_INVALID;
    }
    const int status =
        rig->api->sample(rig->api->self, rig->clips[PACK_CLIP_DEATH],
                         fminf(seconds, rig->seconds[PACK_CLIP_DEATH]), rig->scratch, joint_count);
    if (status != MOTECH_OK) {
        return status;
    }
    for (size_t j = 0; j < joint_count; j++) {
        turns[j] = rig->scratch[j].rotation;
    }
    return MOTECH_OK;
}

void FighterRig_Skin(const FighterRig *rig, const MoTechPose *joints, float (*out)[16]) {
    for (uint32_t j = 0; j < rig->source->joint_count; j++) {
        const float *bind = rig->inverse[j];
        for (size_t column = 0; column < 4; column++) {
            const float *in = &bind[column * 4];
            const MoTechVec3 turned =
                motech_quat_rotate(joints[j].rotation, motech_vec3(in[0], in[1], in[2]));
            const MoTechVec3 moved =
                motech_vec3_add(turned, motech_vec3_scale(joints[j].position, in[3]));
            out[j][column * 4] = moved.x;
            out[j][column * 4 + 1] = moved.y;
            out[j][column * 4 + 2] = moved.z;
            out[j][column * 4 + 3] = in[3];
        }
    }
}

void FighterRig_Tag(const FighterRig *rig, const MoTechPose *joints, Pack_TagId tag,
                    MoTechPose *out) {
    const Pack_Tag *at = &rig->source->tags[tag];
    *out = compose(joints[at->joint], (MoTechPose){at->position, at->rotation});
}
