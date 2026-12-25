/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Packed bit fields, quantized arrays, curve and track sampling and the track expander at their
 * boundaries. */
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#include "COMMON/ANIMATION_TRACK.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/STREAM.H"
#include "SYSTEM/POLYTRAK2_DECODESCALARSAMPLES_DATA.H"
#include "test_check.h"

extern uintptr_t Polytrak2_ByteAddressToBitAddress(const void *address);
extern void *Polytrak2_BitAddressToByteAddress(uintptr_t value);
extern void *Polytrak2_BitAddressToWordAddress(uintptr_t value);
extern void Polytrak2_WriteBitsAndAdvance(uintptr_t *cursor, u32 width, u32 value);
extern u32 Polytrak2_ReadBitsAndAdvance(uintptr_t *stream, u32 width);
extern int Polytrak2_ReadBitsAtAddress(uintptr_t address, unsigned int width);
extern float Polytrak2_UnpackUnitValue(float value, int bits);
extern f32 Polytrak2_ScaleToRange(f32 value, f32 lower, f32 upper);
extern void Polytrak2_WriteQuantizedFloatAndAdvance(uintptr_t *stream,
                                                    Polytrak2QuantizationRange range, f32 value);
extern f32 Polytrak2_ReadQuantizedFloatAndAdvance(uintptr_t *stream,
                                                  Polytrak2QuantizationRange range);
extern void Polytrak2_DecodeScalarSamples(uintptr_t *stream, float *samples, s32 count);
extern s32 Polytrak2_ExpandAnimationTracks(const void *source, void *buffer, s32 tracks,
                                           s32 channels, s32 radius, s32 encoding);
extern void Polytrak2_SampleVectorTrack(struct Anim *anim, s32 index, f32 time, CVector3 *out);
extern void Polytrak2_SampleRotationTrack(struct Anim *anim, s32 index, f32 time, CQuatern *out);
extern void *GetPackSection(void *table, s32 index);
extern s32 g_motionTrackDecodeTranslation, g_motionTrackSourceFrameCount,
    g_motionTrackRotationFrameCount;

static u32 words[4096];

static uintptr_t bits_of(const void *at) {
    return Polytrak2_ByteAddressToBitAddress(at);
}

static void test_bit_fields(void) {
    Test_Check(Polytrak2_BitAddressToByteAddress(bits_of(words)) == (void *)words,
               "a bit address maps back");
    Test_Check(Polytrak2_BitAddressToWordAddress(bits_of(words) + 31u) == (void *)words,
               "bit 31 is in word 0");
    for (u32 width = 0; width <= 32; width++) {
        for (u32 offset = 0; offset < 32; offset++) {
            const u32 mask = width < 32 ? (1u << width) - 1u : UINT32_MAX;
            memset(words, 0, 16);
            uintptr_t cursor = bits_of(words) + offset;
            Polytrak2_WriteBitsAndAdvance(&cursor, width, 0xDEADBEEFu);
            Test_Check(cursor == bits_of(words) + offset + width, "a write advances by its width");
            Test_Check((u32)Polytrak2_ReadBitsAtAddress(bits_of(words) + offset, width) ==
                           (0xDEADBEEFu & mask),
                       "a field reads back at every offset");
            memset(words, 0xFF, 16);
            cursor = bits_of(words) + offset;
            Polytrak2_WriteBitsAndAdvance(&cursor, width, 0);
            cursor = bits_of(words) + offset;
            Test_Check(Polytrak2_ReadBitsAndAdvance(&cursor, width) == 0,
                       "a cleared field reads zero");
            u32 set = 0;
            for (int w = 0; w < 4; w++) {
                set += (u32)__builtin_popcount(words[w]);
            }
            Test_Check(set == 128u - width, "a write touches no neighbouring bit");
        }
    }
}

static void test_arrays_and_ranges(void) {
    const Polytrak2QuantizationRange range = {11, -37.0f, 1337.0f};
    memset(words, 0, sizeof words);
    uintptr_t cursor = bits_of(words);
    for (int i = 0; i < 984; i++) {
        Polytrak2_WriteQuantizedFloatAndAdvance(&cursor, range, -37.0f + (float)(i % 2) * 1337.0f);
    }
    BitFieldSource fields = {0};
    DecodeArray array = {0};
    Polytrak2_InitializeQuantizedArray(&array, bits_of(words), range, 984);
    fields.base = bits_of(words);
    fields.width = 11;
    cursor = bits_of(words);
    for (int i = 0; i < 984; i++) {
        const float want = -37.0f + (float)(i % 2) * 1337.0f;
        Test_Check(fabsf(Polytrak2_GetQuantizedArrayElement(&array, i) - want) < 0.01f,
                   "array element");
        Test_Check(fabsf(Polytrak2_ReadQuantizedFloatAndAdvance(&cursor, range) - want) < 0.01f,
                   "stream element");
        Test_Check(Polytrak2_GetUnsignedArrayElement(&fields, i) == (i % 2 ? 2047 : 0),
                   "unsigned element");
        Test_Check(Polytrak2_GetPackedHighBitsSetElement(&fields, i) == (i % 2 ? -1 : -2048),
                   "high bits element");
    }

    Test_Check(Polytrak2_ScaleToRange(0.0f, -2.0f, 6.0f) == -2.0f, "range start");
    Test_Check(Polytrak2_ScaleToRange(1.0f, -2.0f, 6.0f) == 6.0f, "range end");
    Test_Check(isnan(Polytrak2_ScaleToRange(NAN, -2.0f, 6.0f)), "NaN stays NaN");
    Test_Check(Polytrak2_UnpackUnitValue(63.0f, 6) == 1.0f &&
                   Polytrak2_UnpackUnitValue(1.0f, 1) == 1.0f,
               "unit");
}

/* One scalar track: two float ends, a six bit width and count fields. */
typedef struct {
    float low, high;
    u32 width;
    int count;
} Track;

static void put_track(uintptr_t *cursor, Track track) {
    const float low = track.low, high = track.high;
    const u32 width = track.width;
    const int count = track.count;
    u32 low_bits, high_bits;
    memcpy(&low_bits, &low, 4);
    memcpy(&high_bits, &high, 4);
    Polytrak2_WriteBitsAndAdvance(cursor, 32, low_bits);
    Polytrak2_WriteBitsAndAdvance(cursor, 32, high_bits);
    Polytrak2_WriteBitsAndAdvance(cursor, 6, width);
    for (int i = 0; i < count; i++) {
        Polytrak2_WriteBitsAndAdvance(cursor, width, i % 2 ? UINT32_MAX : 0);
    }
}

static void test_scalar_samples(void) {
    static float samples[40 * 4];
    const u32 widths[] = {1, 7, 16, 24};
    g_motionTrackDecodeTranslation = 1;
    for (size_t w = 0; w < 4; w++) {
        memset(words, 0, sizeof words);
        uintptr_t cursor = bits_of(words);
        put_track(&cursor, (Track){-419.0f, 1999.0f, widths[w], 37});
        const uintptr_t end = cursor;
        cursor = bits_of(words);
        Polytrak2_DecodeScalarSamples(&cursor, samples, 37);
        Test_Check(cursor == end, "a scalar track is consumed exactly");
        Test_Check(fabsf(samples[0] + 419.0f) < 0.1f && fabsf(samples[4] - 1999.0f) < 0.1f,
                   "both ends decode");
    }
    samples[0] = 12.0f;
    for (s32 count = -1; count <= 0; count++) {
        uintptr_t cursor = bits_of(words);
        Polytrak2_DecodeScalarSamples(&cursor, samples, count);
        Test_Check(cursor == bits_of(words) + 70u && samples[0] == 12.0f,
                   "no count writes no sample");
    }
}

/* Four channels of constant quaternion components, smoothed over a window wider than one frame. */
static void test_expander(void) {
    static _Alignas(16) u32 buffer[2048];
    static u32 source[4096];
    const s32 frames = 37;
    g_motionTrackDecodeTranslation = 1;
    g_motionTrackSourceFrameCount = frames;
    g_motionTrackRotationFrameCount = frames;

    Test_Check(Polytrak2_ExpandAnimationTracks(source, buffer, 0, 4, 1, 1) == 1 && buffer[0] == 0,
               "no tracks");
    Test_Check(Polytrak2_ExpandAnimationTracks(source, buffer, 2, 0, 1, 1) == 0, "no channels is refused");
    Test_Check(Polytrak2_ExpandAnimationTracks(source, buffer, 2, 1, 1, 1) == 1 && buffer[0] == 2,
               "one channel");
    Test_Check(buffer[2] - buffer[1] == (u32)frames * 16u &&
                   buffer[3] - buffer[2] == (u32)frames * 16u,
               "tracks are spaced by their frames");

    const s32 radii[] = {0, 1, 18, 37};
    for (size_t r = 0; r < 4; r++) {
        uintptr_t cursor = bits_of(source);
        memset(source, 0, sizeof source);
        for (int channel = 0; channel < 4; channel++) {
            Polytrak2_WriteBitsAndAdvance(&cursor, 31, 0);
            const float end = channel == 3 ? 2.0f : 0.0f;
            put_track(&cursor, (Track){end, end, 3, frames});
        }
        Test_Check(Polytrak2_ExpandAnimationTracks(source, buffer, 1, 4, radii[r], 1) == 1,
                   "expands");
        const float *values = GetPackSection(buffer, 0);
        for (s32 f = 0; f < frames; f++) {
            Test_Check(values[(size_t)f * 4u] == 0.0f &&
                           fabsf(values[(size_t)f * 4u + 3u] - 1.0f) < 0.001f,
                       "normalised");
        }
    }

    g_motionTrackRotationFrameCount = 0;
    g_motionTrackSourceFrameCount = 0;
    Test_Check(Polytrak2_ExpandAnimationTracks(source, buffer, 1, 1, 3, 1) == 1, "no frames");
}

/* A resource of one joint: a key table, a constant pose, and tracks of eight keys. */
enum { KEYS = 8 };
typedef struct {
    u32 count;
    u32 offsets[7];
    struct {
        s32 reserved[2];
        s16 position, rotation;
    } keys;
    struct {
        s32 stride;
        s32 pad;
        s16 entry[10];
    } constant;
    struct {
        u32 count;
        u32 offsets[4];
        u32 pad[3];
        struct {
            char pad[0x18];
            f32 length, rate;
        } track;
        struct {
            u32 count;
            u32 offsets[2];
            u32 pad;
            f32 frames[KEYS * 4];
        } vectors, turns;
    } tracks;
} Resource;

static void build_resource(Resource *r, float length, float rate) {
    memset(r, 0, sizeof *r);
    r->count = 6;
    r->offsets[1] = offsetof(Resource, keys);
    r->offsets[2] = offsetof(Resource, constant);
    r->offsets[5] = offsetof(Resource, tracks);
    r->offsets[6] = sizeof *r;
    r->constant.stride = sizeof r->constant.entry;
    r->tracks.count = 3;
    r->tracks.offsets[0] = offsetof(Resource, tracks.track) - offsetof(Resource, tracks);
    r->tracks.offsets[1] = offsetof(Resource, tracks.vectors) - offsetof(Resource, tracks);
    r->tracks.offsets[2] = offsetof(Resource, tracks.turns) - offsetof(Resource, tracks);
    r->tracks.offsets[3] = sizeof r->tracks;
    r->tracks.track.length = length;
    r->tracks.track.rate = rate;
    r->tracks.vectors.count = r->tracks.turns.count = 1;
    r->tracks.vectors.offsets[0] = r->tracks.turns.offsets[0] = 16;
    r->tracks.vectors.offsets[1] = r->tracks.turns.offsets[1] = sizeof r->tracks.vectors;
    for (int i = 0; i < KEYS; i++) {
        r->tracks.vectors.frames[(size_t)i * 4u] = (float)i;
        r->tracks.turns.frames[(size_t)i * 4u + 3u] = 1.0f;
    }
}

static void test_track_sampling(void) {
    static Resource resource;
    void *handle = &resource;
    struct Anim anim = {0};
    anim.resource = (void *)&handle;
    CVector3 moved;
    CQuatern turn;

    const float rates[] = {1.0f, 37.0f, 984.0f};
    const s32 spans[] = {0xFFFF, 0};
    for (size_t r = 0; r < 3; r++) {
        build_resource(&resource, (float)KEYS, rates[r]);
        for (size_t s = 0; s < 2; s++) {
            anim.length = spans[s];
            for (int tick = 0; tick <= 40; tick++) {
                const float time = (float)tick / rates[r];
                Polytrak2_SampleVectorTrack(&anim, 0, time, &moved);
                Polytrak2_SampleRotationTrack(&anim, 0, time, &turn);
                Test_Check(isfinite(moved.x) && moved.x >= 0.0f && moved.x <= (float)(KEYS - 1),
                           "inside the keys");
                Test_Check(isfinite(turn.w), "a finite turn");
            }
        }
        anim.length = 0xFFFF;
        Polytrak2_SampleVectorTrack(&anim, 0, FLT_TRUE_MIN, &moved);
        Test_Check(moved.x >= 0.0f && moved.x < 0.001f, "a subnormal time is the first key");
    }

    /* The constant pose is read whatever the time. */
    build_resource(&resource, 0.0f, 37.0f);
    resource.keys.position = -1;
    resource.keys.rotation = -1;
    const float position[3] = {1.0f, 1337.0f, 777.0f};
    memcpy(resource.constant.entry, position, sizeof position);
    const float times[] = {0.0f, -984.0f, NAN, INFINITY};
    for (size_t t = 0; t < 4; t++) {
        Polytrak2_SampleVectorTrack(&anim, 0, times[t], &moved);
        Polytrak2_SampleRotationTrack(&anim, 0, times[t], &turn);
        Test_Check(moved.x == 1.0f && moved.y == 1337.0f && moved.z == 777.0f, "constant position");
        Test_Check(turn.x == turn.x, "constant turn");
    }
}

/* A curve of one segment covering 63 samples, evaluated across it. */
static void test_curve(void) {
    extern void Polytrak2_InitializePackedCurve(void *curve, uintptr_t *stream);
    extern float Polytrak2_EvaluateAnimationCurve(Stream * stream, float time);
    static union {
        Stream stream;
        uint64_t room[32];
    } curve;
    memset(words, 0, sizeof words);
    uintptr_t cursor = bits_of(words);
    float low = -777.0f;
    float high = 419.0f;
    u32 low_bits, high_bits;
    memcpy(&low_bits, &low, 4);
    memcpy(&high_bits, &high, 4);
    Polytrak2_WriteBitsAndAdvance(&cursor, 6, 1);
    Polytrak2_WriteBitsAndAdvance(&cursor, 32, low_bits);
    Polytrak2_WriteBitsAndAdvance(&cursor, 32, high_bits);
    Polytrak2_WriteBitsAndAdvance(&cursor, 6, 8);
    Polytrak2_WriteBitsAndAdvance(&cursor, 6, 63);
    for (int i = 0; i < 4; i++) {
        Polytrak2_WriteBitsAndAdvance(&cursor, 8, 255);
    }
    g_motionTrackDecodeTranslation = 1;
    cursor = bits_of(words);
    Polytrak2_InitializePackedCurve(&curve, &cursor);
    const float times[] = {0.0f, FLT_TRUE_MIN, 0.5f, 31.0f, 62.0f};
    for (size_t t = 0; t < 5; t++) {
        const float value = Polytrak2_EvaluateAnimationCurve(&curve.stream, times[t]);
        Test_Check(fabsf(value - high) < 0.5f, "a level segment holds its value");
    }
}

int main(void) {
    test_bit_fields();
    test_arrays_and_ranges();
    test_scalar_samples();
    test_expander();
    test_track_sampling();
    test_curve();
    return 0;
}
