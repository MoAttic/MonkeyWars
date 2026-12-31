/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The animation decoders and samplers of the real game library on short, damaged and out of range input: they stay inside
 * their buffers and give finite numbers. */
#include "COMMON/ACTORRESOURCEHEADER.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "PORT/ANIM_CLIP.H"
#include "COMMON/STREAM.H"
#include "COMMON/WORLD.H"
#include "GAME/SOUNDINFO.H"
#include "SYSTEM/POLYTRAK2_DECODESCALARSAMPLES_DATA.H"
#include "SYSTEM/POLYTRAK2_INTERPOLATEJOINTQUATERNION.H"
#include "test_check.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

extern void Polytrak2_InterpolateJointTranslation(void *track, s32 joint, void *translation);
extern void Polytrak2_InitializePackedCurve(void *curve, uint64_t *stream);
extern float Polytrak2_EvaluateAnimationCurve(Stream *stream, float time);
extern s32 Polytrak2_ExpandAnimationTracks(const void *source, void *buffer, s32 tracks, s32 channels, s32 radius,
                                           s32 encoding);
extern f32 Polytrak2_ReadQuantizedFloatAndAdvance(uint64_t *stream, Polytrak2QuantizationRange range);
extern void Polytrak2_InitializeOutputPack(void *pack, s32 sections);
extern char *Polytrak2_AppendOutputPackSection(Pack *pack, const void *source, s32 size);
extern s32 Bitarray_GetQuantizationBitCount(f32 error);
extern void Polytrak2_SampleVectorTrack(Anim *anim, s32 index, f32 time, CVector3 *out);
extern void Gastate_AdvanceRootMotion(Anim *track, CVector3 *moved, f32 *turned, LevelActor *actor, f32 frameStep);
extern s32 g_motionTrackDecodeTranslation;
extern f32 g_frameElapsedTime;
extern f32 g_rootMotionFrameAdvanceScale;

/** A field that ends its buffer is read without touching the word after it. */
static void check_bits(void)
{
    u32 *word = malloc(sizeof *word);
    if (!word)
        abort();
    *word = 0xA5C3F00FU;
    const uint64_t at = Polytrak2_ByteAddressToBitAddress(word);
    Test_Check((u32)Polytrak2_ReadBitsAtAddress(at, 32) == 0xA5C3F00FU, "a whole last word is read");
    Test_Check(Polytrak2_ReadBitsAtAddress(at + 24, 8) == 0xA5, "the last byte of a buffer is read");
    Test_Check(Polytrak2_ReadBitsAtAddress(at + 32, 0) == 0, "a field of no bits at the end reads nothing");
    Polytrak2_WriteBitsAtAddress(at + 32, 0, 1U);
    free(word);
    Test_Check(Polytrak2_UnpackUnitValue(5.0f, 0) == 0.0f, "a unit of no bits is no division by zero");
    Test_Check(Polytrak2_UnpackUnitValue(63.0f, 6) == 1.0f, "a full six bit code is one");
}

/** A track that does not move has a field of no bits and decodes to its value. */
static void check_quantized(void)
{
    u32 words[2] = {0, 0};
    uint64_t cursor = Polytrak2_ByteAddressToBitAddress(words);
    const Polytrak2QuantizationRange still = Polytrak2_ComputeQuantizationRange(3.0f, 3.0f, 0.1f);
    Test_Check(still.value == 0U, "a range of no size needs no bits");
    Test_Check(Polytrak2_ReadQuantizedFloatAndAdvance(&cursor, still) == 3.0f, "a field of no bits is the value");

    const Polytrak2QuantizationRange unit = {.value = 8U, .start = 0.0f, .delta = 1.0f};
    Polytrak2_WriteQuantizedFloatAtAddress(cursor, unit, 9.0f);
    Test_Check(Polytrak2_ReadQuantizedFloatAtAddress(cursor, unit) == 1.0f, "a value past its range takes the last code");
    Polytrak2_WriteQuantizedFloatAtAddress(cursor, unit, -9.0f);
    Test_Check(Polytrak2_ReadQuantizedFloatAtAddress(cursor, unit) == 0.0f, "a value before its range takes the first");
    Polytrak2_WriteQuantizedFloatAtAddress(cursor, (Polytrak2QuantizationRange){8U, 2.0f, 0.0f}, 2.0f);
    Test_Check(Polytrak2_ReadQuantizedFloatAtAddress(cursor, unit) == 0.0f, "a range of no size writes the first code");

    Test_Check(Polytrak2_ComputeQuantizationRange(0.0f, 10.0f, 0.0f).value == 31U, "no error takes the widest field");
    Test_Check(Polytrak2_ComputeQuantizationRange(0.0f, 3.0f, 0.5f).value == 2U, "four levels take two bits");
    Test_Check(Polytrak2_ComputeQuantizationRange(0.0f, NAN, 0.5f).value == 0U, "no number gives an empty range");
    Test_Check(Bitarray_GetQuantizationBitCount(0.0f) == 31, "a bound of zero ends");
}

static uint32_t curve_words[16];

/** Appends a field to the curve stream. */
static void put(uint64_t *cursor, u32 width, u32 value) { Polytrak2_WriteBitsAndAdvance(cursor, width, value); }

/** A curve of two segments holds its last sample past its end and its first before its start. */
static void check_curve(void)
{
    uint64_t cursor = Polytrak2_ByteAddressToBitAddress(curve_words);
    u32 bits;
    const f32 low = 0.0f, high = 63.0f;
    put(&cursor, 6, 2); /* segments */
    memcpy(&bits, &low, 4);
    put(&cursor, 32, bits);
    memcpy(&bits, &high, 4);
    put(&cursor, 32, bits);
    put(&cursor, 6, 6); /* sample width */
    for (u32 segment = 0; segment < 2; ++segment) {
        put(&cursor, 6, 4); /* samples in the segment */
        for (int i = 0; i < 4; ++i)
            put(&cursor, 6, segment == 0 ? 10 : 20);
    }
    PackedCurveSegment curve;
    uint64_t stream = Polytrak2_ByteAddressToBitAddress(curve_words);
    g_motionTrackDecodeTranslation = 1;
    Polytrak2_InitializePackedCurve(&curve, &stream);
    Stream *s = (Stream *)&curve;
    Test_Check(fabsf(Polytrak2_EvaluateAnimationCurve(s, 1.0f) - 10.0f) < 0.01f, "the first segment");
    Test_Check(fabsf(Polytrak2_EvaluateAnimationCurve(s, 5.0f) - 20.0f) < 0.01f, "the second segment");
    Test_Check(fabsf(Polytrak2_EvaluateAnimationCurve(s, 5000.0f) - 20.0f) < 0.01f, "past the end holds the last sample");
    Test_Check(fabsf(Polytrak2_EvaluateAnimationCurve(s, -3.0f) - 10.0f) < 0.01f, "before the start is the start");
    Test_Check(fabsf(Polytrak2_EvaluateAnimationCurve(s, NAN) - 10.0f) < 0.01f, "no time is the start");
}

/** Raw float tracks expand under any smoothing radius, without numbers that are none. */
static void check_expand(void)
{
    enum { FRAMES = 2, CHANNELS = 4, BITS = CHANNELS * (31 + FRAMES * 32) };
    u32 *source = calloc((BITS + 31) / 32, 4);
    if (!source)
        abort();
    uint64_t cursor = Polytrak2_ByteAddressToBitAddress(source);
    for (int channel = 0; channel < CHANNELS; ++channel) {
        cursor += 31;
        for (int frame = 0; frame < FRAMES; ++frame)
            put(&cursor, 32, channel == 3 ? 0x3F800000U : 0x7FC00000U); /* one, or no number */
    }
    s32 *buffer = malloc(16 + FRAMES * 16);
    if (!buffer)
        abort();
    g_motionTrackSourceFrameCount = g_motionTrackRotationFrameCount = FRAMES;
    Test_Check(Polytrak2_ExpandAnimationTracks(source, buffer, 1, CHANNELS, 5, 7) == 0, "an unknown encoding is refused");
    Test_Check(Polytrak2_ExpandAnimationTracks(source, buffer, 1, CHANNELS, -1, 2) == 0, "a negative radius is refused");
    g_motionTrackSourceFrameCount = FRAMES + 1;
    Test_Check(Polytrak2_ExpandAnimationTracks(source, buffer, 1, CHANNELS, 0, 2) == 0,
               "more source frames than the buffer holds are refused");
    g_motionTrackSourceFrameCount = FRAMES;
    Test_Check(Polytrak2_ExpandAnimationTracks(source, buffer, 1, CHANNELS, 5, 2) == 1,
               "a radius wider than the clip wraps");
    const f32 *values = (const f32 *)((const u8 *)buffer + buffer[1]);
    for (int frame = 0; frame < FRAMES; ++frame) {
        const f32 *q = values + (size_t)frame * 4U;
        Test_Check(q[0] == 0.0f && q[1] == 0.0f && q[2] == 0.0f && fabsf(q[3] - 1.0f) < 0.001f, "a finite rotation");
    }
    free(buffer);
    free(source);
}

static void check_output_pack(void)
{
    static union { Pack pack; u8 bytes[256]; } out;
    Polytrak2_InitializeOutputPack(&out, 2);
    Test_Check(Polytrak2_AppendOutputPackSection(&out.pack, NULL, -1) == NULL, "a negative size takes nothing");
    Test_Check(Polytrak2_AppendOutputPackSection(&out.pack, NULL, 16) != NULL, "the first section");
    Test_Check(Polytrak2_AppendOutputPackSection(&out.pack, NULL, 16) != NULL, "the second section");
    Test_Check(Polytrak2_AppendOutputPackSection(&out.pack, NULL, 16) == NULL, "a full pack takes no third");
}

enum { KEYS = 4 };

/** An animation resource with one keyed root channel and its angle keys. */
static struct {
    u32 table[8];
    struct { char header[8]; s16 keys[KEYS]; } angles;
    struct { s32 reserved[2]; s16 position, rotation; } keys;
    struct { s32 stride, count; CVector3 root; } still;
    struct { u32 table[3]; RootClip clip; } motion;
    struct { s32 reserved, count; } events;
    struct { u32 table[4]; AnimTrack track; u32 channels[3]; f32 frames[KEYS][4]; } tracks;
} pack;
static void *resident = &pack;

static void pack_fill(u16 loop_start)
{
    memset(&pack, 0, sizeof pack);
    const u32 table[8] = {6, offsetof(typeof(pack), angles), offsetof(typeof(pack), keys), offsetof(typeof(pack), still),
        offsetof(typeof(pack), motion), offsetof(typeof(pack), events), offsetof(typeof(pack), tracks), sizeof pack};
    memcpy(pack.table, table, sizeof table);
    pack.motion.table[0] = 1;
    pack.motion.table[1] = sizeof pack.motion.table;
    pack.motion.table[2] = sizeof pack.motion;
    pack.tracks.table[0] = 2;
    pack.tracks.table[1] = offsetof(typeof(pack.tracks), track);
    pack.tracks.table[2] = offsetof(typeof(pack.tracks), channels);
    pack.tracks.table[3] = sizeof pack.tracks;
    pack.tracks.channels[0] = 1;
    pack.tracks.channels[1] = sizeof pack.tracks.channels;
    pack.tracks.channels[2] = sizeof pack.tracks.channels + sizeof pack.tracks.frames;
    pack.keys.rotation = -1;
    pack.still.stride = sizeof pack.still.root;
    pack.motion.clip.count = KEYS;
    pack.motion.clip.loopStart = loop_start;
    pack.motion.clip.rate = 1.0f / g_rootMotionFrameAdvanceScale;
    pack.tracks.track.length = KEYS;
    pack.tracks.track.rate = 1.0f;
    for (int i = 0; i < KEYS; ++i)
        pack.tracks.frames[i][0] = (f32)i;
}

/** A keyed root is sampled inside its records at any time. */
static void check_vector(void)
{
    static const f32 times[] = {-7.0f, 0.0f, 1.5f, 3.0f, 900.0f, 1.0e30f, -1.0e30f, NAN, INFINITY};
    pack_fill(0xFFFF);
    Anim anim = {.frames = KEYS, .length = 900, .resource = (void *)&resident};
    for (size_t i = 0; i < sizeof times / sizeof times[0]; ++i) {
        CVector3 out;
        Polytrak2_SampleVectorTrack(&anim, 0, times[i], &out);
        Test_Check(out.x >= 0.0f && out.x <= (f32)(KEYS - 1), "a sample lies between the keys");
    }
}

/** A track with a damaged play position, loop start or step stays inside its clip, at slow and fast ticks. */
static void check_root_motion(void)
{
    static const f32 starts[] = {-5.0f, 2.5f, 500.0f, NAN, INFINITY};
    static const f32 steps[] = {30.0f / 984.0f, 30.0f / 37.0f, 1000.0f, INFINITY};
    static LevelActor actor;
    for (size_t i = 0; i < sizeof starts / sizeof starts[0]; ++i)
        for (size_t j = 0; j < sizeof steps / sizeof steps[0]; ++j) {
            pack_fill(200); /* a loop start past the clip */
            memset(&actor, 0, sizeof actor);
            memset(&g_world, 0, sizeof g_world);
            Anim anim = {.time = starts[i], .frames = KEYS, .active = 1, .resource = (void *)&resident};
            CVector3 moved;
            f32 turned;
            g_frameElapsedTime = steps[j];
            Gastate_AdvanceRootMotion(&anim, &moved, &turned, &actor, g_frameElapsedTime);
            Test_Check(anim.time >= 0.0f && anim.time <= (f32)(KEYS - 1), "the play position stays in the clip");
            Test_Check(isfinite(moved.x) && isfinite(turned), "the root moves by numbers");
        }
    Anim empty = {.time = 3.0f, .resource = (void *)&resident};
    CVector3 moved;
    f32 turned;
    Gastate_AdvanceRootMotion(&empty, &moved, &turned, &actor, g_frameElapsedTime);
    Test_Check(empty.time == 0.0f && moved.x == 0.0f && turned == 0.0f, "a clip of no frames moves nothing");
}

/** A joint blends by the fraction the pose track holds. */
static void check_joint(void)
{
    static float samples[8] = {2.0f, 4.0f, 6.0f, 0.0f, 4.0f, 8.0f, 10.0f, 0.0f};
    static Pack_AnimBonePair bone = {0, -1};
    static Pack_AnimInitialOrientation initial;
    static Pack_AnimChannel channel = {samples};
    static const Pack_AnimClip clip = {.jointCount = 1, .frameCount = 2, .translationCount = 1, .bones = &bone,
                                       .initial = &initial, .translation = &channel};
    AnimInfo info = {.boneIndexPairs = (void *)&clip, .translationNext = 1, .frameBlend = 0.5f};
    CVector3 out;
    Polytrak2_InterpolateJointTranslation(&info, 0, &out);
    Test_Check(out.x == 3.0f && out.y == 6.0f && out.z == 8.0f, "half way between two records");
}

int main(void)
{
    check_joint();
    check_bits();
    check_quantized();
    check_curve();
    check_expand();
    check_output_pack();
    check_vector();
    check_root_motion();
    puts("anim_decode: ok");
    return 0;
}
