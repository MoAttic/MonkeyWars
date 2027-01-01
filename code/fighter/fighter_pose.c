/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file fighter_pose.c
 * @brief The pose of pack characters. The motion clips blend by weights that move with time, and
 * those that step over the ground share one stride, which goes as fast as the ground does and never
 * faster than the clips were made. A swing, a stab or a throw eases over the upper body and back, and
 * pain does so over them. shoot adds to it once, the chest leans to the pitch of the look with the
 * arms and the weapon, and an aim solve turns the head.
 */
#include "fighter/fighter_pose.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "assets/pack_moves.h"
#include "motech/status.h"

enum {
    MOVE_IDLE, MOVE_RUN, MOVE_BACK, MOVE_LEFT, MOVE_RIGHT, MOVE_JUMP, MOVE_CLIMB, MOVE_SWIM_IDLE,
    MOVE_SWIM_FORWARD, MOVE_COUNT
};
/* The sample buffers: one for each motion, then these. */
enum {
    SAMPLE_STRIKE = MOVE_COUNT, SAMPLE_PAIN, SAMPLE_SHOOT, SAMPLE_DEATH, SAMPLE_RESULT, SAMPLE_COUNT
};

static const Pack_ClipId MOVE_CLIPS[MOVE_COUNT] = {
    PACK_CLIP_IDLE_BREATH,  PACK_CLIP_RUN,  PACK_CLIP_RUN_BACK, PACK_CLIP_STRAFE_LEFT,
    PACK_CLIP_STRAFE_RIGHT, PACK_CLIP_JUMP, PACK_CLIP_CLIMB,    PACK_CLIP_SWIM_IDLE,
    PACK_CLIP_SWIM_FORWARD};
/* The move of each class of attack. */
static const Pack_ClipId ATTACK_CLIPS[PACK_ATTACK_COUNT] = {PACK_CLIP_SHOOT, PACK_CLIP_SWING,
                                                            PACK_CLIP_STAB, PACK_CLIP_THROW};

constexpr float BLEND_SECONDS = 0.15f;       /* from one motion to the next */
constexpr float DEATH_BLEND_SECONDS = 0.15f; /* from the motions into death, on a cubic */
constexpr float RATE_LEAST = 0.4f;
constexpr float FULL_STROKE = 2.304f; /* metres a second at which swim plays in full */
constexpr float FULL_CLIMB = 4.608f;  /* the same for climb */
constexpr float STEP_LEAST = 0.8f; /* the least share of its pace a stride plays at, or it shortens */
constexpr float SOLE = 0.05f;      /* metres over the floor within which a foot carries the body */
constexpr float PACE_LEAST = 3.0f; /* metres a second. Below it the feet would patter */
constexpr float AIM_METRES = 20.0f;
constexpr float PAIN_SECONDS = 0.1f; /* the ease of pain at either end */
constexpr float STRIKE_SECONDS = 0.06f; /* that of a swing, a stab and a throw */
constexpr float HEAD_WEIGHT = 0.6f;
constexpr float PITCH_MOST = 1.04719755f; /* 60 degrees */
constexpr float STOPPED = -1.0f;          /* the time of a clip that does not play */

struct FighterRig {
    const MoTechAnimationApi *api;
    const Pack_Fighter *source;
    MoTechSkeletonId skeleton;
    MoTechClipId clips[PACK_CLIP_COUNT];
    float seconds[PACK_CLIP_COUNT];
    float ground[PACK_CLIP_COUNT]; /* the metres that a cycle of a motion that steps covers */
    MoTechTransform *scratch; /* one pose for the death clip */
    float (*inverse)[16];     /* the inverse bind matrices. The model itself goes to the renderer */
    int32_t *parents;
};

struct FighterPose {
    const FighterRig *rig;
    float weight[MOVE_COUNT], time[MOVE_COUNT];
    float stride; /* the share of a stride that is over, for all motions that step */
    float shoot, strike, pain, portrait, death;
    Pack_ClipId strike_clip; /* the swing, the stab or the throw that strike is the time of */
    float strike_rate;
    float fist; /* how far the weapon leans up in the hand */
    uint32_t shots, hurts;
    bool fresh;               /* no step since the reset */
    float *under;             /* the weight of each joint below the layer of pain */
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
        const int length = snprintf(why, capacity, "fighter pose: %s (%d)", reason, status);
        if (length < 0) {
            why[0] = '\0'; /* no text is better than half of one. The status still tells */
        }
    }
    return status;
}

/* The way of the body in a clip that steps over the ground, 0 for any other clip. */
static MoTechVec3 way_of(int id) {
    switch (id) {
    case PACK_CLIP_RUN:
        return motech_vec3(0.0f, 0.0f, 1.0f);
    case PACK_CLIP_RUN_BACK:
        return motech_vec3(0.0f, 0.0f, -1.0f);
    case PACK_CLIP_STRAFE_LEFT:
        return motech_vec3(-1.0f, 0.0f, 0.0f);
    case PACK_CLIP_STRAFE_RIGHT:
        return motech_vec3(1.0f, 0.0f, 0.0f);
    default:
        return motech_vec3(0.0f, 0.0f, 0.0f);
    }
}

/* The place of a joint in the space of the model, in one frame of a clip. */
static MoTechVec3 joint_place(const Pack_Fighter *source, const Pack_Clip *clip, uint32_t frame,
                              uint32_t joint) {
    const float (*rows)[7] = &clip->keys[(size_t)frame * source->joint_count];
    MoTechVec3 at = motech_vec3(rows[joint][0], rows[joint][1], rows[joint][2]);
    for (int32_t up = source->joints[joint].parent; up >= 0; up = source->joints[up].parent) {
        const float *row = rows[up];
        const MoTechQuat turn = motech_quat_normalize(motech_quat(row[3], row[4], row[5], row[6]));
        at = motech_vec3_add(motech_vec3(row[0], row[1], row[2]), motech_quat_rotate(turn, at));
    }
    return at;
}

/* The metres that a cycle of a clip covers. It runs on the spot, so a foot that stands on the floor
 * goes back as fast as the body would go on. A foot is what an ankle carries. */
static float ground_of(const Pack_Fighter *source, Pack_ClipId id, float seconds) {
    const Pack_Clip *clip = &source->clips[id];
    const MoTechVec3 way = way_of((int)id);
    if (motech_vec3_length(way) == 0.0f) {
        return 0.0f;
    }
    uint32_t bone[MOTECH_SKELETON_MAX_JOINTS];
    Pack_FighterCarriers(source, bone);
    float floor = INFINITY, stands = 0.0f, gone = 0.0f;
    for (int pass = 0; pass < 2; pass++) { /* the floor, then what goes on it */
        for (uint32_t j = 0; j < source->joint_count; j++) {
            if (bone[j] >= source->bone_count ||
                source->bones[bone[j]].anatomy != MOTECH_ANATOMY_ANKLE) {
                continue;
            }
            for (uint32_t k = 0; k < clip->frames; k++) {
                const MoTechVec3 here = joint_place(source, clip, k, j);
                if (pass == 0) {
                    floor = fminf(floor, here.y);
                    continue;
                }
                const MoTechVec3 next = joint_place(source, clip, (k + 1) % clip->frames, j);
                const float share =
                    fmaxf(1.0f - (fmaxf(here.y, next.y) - floor) / SOLE, 0.0f);
                stands += share;
                gone += share * motech_vec3_dot(motech_vec3_sub(here, next), way);
            }
        }
    }
    const float pace = stands > 0.0f ? gone / stands * clip->rate : 0.0f; /* none without a foot */
    return fmaxf(pace, PACE_LEAST) * seconds;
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
        rig->ground[id] = ground_of(rig->source, (Pack_ClipId)id, rig->seconds[id]);
        const MoTechClipDesc desc = {rig->skeleton, rig->seconds[id], tracks, joints};
        status = rig->api->clip_create(rig->api->self, &desc, &rig->clips[id]);
    }
    free(tracks);
    free(positions);
    free(rotations);
    return status;
}

int FighterRig_AddClip(FighterRig *rig, Pack_ClipId id, char *why, size_t capacity) {
    if (rig == nullptr || (unsigned)id >= PACK_CLIP_COUNT || rig->clips[id] != 0) {
        return refuse(why, capacity, "no such clip to add", MOTECH_ERR_INVALID);
    }
    const int status = make_clip(rig, (int)id);
    return status == MOTECH_OK ? MOTECH_OK : refuse(why, capacity, Pack_MoveNames[id], status);
}

/* Refuses a fighter whose model, joints and tags do not agree. */
static int check_source(const Pack_Fighter *source, char *why, size_t capacity) {
    const uint32_t joints = source->joint_count;
    if (joints == 0 || source->model.bone_count != joints) {
        return refuse(why, capacity, "the model and the rig differ in bones", MOTECH_ERR_FORMAT);
    }
    for (int tag = 0; tag < PACK_TAG_COUNT; tag++) {
        if (source->tags[tag].joint >= joints) {
            return refuse(why, capacity, "a tag names no joint", MOTECH_ERR_FORMAT);
        }
    }
    return MOTECH_OK;
}

int FighterRig_Begin(const MoTechAnimationApi *api, const Pack_Fighter *source, FighterRig **out,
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
    const int checked = check_source(source, why, capacity);
    if (checked != MOTECH_OK) {
        return checked;
    }
    const uint32_t joints = source->joint_count;
    FighterRig *rig = calloc(1, sizeof(*rig));
    if (rig == nullptr) {
        return refuse(why, capacity, "no memory", MOTECH_ERR_NOMEM);
    }
    rig->api = api;
    rig->source = source;
    rig->scratch = calloc(joints, sizeof(*rig->scratch));
    rig->inverse = calloc(joints, sizeof(*rig->inverse));
    rig->parents = calloc(joints, sizeof(*rig->parents));
    int status = MOTECH_ERR_NOMEM;
    const char *reason = "no memory";
    if (rig->scratch != nullptr && rig->inverse != nullptr && rig->parents != nullptr) {
        memcpy(rig->inverse, source->model.bind, joints * sizeof(*rig->inverse));
        for (uint32_t j = 0; j < joints; j++) {
            rig->parents[j] = source->joints[j].parent;
        }
        const MoTechSkeletonDesc desc = {source->joints, joints};
        status = api->skeleton_create(api->self, &desc, &rig->skeleton);
        reason = "the skeleton is refused";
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
    pose->under = calloc(joints, sizeof(*pose->under));
    pose->samples = calloc(joints * SAMPLE_COUNT, sizeof(*pose->samples));
    pose->joints = calloc(joints, sizeof(*pose->joints));
    pose->before = calloc(joints, sizeof(*pose->before));
    const bool sampled = pose->under != nullptr && pose->samples != nullptr;
    const bool placed = pose->joints != nullptr && pose->before != nullptr;
    if (!sampled || !placed) {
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
    free(pose->under);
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
    pose->stride = 0.0f;
    pose->shoot = STOPPED;
    pose->strike = STOPPED;
    pose->strike_clip = PACK_CLIP_SWING;
    pose->strike_rate = 1.0f;
    pose->fist = 0.0f;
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

/* What the legs do at a speed over the ground. */
typedef struct Gait {
    int ahead, across;            /* the two motions that step */
    float part_ahead, part_across; /* the weight of each. idle has the rest */
    float rate;                   /* strides a second */
} Gait;

/* Each motion takes the part of the strides that covers its part of the way, so a foot that stands
 * stays where it is. A slow fighter takes short steps. The steps of a strafe are short too, and the
 * game goes to the side faster than they reach. No stride plays faster than its clips were made, so
 * there the feet slide and the legs do not race. */
static Gait gait_of(const FighterRig *rig, const FighterInput *input) {
    const int ahead_motion = input->along < 0.0f ? MOVE_BACK : MOVE_RUN;
    const int across_motion = input->side > 0.0f ? MOVE_RIGHT : MOVE_LEFT;
    Gait out = {.ahead = ahead_motion, .across = across_motion};
    const Pack_ClipId ahead = MOVE_CLIPS[out.ahead], across = MOVE_CLIPS[out.across];
    const float strides_ahead = fabsf(input->along) / rig->ground[ahead];
    const float strides_across = fabsf(input->side) / rig->ground[across];
    const float strides = strides_ahead + strides_across;
    if (strides > 0.0f) {
        const float pace =
            strides_ahead * rig->seconds[ahead] + strides_across * rig->seconds[across];
        const float size = fminf(pace / STEP_LEAST, 1.0f);
        const float made = strides / pace; /* strides a second of the two clips at their own rate */
        out.part_ahead = size * strides_ahead / strides;
        out.part_across = size * strides_across / strides;
        out.rate = fminf(strides / size, made);
    }
    return out;
}

/* The speed in water or on a ladder as a share of the full one, whatever its direction. */
static float stroke_share(const FighterInput *input, float full) {
    return fminf(hypotf(input->along, input->side) / full, 1.0f);
}

/* The share of each motion that the input asks for. A ladder comes before water, water before air. */
static void wanted(const FighterInput *input, const Gait *gait, float out[MOVE_COUNT]) {
    memset(out, 0, MOVE_COUNT * sizeof(*out));
    if (input->climbing) {
        out[MOVE_CLIMB] = 1.0f;
        return;
    }
    if (input->swimming) {
        const float stroke = stroke_share(input, FULL_STROKE);
        out[MOVE_SWIM_IDLE] = 1.0f - stroke;
        out[MOVE_SWIM_FORWARD] = stroke;
        return;
    }
    if (!input->grounded) {
        out[MOVE_JUMP] = 1.0f;
        return;
    }
    out[MOVE_IDLE] = fmaxf(1.0f - gait->part_ahead - gait->part_across, 0.0f);
    out[gait->ahead] = gait->part_ahead;
    out[gait->across] = gait->part_across;
}

/* How fast the strokes of a clip play. Water and a ladder have one clip for both ways, so it plays
 * backward for a fighter that swims back or climbs down. */
static float stroke_rate(const FighterInput *input, float full) {
    const float pace = fmaxf(RATE_LEAST, stroke_share(input, full));
    return input->along < 0.0f ? -pace : pace;
}

/* How fast a motion that takes no steps plays. climb stands still while the fighter does. */
static float play_rate(int move, const FighterInput *input) {
    switch (move) {
    case MOVE_SWIM_FORWARD:
        return stroke_rate(input, FULL_STROKE);
    case MOVE_CLIMB:
        return stroke_share(input, FULL_CLIMB) > 0.0f ? stroke_rate(input, FULL_CLIMB) : 0.0f;
    default:
        return 1.0f;
    }
}

static bool steps(int move) {
    switch (move) {
    case MOVE_RUN:
    case MOVE_BACK:
    case MOVE_LEFT:
    case MOVE_RIGHT:
        return true;
    default:
        return false;
    }
}

/* Moves the stride on. A fighter that sets off starts a new one. */
static void take_stride(FighterPose *pose, float rate, float seconds) {
    float weight = 0.0f;
    for (int i = 0; i < MOVE_COUNT; i++) {
        weight += steps(i) ? pose->weight[i] : 0.0f;
    }
    pose->stride = weight > 0.0f ? fmodf(pose->stride + seconds * rate, 1.0f) : 0.0f;
}

static void move_weights(FighterPose *pose, const FighterInput *input, float seconds) {
    float target[MOVE_COUNT];
    const Gait gait = gait_of(pose->rig, input);
    wanted(input, &gait, target);
    take_stride(pose, gait.rate, seconds);
    const float step = seconds / BLEND_SECONDS;
    for (int i = 0; i < MOVE_COUNT; i++) {
        const bool silent = pose->weight[i] == 0.0f;
        const float gap = target[i] - pose->weight[i];
        pose->weight[i] = fabsf(gap) <= step ? target[i] : pose->weight[i] + copysignf(step, gap);
        if (steps(i)) {
            pose->time[i] = pose->stride * pose->rig->seconds[MOVE_CLIPS[i]];
            continue;
        }
        /* a motion that comes in starts at its first frame */
        pose->time[i] = silent ? 0.0f
                               : fold(pose->rig, MOVE_CLIPS[i],
                                      pose->time[i] + seconds * play_rate(i, input));
    }
}

/* The share of the upper body that a clip has at a time. It eases in from what lies below it and out
 * to that. */
static float eased(const FighterPose *pose, Pack_ClipId id, float time, float seconds) {
    if (time < 0.0f) {
        return 0.0f;
    }
    const float left = pose->rig->seconds[id] - time;
    return fminf(fminf(time, left) / seconds, 1.0f);
}

/* An attack and pain play once from the step that sees their counter change. */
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

/* Starts the move of an attack that was counted, and moves on the one that plays. A move that would
 * outlast the time to the next attack plays faster. */
static void attack(FighterPose *pose, const FighterInput *input, float seconds) {
    const bool counted = !pose->fresh && input->shots != pose->shots;
    const bool strikes = counted && input->attack != PACK_ATTACK_SHOT;
    if (strikes) {
        pose->strike_clip = ATTACK_CLIPS[input->attack];
        const float length = pose->rig->seconds[pose->strike_clip];
        pose->strike_rate =
            input->attack_seconds > 0.0f ? fmaxf(length / input->attack_seconds, 1.0f) : 1.0f;
    }
    pose->shoot = once(pose, PACK_CLIP_SHOOT, pose->shoot, seconds, counted && !strikes);
    pose->strike =
        once(pose, pose->strike_clip, pose->strike, seconds * pose->strike_rate, strikes);
}

/* Adds a clip that has a share of the upper body to the layers. */
static int add_upper(const FighterPose *pose, Pack_ClipId id, float time, int into, float share,
                     MoTechBlendLayer *layers, size_t *count) {
    if (share <= 0.0f) {
        return MOTECH_OK;
    }
    layers[(*count)++] =
        (MoTechBlendLayer){buffer(pose, into), pose->rig->source->upper, share, 0};
    return sample(pose, id, time, into);
}

static int blend_body(FighterPose *pose) {
    const FighterRig *rig = pose->rig;
    const float pain = eased(pose, PACK_CLIP_PAIN, pose->pain, PAIN_SECONDS);
    const float strike =
        (1.0f - pain) * eased(pose, pose->strike_clip, pose->strike, STRIKE_SECONDS);
    const float over = pain + strike;
    pose->fist = pose->strike_clip == PACK_CLIP_SWING ? strike : 0.0f;
    const float *under = over > 0.0f ? pose->under : nullptr;
    for (uint32_t j = 0; j < rig->source->joint_count; j++) {
        pose->under[j] = fmaxf(0.0f, 1.0f - over * rig->source->upper[j]);
    }
    MoTechBlendLayer layers[MOVE_COUNT + 3];
    size_t count = 0;
    for (int i = 0; i < MOVE_COUNT; i++) {
        if (pose->weight[i] > 0.0f) {
            const int sampled = sample(pose, MOVE_CLIPS[i], pose->time[i], i);
            if (sampled != MOTECH_OK) {
                return sampled;
            }
            layers[count++] = (MoTechBlendLayer){buffer(pose, i), under, pose->weight[i], 0};
        }
    }
    int status =
        add_upper(pose, pose->strike_clip, pose->strike, SAMPLE_STRIKE, strike, layers, &count);
    if (status == MOTECH_OK) {
        status = add_upper(pose, PACK_CLIP_PAIN, pose->pain, SAMPLE_PAIN, pain, layers, &count);
    }
    if (status != MOTECH_OK) {
        return status;
    }
    if (pose->shoot >= 0.0f) {
        status = sample(pose, PACK_CLIP_SHOOT, pose->shoot, SAMPLE_SHOOT);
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

/* Leans the chest by the pitch, with the arms and the weapon. The clips hold the weapon level on
 * the line of fire, so it then points at the pitch. The sway of a run, the kick of a shot and the
 * flinch of pain stay in the lean. */
static void lean(FighterPose *pose, float pitch) {
    const Pack_Fighter *source = pose->rig->source;
    const uint32_t chest = source->tags[PACK_TAG_CHEST].joint;
    const int32_t parent = source->joints[chest].parent;
    const MoTechQuat up = motech_quat(-sinf(pitch * 0.5f), 0.0f, 0.0f, cosf(pitch * 0.5f));
    MoTechQuat turned = motech_quat_mul(up, pose->joints[chest].rotation);
    if (parent >= 0) {
        turned = motech_quat_mul(motech_quat_inverse(pose->joints[parent].rotation), turned);
    }
    buffer(pose, SAMPLE_RESULT)[chest].rotation = motech_quat_normalize(turned);
    place(pose);
}

/* Turns the head so that the line from its tag along its facing runs at the pitch. The turn of the
 * tag holds the axes of the model at rest. */
static int look(FighterPose *pose, float pitch) {
    const FighterRig *rig = pose->rig;
    const Pack_Tag *tag = &rig->source->tags[PACK_TAG_HEAD];
    MoTechPose from;
    FighterRig_Tag(rig, pose->joints, PACK_TAG_HEAD, &from);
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
        .weight = HEAD_WEIGHT};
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
    attack(pose, input, seconds);
    /* a flinch plays out, so a stream of hits does not hold a fighter in its first frames */
    pose->pain = once(pose, PACK_CLIP_PAIN, pose->pain, seconds,
                      !pose->fresh && input->hurts != pose->hurts && pose->pain < 0.0f);
    int status = blend_body(pose);
    if (status != MOTECH_OK) {
        return status;
    }
    place(pose);
    const float pitch = fminf(fmaxf(input->pitch, -PITCH_MOST), PITCH_MOST);
    lean(pose, pitch);
    return look(pose, pitch);
}

/* The share of a clip that comes in, for the share of its time that is over. It starts and ends
 * level, so the body does not jerk out of its motions or into the clip. */
static float ease(float over) {
    const float s = fminf(over, 1.0f);
    return s * s * (3.0f - 2.0f * s);
}

/* death takes over from the motions that ran, plays once and holds its last frame. */
static int step_death(FighterPose *pose, float seconds) {
    const FighterRig *rig = pose->rig;
    pose->fist = 0.0f;
    pose->death = pose->death < 0.0f ? 0.0f : fold(rig, PACK_CLIP_DEATH, pose->death + seconds);
    const float share = ease(pose->death / DEATH_BLEND_SECONDS);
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

static bool time_ok(float seconds) {
    return isfinite(seconds) && seconds >= 0.0f;
}

int FighterPose_Step(FighterPose *pose, const FighterInput *input, float seconds) {
    if (pose == nullptr || input == nullptr || !time_ok(seconds)) {
        return MOTECH_ERR_INVALID;
    }
    if (!isfinite(input->along) || !isfinite(input->side) || !isfinite(input->pitch)) {
        return MOTECH_ERR_INVALID;
    }
    if ((unsigned)input->attack >= PACK_ATTACK_COUNT || !time_ok(input->attack_seconds)) {
        return MOTECH_ERR_INVALID;
    }
    const size_t bytes = pose->rig->source->joint_count * sizeof(*pose->joints);
    memcpy(pose->before, pose->joints, bytes);
    int status;
    if (input->portrait) {
        status = step_portrait(pose, seconds);
    } else {
        status = input->dead ? step_death(pose, seconds) : step_match(pose, input, seconds);
    }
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

const MoTechPose *FighterPose_Joints(const FighterPose *pose) {
    return pose->joints;
}

float FighterPose_Fist(const FighterPose *pose) {
    return pose->fist;
}

const MoTechPose *FighterPose_Before(const FighterPose *pose) {
    return pose->before;
}

int FighterRig_Death(const FighterRig *rig, float seconds, MoTechPose *places, size_t joint_count) {
    if (rig == nullptr || places == nullptr || !time_ok(seconds)) {
        return MOTECH_ERR_INVALID;
    }
    if (joint_count != rig->source->joint_count) {
        return MOTECH_ERR_INVALID;
    }
    const int status =
        rig->api->sample(rig->api->self, rig->clips[PACK_CLIP_DEATH],
                         fminf(seconds, rig->seconds[PACK_CLIP_DEATH]), rig->scratch, joint_count);
    if (status != MOTECH_OK) {
        return status;
    }
    for (size_t j = 0; j < joint_count; j++) {
        const MoTechPose own = {rig->scratch[j].position, rig->scratch[j].rotation};
        const int32_t parent = rig->parents[j];
        places[j] = parent < 0 ? own : compose(places[parent], own);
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
