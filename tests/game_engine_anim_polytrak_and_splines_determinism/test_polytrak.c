/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Packed curves, the keyframe samplers, root motion with its loop and clamp, the posed clip and the
 * blend of two tracks, all over one synthetic animation resource. */
#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/ANIMATION_TRACK.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/STREAM.H"
#include "COMMON/VECTOR4F.H"
#include "GAME/SOUNDINFO.H"
#include "PORT/ANIM_CLIP.H"
#include "determinism.h"

#include <math.h>

extern uint64_t Polytrak2_ByteAddressToBitAddress(const void *byteAddress);
extern void Polytrak2_WriteBitsAtAddress(uint64_t bitAddress, u32 bitCount, u32 fieldValue);
extern void Polytrak2_InitializePackedCurve(PackedCurveSegment *curve, uint64_t *stream);
extern float Polytrak2_EvaluateAnimationCurve(Stream *stream, float time);
extern void Bitarray_ExpandCurveSamples(uint64_t *stream, float *out, int frames);
extern s32 Polytrak2_ExpandAnimationTracks(const void *source, void *buffer, s32 tracks,
                                           s32 channels, s32 radius, s32 encoding);
extern void Polytrak2_SampleVectorTrack(struct Anim *anim, s32 index, f32 time, CVector3 *out);
extern void Polytrak2_SampleRotationTrack(struct Anim *anim, s32 index, f32 time, CQuatern *out);
extern void Gastate_AdvanceRootMotion(struct Anim *anim, CVector3 *translation, f32 *angle,
                                      LevelActor *actor, f32 frameStep);
extern void Gastate_PrepareAnimationFrames(struct Anim *anim, AnimInfo *frames);
extern void Polytrak2_InterpolateJointTranslation(void *frames, s32 joint, void *translation);
extern void Polytrak2_InterpolateJointQuaternion(void *frames, s32 joint, void *rotation);
extern void Graphu64_InterpolateQuaternionArc(CQuatern *out, f32 amount, CQuatern *from,
                                              CQuatern *to);
extern f32 Graphu64_InterpolateWrappedValue(f32 fraction, f32 first, f32 second);
extern void Graphu64_InterpolateVector(void *out, f32 fraction, void *from, void *to);
extern void *GetPackSection(void *table, s32 index);
extern float g_frameElapsedTime;
extern s32 g_motionTrackDecodeTranslation;
extern s32 g_motionTrackSourceFrameCount;
extern s32 g_motionTrackRotationFrameCount;

enum {
    FRAMES = 9,
    JOINTS = 2,
    ROOT_JOINT = 0,
    TURNING_JOINT = 1,
    NOT_LOOPING = 0xFFFF,
    PACK_WORDS = 512,
    CURVE_WORDS = 256,
    SEGMENTS = 6,
    VALUE_BITS_PER_KEY = 8,
    TRACKS = 2,
    TRACK_CHANNELS = 4,
    EXPANDED_WORDS = 256
};

static const int k_segmentLengths[SEGMENTS] = {5, 1, 7, 3, 2, 6};

/* ---- Packed curves ---- */

static void put_bits(uint32_t *words, size_t *position, unsigned int width, uint32_t value) {
    Polytrak2_WriteBitsAtAddress(Polytrak2_ByteAddressToBitAddress(words) + *position, width,
                                 value);
    *position += width;
}

static uint32_t float_word(float value) {
    uint32_t word;

    memcpy(&word, &value, sizeof word);
    return word;
}

static int curve_samples(void) {
    int total = 0;

    for (int i = 0; i < SEGMENTS; i++) {
        total += k_segmentLengths[i];
    }
    return total;
}

static uint32_t key_value(int input, int segment, int key) {
    return (uint32_t)((input * 53 + segment * 71 + key * 29 + 11) % 256);
}

/* Segment count, the value range as two floats, the key width, then per segment its length and four
 * keys. */
static void write_curve(uint32_t *words, size_t *position, int input) {
    put_bits(words, position, 6, SEGMENTS);
    put_bits(words, position, 32, float_word(-4.0f - (float)input));
    put_bits(words, position, 32, float_word(6.0f + (float)input));
    put_bits(words, position, 6, VALUE_BITS_PER_KEY);
    for (int segment = 0; segment < SEGMENTS; segment++) {
        put_bits(words, position, 6, (uint32_t)k_segmentLengths[segment]);
        for (int key = 0; key < 4; key++) {
            put_bits(words, position, VALUE_BITS_PER_KEY, key_value(input, segment, key));
        }
    }
}

static uint64_t curve_scenario(int input, int hz, int poison) {
    uint32_t words[CURVE_WORDS];
    float expanded[64 * 4];
    PackedCurveSegment curve;
    uint64_t cursor;
    size_t position = 0;
    const int total = curve_samples();
    Digest digest;

    Digest_Start(&digest);
    memset(words, 0, sizeof words);
    write_curve(words, &position, input);
    g_motionTrackDecodeTranslation = 1;

    memset(&curve, poison, sizeof curve);
    cursor = Polytrak2_ByteAddressToBitAddress(words);
    Polytrak2_InitializePackedCurve(&curve, &cursor);
    const float first = -4.0f - (float)input +
                        (float)key_value(input, 0, 0) * (10.0f + 2.0f * (float)input) / 255.0f;
    Test_Check(fabsf(Polytrak2_EvaluateAnimationCurve((Stream *)&curve, 0.0f) - first) < 1e-4f,
               "the curve starts on its first key");

    /* Forward over the whole curve, then backward, which seeks from the first segment again. */
    for (int tick = 0; tick <= hz; tick++) {
        const float time = (float)(total - 1) * (float)tick / (float)hz;
        const float value = Polytrak2_EvaluateAnimationCurve((Stream *)&curve, time);
        const float back =
            Polytrak2_EvaluateAnimationCurve((Stream *)&curve, (float)(total - 1) - time);

        Test_Check(isfinite(value) && isfinite(back), "curve values are finite");
        DIGEST_VALUE(&digest, value);
        DIGEST_VALUE(&digest, back);
    }

    memset(expanded, poison, sizeof expanded);
    cursor = Polytrak2_ByteAddressToBitAddress(words);
    Bitarray_ExpandCurveSamples(&cursor, expanded, total);
    Test_Check(cursor == Polytrak2_ByteAddressToBitAddress(words) + position,
               "expanding a curve ends on the bit after its last segment");
    for (int i = total - 1; i >= 0; i--) {
        const float value = Polytrak2_EvaluateAnimationCurve((Stream *)&curve, (float)i);

        const float sample = expanded[(size_t)i * 4];

        Test_Check(float_word(value) == float_word(sample),
                   "expanded samples equal the evaluated ones");
        DIGEST_VALUE(&digest, sample);
    }
    return digest.hash;
}

/* Rebuilds smoothed, normalized rotation tracks from their packed curves. */
static uint64_t expand_scenario(int input, int hz, int poison) {
    uint32_t words[CURVE_WORDS * 4];
    uint32_t pack[EXPANDED_WORDS];
    size_t position = 0;
    const int radius = 1 + hz % 3;
    /* The frame count follows the tick rate and stays inside the curve. */
    const int frameCount = 6 + hz % 17;
    Digest digest;

    Digest_Start(&digest);
    memset(words, 0, sizeof words);
    for (int i = 0; i < TRACKS * TRACK_CHANNELS; i++) {
        put_bits(words, &position, 31, 0);
        write_curve(words, &position, input + i);
    }
    memset(pack, poison, sizeof pack);
    g_motionTrackDecodeTranslation = 1;
    g_motionTrackSourceFrameCount = frameCount;
    g_motionTrackRotationFrameCount = frameCount;
    Test_Check(Polytrak2_ExpandAnimationTracks(words, pack, TRACKS, TRACK_CHANNELS, radius, 0) == 1,
               "the tracks expand");
    for (int track = 0; track < TRACKS; track++) {
        const float *samples = GetPackSection(pack, track);

        for (int frame = 0; frame < frameCount; frame++) {
            const float *q = samples + (size_t)frame * 4;
            const float length = q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3];

            Test_Check(fabsf(length - 1.0f) < 1e-4f, "expanded rotations are unit quaternions");
            Digest_Bytes(&digest, q, 4 * sizeof *q);
        }
    }
    return digest.hash;
}

/* ---- The animation resource ---- */

typedef struct {
    int loopStart;
    float rate;
    float stride;
} ClipSpec;

static void set_word(uint32_t *pack, size_t at, uint32_t value) {
    pack[at] = value;
}

/* A channel pack of one channel: the count, its offset and the end, then the records at byte 16. */
static size_t write_channel(uint32_t *out, int rotation, float stride) {
    set_word(out, 0, 1);
    set_word(out, 1, 16);
    set_word(out, 2, 16 + FRAMES * 16);
    set_word(out, 3, 0);
    for (int frame = 0; frame < FRAMES; frame++) {
        float record[4] = {0.0f, 0.0f, 0.0f, 0.0f};

        if (rotation) {
            record[2] = sinf(0.15f * (float)frame * stride);
            record[3] = cosf(0.15f * (float)frame * stride);
        } else {
            record[0] = stride * (float)frame;
            record[1] = stride * (float)(frame * frame) * 0.25f;
            record[2] = 1.0f;
        }
        memcpy(out + 4 + (size_t)frame * 4, record, sizeof record);
    }
    return 4 + FRAMES * 4;
}

/* Sections: angle keys, joint channel indices, constant poses, root clip, events (none) and the
 * motion pack. */
static void write_resource(uint32_t *pack, const ClipSpec *clip) {
    size_t at = 8;

    memset(pack, 0, PACK_WORDS * sizeof *pack);
    pack[0] = 6;

    pack[1] = (uint32_t)(at * 4);
    int16_t *angles = (int16_t *)(pack + at + 2);
    for (int frame = 0; frame < FRAMES; frame++) {
        angles[frame] = (int16_t)(frame * 900);
    }
    at += 2 + (FRAMES + 1) / 2;

    pack[2] = (uint32_t)(at * 4);
    pack[at] = 4;
    pack[at + 1] = JOINTS;
    int16_t *keys = (int16_t *)(pack + at + 2);
    keys[0] = 0;
    keys[1] = -1;
    keys[2] = -1;
    keys[3] = 0;
    at += 2 + JOINTS;

    pack[3] = (uint32_t)(at * 4);
    pack[at] = 20;
    pack[at + 1] = JOINTS;
    for (int joint = 0; joint < JOINTS; joint++) {
        uint32_t *record = pack + at + 2 + (size_t)joint * 5;
        const float position[3] = {(float)joint, 2.0f, 3.0f};
        const int16_t rotation[4] = {0, 0, 0, 32767};

        memcpy(record, position, sizeof position);
        memcpy(record + 3, rotation, sizeof rotation);
    }
    at += 2 + JOINTS * 5;

    pack[4] = (uint32_t)(at * 4);
    pack[at] = 1;
    pack[at + 1] = 12;
    pack[at + 2] = 24;
    pack[at + 3] = (uint32_t)FRAMES | ((uint32_t)clip->loopStart * 65536u);
    pack[at + 5] = float_word(clip->rate);
    at += 6;

    pack[5] = (uint32_t)(at * 4);
    at += 2;

    pack[6] = (uint32_t)(at * 4);
    uint32_t *motion = pack + at;
    motion[0] = 3;
    motion[1] = 20;
    motion[2] = 52;
    uint32_t *header = motion + 5;
    header[1] = FRAMES;
    header[4] = 1;
    header[5] = 1;
    header[6] = float_word((float)FRAMES);
    header[7] = float_word(1.0f);
    size_t end = 13;
    end += write_channel(motion + end, 0, clip->stride);
    motion[3] = (uint32_t)(end * 4);
    end += write_channel(motion + end, 1, clip->stride);
    motion[4] = (uint32_t)(end * 4);
    at += end;
    pack[7] = (uint32_t)(at * 4);
    Test_Check(at <= PACK_WORDS, "the resource fits its buffer");
}

typedef struct {
    uint32_t pack[PACK_WORDS];
    CacheResourceNode node;
    struct Anim anim;
} Track;

static void start_track(Track *track, const ClipSpec *clip, int poison) {
    memset(track, poison, sizeof *track);
    write_resource(track->pack, clip);
    track->node.data = track->pack;
    track->node.flags = 0x100;
    track->anim.time = 0.0f;
    track->anim.current = 0;
    track->anim.next = 0;
    track->anim.frames = FRAMES;
    track->anim.blending = 0;
    track->anim.active = 1;
    track->anim.length = clip->loopStart;
    track->anim.resource = (struct AnimationResourceHeader *)&track->node;
}

typedef struct {
    CVector3 root;
    float turn;
    CVector3 translation;
    CQuatern rotation;
} Pose;

/* One tick: root motion, then the pose through the native clip and through the pack samplers. */
static void step_track(Track *track, LevelActor *actor, Pose *pose, Digest *digest, int poison) {
    AnimInfo frames;
    Triple translation;
    CQuatern posed;
    CVector3 constant;
    float angle;

    memset(&frames, poison, sizeof frames);
    memset(&angle, poison, sizeof angle);
    memset(&pose->root, poison, sizeof pose->root);
    Gastate_AdvanceRootMotion(&track->anim, &pose->root, &angle, actor, g_frameElapsedTime);
    pose->turn = angle;
    Test_Check(track->anim.time >= 0.0f && track->anim.time <= (float)(FRAMES - 1),
               "the play head stays in the clip");

    Gastate_PrepareAnimationFrames(&track->anim, &frames);
    Test_Check(frames.boneIndexPairs != NULL, "the resource decodes to a clip");
    Polytrak2_InterpolateJointTranslation(&frames, ROOT_JOINT, &translation);
    Polytrak2_InterpolateJointQuaternion(&frames, TURNING_JOINT, &posed);
    Polytrak2_SampleVectorTrack(&track->anim, TURNING_JOINT, track->anim.time, &constant);
    Test_Check(constant.x == 1.0f && constant.y == 2.0f && constant.z == 3.0f,
               "a joint without a channel holds still");
    Polytrak2_SampleRotationTrack(&track->anim, TURNING_JOINT, track->anim.time, &pose->rotation);
    Polytrak2_SampleVectorTrack(&track->anim, ROOT_JOINT, track->anim.time, &pose->translation);

    DIGEST_VALUE(digest, track->anim.time);
    DIGEST_VALUE(digest, track->anim.active);
    DIGEST_VALUE(digest, track->anim.blending);
    DIGEST_VALUE(digest, pose->root);
    DIGEST_VALUE(digest, pose->turn);
    DIGEST_VALUE(digest, pose->translation);
    DIGEST_VALUE(digest, pose->rotation);
    DIGEST_VALUE(digest, translation);
    DIGEST_VALUE(digest, posed);
    DIGEST_VALUE(digest, frames.frameBlend);
    DIGEST_VALUE(digest, frames.rotationFirst);
    DIGEST_VALUE(digest, frames.rotationNext);
}

/* Looping at two speeds, clamping at the last frame and looping from a later frame. */
static const ClipSpec k_clips[] = {
    {NOT_LOOPING, 1.3f, 1.0f},
    {NOT_LOOPING, 3.1f, 1.0f},
    {FRAMES - 1, 3.1f, 1.0f},
    {2, 3.1f, 1.5f},
};
enum { CLIPS = sizeof k_clips / sizeof k_clips[0], CLAMPING = 2 };

/* One second of ticks. A second advances the play head by four frames per unit of clip rate at
 * every tick rate. */
static uint64_t clip_scenario(int input, int hz, int poison) {
    static Track track;
    static LevelActor actor;
    const ClipSpec *clip = &k_clips[input];
    Pose pose;
    Digest digest;

    Digest_Start(&digest);
    start_track(&track, clip, poison);
    memset(&actor, poison, sizeof actor);
    actor.flags = 0;
    g_frameElapsedTime = 60.0f / (float)hz;
    for (int tick = 0; tick < hz; tick++) {
        step_track(&track, &actor, &pose, &digest, poison);
    }

    const float last = (float)(FRAMES - 1);
    const float restart = clip->loopStart == NOT_LOOPING ? 0.0f : (float)clip->loopStart;
    float expected = 4.0f * clip->rate;
    if (expected > last) {
        expected = input == CLAMPING ? last : restart + expected - last;
    }
    Test_Check(fabsf(track.anim.time - expected) < 0.01f,
               "speed, loop and clamp do not depend on the tick rate");
    Test_Check((track.anim.active == 0) == (input == CLAMPING), "only the clamped clip stops");

    Anim_ClipDropNode(&track.node);
    Test_Check(pack_anim_live_blocks() == 0, "dropping the node frees the decoded clip");
    return digest.hash;
}

/* A quarter second blend from one running clip to another. */
static uint64_t blend_scenario(int input, int hz, int poison) {
    static Track from;
    static Track to;
    static LevelActor actor;
    const ClipSpec outgoing = {NOT_LOOPING, 1.3f, 1.0f};
    const ClipSpec incoming = {NOT_LOOPING, 2.0f + (float)input, 1.5f};
    const int blendTicks = hz / 4;
    Pose a;
    Pose b;
    Digest digest;

    Digest_Start(&digest);
    start_track(&from, &outgoing, poison);
    start_track(&to, &incoming, poison);
    memset(&actor, poison, sizeof actor);
    actor.flags = 0;
    g_frameElapsedTime = 60.0f / (float)hz;
    for (int tick = 0; tick <= blendTicks; tick++) {
        const float weight = (float)tick / (float)blendTicks;
        CQuatern rotation;
        CVector3 position;

        step_track(&from, &actor, &a, &digest, poison);
        step_track(&to, &actor, &b, &digest, poison);
        memset(&rotation, poison, sizeof rotation);
        memset(&position, poison, sizeof position);
        Graphu64_InterpolateQuaternionArc(&rotation, weight, &a.rotation, &b.rotation);
        Graphu64_InterpolateVector(&position, weight, &a.translation, &b.translation);
        const float turn = Graphu64_InterpolateWrappedValue(weight, a.turn, b.turn);
        DIGEST_VALUE(&digest, rotation);
        DIGEST_VALUE(&digest, position);
        DIGEST_VALUE(&digest, turn);
        if (tick == blendTicks) {
            Test_Check(fabsf(position.x - b.translation.x) < 1e-4f &&
                           fabsf(position.y - b.translation.y) < 1e-4f,
                       "a finished blend is the incoming pose");
        }
    }
    Anim_ClipDropNode(&from.node);
    Anim_ClipDropNode(&to.node);
    Test_Check(pack_anim_live_blocks() == 0, "both clips are freed");
    return digest.hash;
}

int main(void) {
    Determinism_Check(curve_scenario, 3, "curve");
    Determinism_Check(expand_scenario, 2, "expand");
    Determinism_Check(clip_scenario, CLIPS, "clip");
    Determinism_Check(blend_scenario, 2, "blend");
    return 0;
}
