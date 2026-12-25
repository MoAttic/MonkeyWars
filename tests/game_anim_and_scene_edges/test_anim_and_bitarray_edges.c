/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the animation bit streams, the bit arrays, the packed curves and the small DEFS helpers. The real units
 * run over streams and arrays built here. */
#include "COMMON/STREAM.H"
#include "ENGINE/CURVE.H"
#include "GAME/SOUNDINFO.H"
#include "SYSTEM/BITARRAY.H"
#include "SYSTEM/BITARRAY_SAMPLE_EVALUATION.H"
#include "SYSTEM/DEFS.H"
#include "SYSTEM/POLYTRAK2_DECODESCALARSAMPLES_DATA.H"
#include "SYSTEM/POLYTRAK2_INTERPOLATEJOINTQUATERNION.H"
#include "SYSTEM/POLYTRAK2_READQUANTIZEDSTREAMVALUE.H"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

extern void Bitarray_ExpandCurveSamples(uintptr_t *stream, f32 *out, s32 frames);
extern void Bitarray_SeekCurveSegment(Stream *curve, u32 sampleIndex);
extern s32 Bitarray_GetQuantizationBitCount(f32 quantizationError);
extern void Polytrak2_InitializePackedCurve(PackedCurveSegment *curve, uintptr_t *stream);
extern f32 Polytrak2_EvaluateAnimationCurve(Stream *stream, f32 time);
extern f32 Polytrak2_ReadQuantizedFloatAtAddress(uintptr_t bitAddress, Polytrak2QuantizationRange range);
extern f32 Polytrak2_ReadQuantizedFloatAndAdvance(uintptr_t *stream, Polytrak2QuantizationRange range);
extern void Polytrak2_WriteQuantizedFloatAndAdvance(uintptr_t *stream, Polytrak2QuantizationRange range, f32 value);
extern void Polytrak2_InitializeUnsignedArray(void *array, uintptr_t address, Polytrak2QuantizationRange range,
                                              int count);
extern void Polytrak2_InitializeOutputPack(void *packBuffer, s32 sectionCount);
extern char *Polytrak2_AppendOutputPackSection(void *pack, const void *source, s32 size);
extern s32 Curve_DecodePackedChannels(s16 **destinations, void *encoded, s32 channelCount);

extern int Defs_GetBitArrayByteCount(int bitCount);
extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Defs_SetBitValue(u8 *bitArray, s32 index, s32 value);
extern void Defs_ToggleBit(u8 *bitArray, s32 index);
extern s32 Defs_FindSortedValue(void *entries, s32 entryCount, s32 value);
extern s32 Defs_CompareMemory(u8 *left, u8 *right, s32 byteCount);
extern void Defs_MoveMemory(u8 *destination, u8 *source, s32 byteCount);
extern f32 Defs_CosineEase(f32 fraction);

extern s32 g_motionTrackDecodeTranslation;

/* The curve unit keeps its stream state in globals that no linked game unit defines. */
u32 g_curvePredictorBitWindow;
u32 g_curveSampleBitWindow;
int g_curvePredictorBitCount;
int g_curveSampleBitCount_de;
void *g_curvePredictorByteCursor;
void *g_curveSampleByteCursor;
int g_curvePredictorFirstCoefficients[4] = {0, 65536, 0, 0};
int g_curvePredictorSecondCoefficients[4];

enum { WORDS = 64 };

static bool near_value(f32 actual, f32 expected) { return fabsf(actual - expected) <= 0.001f; }

static u32 float_bits(f32 value) {
    u32 bits = 0;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

static void test_bit_arrays(void) {
    Test_Check(Defs_GetBitArrayByteCount(0) == 0, "no bits need no byte");
    Test_Check(Defs_GetBitArrayByteCount(1) == 1 && Defs_GetBitArrayByteCount(8) == 1, "up to eight bits are one byte");
    Test_Check(Defs_GetBitArrayByteCount(9) == 2, "the ninth bit starts a second byte");
    Test_Check(Defs_GetBitArrayByteCount(INT_MAX - 7) == INT_MAX / 8, "the largest count without overflow");
    Test_Check(Defs_GetBitArrayByteCount(-1) == 0 && Defs_GetBitArrayByteCount(-8) == 0, "small negative counts");

    u8 bits[4096] = {0};
    const s32 last = (s32)sizeof bits * 8 - 1;
    const s32 indices[] = {0, 7, 8, 31, last};
    for (size_t i = 0; i < sizeof indices / sizeof indices[0]; ++i) {
        const s32 index = indices[i];
        Test_Check(Defs_TestBit(bits, index) == 0, "a clear bit reads clear");
        Defs_SetBitValue(bits, index, INT_MIN);
        Test_Check(Defs_TestBit(bits, index) == 1, "any non zero value sets the bit");
        Defs_ToggleBit(bits, index);
        Test_Check(Defs_TestBit(bits, index) == 0, "toggling clears a set bit");
        Defs_ToggleBit(bits, index);
        Defs_SetBitValue(bits, index, 0);
        Test_Check(Defs_TestBit(bits, index) == 0, "zero clears the bit");
    }
    Defs_SetBitValue(bits, last, 1);
    Test_Check(bits[sizeof bits - 1] == 0x80 && bits[sizeof bits - 2] == 0, "the last bit is the top of the last byte");

    Test_Check(Bitarray_GetWordBitOffset(0U) == 0U && Bitarray_GetWordBitOffset(31U) == 31U, "offsets inside a word");
    Test_Check(Bitarray_GetWordBitOffset(32U) == 0U && Bitarray_GetWordBitOffset(UINT_MAX) == 31U, "offsets wrap");

}

static void test_sorted_lookup(void) {
    s32 values[] = {2, 4, 4, 4, 9, -1}; /* ordered as unsigned words */
    Test_Check(Defs_FindSortedValue(values, 0, 2) == -1, "an empty table holds nothing");
    Test_Check(Defs_FindSortedValue(values, 1, 2) == 0, "a single entry is found");
    Test_Check(Defs_FindSortedValue(values, 1, 3) == -1, "a single entry that differs");
    Test_Check(Defs_FindSortedValue(values, 6, 4) == 1, "the first of equal entries");
    Test_Check(Defs_FindSortedValue(values, 6, -1) == 5, "a negative value sorts last");
    Test_Check(Defs_FindSortedValue(values, 6, 5) == -1, "a gap");

    u32 groups[] = {0U, 3U, 3U, 3U, UINT_MAX};
    s32 first = -7;
    s32 last = -7;
    Test_Check(Defs_FindSortedGroupRange(groups, 0, 0U, &first, &last) == 0 && first == -7 && last == -7,
               "an empty table writes no range");
    Test_Check(Defs_FindSortedGroupRange(groups, 1, 0U, &first, &last) == 1 && first == 0 && last == 0,
               "a single entry range");
    Test_Check(Defs_FindSortedGroupRange(groups, 5, 3U, &first, &last) == 1 && first == 1 && last == 3, "a middle run");
    Test_Check(Defs_FindSortedGroupRange(groups, 5, UINT_MAX, &first, &last) == 1 && first == 4 && last == 4,
               "the largest group at the end");
    Test_Check(Defs_FindSortedGroupRange(groups, 5, 2U, &first, &last) == 0, "a missing group");
}

static void test_memory(void) {
    _Alignas(4) u8 left[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    _Alignas(4) u8 right[16];
    memcpy(right, left, sizeof right);
    Test_Check(Defs_CompareMemory(left, right, 0) == 0, "nothing to compare is equal");
    Test_Check(Defs_CompareMemory(left, right, 12) == 0, "equal words");
    right[9] = 0xFF;
    Test_Check(Defs_CompareMemory(left, right, 12) == -1, "a later word decides the order");
    Test_Check(Defs_CompareMemory(right, left, 12) == 1, "and the reverse order");
    Test_Check(Defs_CompareMemory(left, right, 9) == 0, "bytes past the count are not read");
    Test_Check(Defs_CompareMemory(left + 1, right + 1, 9) == -1, "the unaligned path");

    u8 moved[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    Defs_MoveMemory(moved, moved + 1, 0);
    Test_Check(moved[0] == 1, "a zero move changes nothing");
    Defs_MoveMemory(moved + 1, moved, 7);
    const u8 up[] = {1, 1, 2, 3, 4, 5, 6, 7, 9};
    Test_Check(memcmp(moved, up, sizeof up) == 0, "an overlapping byte move upward");
    Defs_MoveMemory(moved, moved + 1, 7);
    const u8 down[] = {1, 2, 3, 4, 5, 6, 7, 7, 9};
    Test_Check(memcmp(moved, down, sizeof down) == 0, "an overlapping byte move downward");

    _Alignas(4) u8 words[16] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16};
    Defs_MoveMemory(words + 4, words, 8);
    Test_Check(words[4] == 1 && words[11] == 8 && words[12] == 13, "an overlapping word move upward");
    Defs_MoveMemory(words, words + 4, 8);
    Test_Check(words[0] == 1 && words[7] == 8, "an overlapping word move downward");
}

static void test_easing(void) {
    Test_Check(Defs_CosineEase(0.0f) == 0.0f, "the ease starts at zero");
    Test_Check(near_value(Defs_CosineEase(0.5f), 0.5f), "the ease is half way at half");
    Test_Check(near_value(Defs_CosineEase(1.0f), 1.0f), "the ease ends at one");
    const f32 below[] = {-FLT_MIN, -1.0f, -FLT_MAX, -INFINITY};
    const f32 above[] = {1.0f + FLT_EPSILON, 2.0f, FLT_MAX, INFINITY};
    for (size_t i = 0; i < sizeof below / sizeof below[0]; ++i) {
        Test_Check(Defs_CosineEase(below[i]) == 0.0f, "values under the range clamp to zero");
        Test_Check(near_value(Defs_CosineEase(above[i]), 1.0f), "values over the range clamp to one");
    }
}

static void test_packed_bits(void) {
    const u32 widths[] = {0U, 1U, 7U, 31U, 32U};
    const u32 offsets[] = {0U, 1U, 31U, 32U};
    for (size_t w = 0; w < sizeof widths / sizeof widths[0]; ++w) {
        for (size_t o = 0; o < sizeof offsets / sizeof offsets[0]; ++o) {
            u32 words[4] = {UINT_MAX, UINT_MAX, UINT_MAX, UINT_MAX};
            const uintptr_t base = Polytrak2_ByteAddressToBitAddress(words);
            const u32 mask = widths[w] < 32U ? (1U << widths[w]) - 1U : UINT_MAX;
            const u32 value = 0x5A5A5A5AU & mask;
            uintptr_t cursor = base + offsets[o];
            Polytrak2_WriteBitsAndAdvance(&cursor, widths[w], 0x5A5A5A5AU);
            Test_Check(cursor == base + offsets[o] + widths[w], "a write advances by its width");
            Test_Check((u32)Polytrak2_ReadBitsAtAddress(base + offsets[o], widths[w]) == value, "a field reads back");
            cursor = base + offsets[o];
            Test_Check(Polytrak2_ReadBitsAndAdvance(&cursor, widths[w]) == value, "the advancing read agrees");
            cursor = base + offsets[o];
            Test_Check(Polytrak2_ReadCursorBits(&cursor, widths[w]) == value, "the cursor read agrees");
            Test_Check(cursor == base + offsets[o] + widths[w], "a read advances by its width");
            if (offsets[o] != 0U)
                Test_Check(Polytrak2_ReadBitsAtAddress(base + offsets[o] - 1U, 1U) == 1, "the bit before is kept");
            Test_Check(Polytrak2_ReadBitsAtAddress(base + offsets[o] + widths[w], 1U) == 1, "the bit after is kept");
        }
    }

    u32 word = 0;
    const uintptr_t base = Polytrak2_ByteAddressToBitAddress(&word);
    uintptr_t cursor = base;
    Polytrak2_SkipCursorBits(&cursor, 0);
    Test_Check(cursor == base, "skipping nothing");
    Polytrak2_SkipCursorBits(&cursor, 33);
    Polytrak2_SkipCursorBits(&cursor, -33);
    Test_Check(cursor == base, "a negative skip goes back");
    Test_Check(Polytrak2_BitAddressToByteAddress(base + 15U) == (u8 *)&word + 1, "the byte of a bit address");
    Test_Check(Polytrak2_BitAddressToWordAddress(base + 31U) == (void *)&word, "the word of a bit address");
}

static void test_quantization(void) {
    Test_Check(Bitarray_GetQuantizationBitCount(FLT_MAX) == 0, "a huge error needs no bit");
    Test_Check(Bitarray_GetQuantizationBitCount(0.5f) == 0, "half a unit of error needs no bit");
    Test_Check(Bitarray_GetQuantizationBitCount(0.25f) == 2, "a quarter unit of error");
    Test_Check(Bitarray_GetQuantizationBitCount(0.1f) == 3, "a tenth of a unit of error");
    Test_Check(Bitarray_GetQuantizationBitCount(1.0f / 1024.0f) == 10, "a fine error");

    /* 23 bits is the widest field whose top value the f32 rounding of the writer keeps. */
    const uintptr_t sizes[] = {1U, 8U, 23U};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i) {
        u32 words[8] = {0};
        const Polytrak2QuantizationRange range = {.value = (u32)sizes[i], .start = -100.0f, .delta = 200.0f};
        const uintptr_t base = Polytrak2_ByteAddressToBitAddress(words);
        uintptr_t cursor = base;
        Polytrak2_WriteQuantizedFloatAndAdvance(&cursor, range, -100.0f);
        Polytrak2_WriteQuantizedFloatAndAdvance(&cursor, range, 100.0f);
        Polytrak2_WriteQuantizedFloatAtAddress(cursor, range, 100.0f);
        Test_Check(cursor == base + 2U * sizes[i], "the writer advances by the width");
        Test_Check(Polytrak2_ReadQuantizedFloatAtAddress(base, range) == -100.0f, "the low end is exact");
        Test_Check(Polytrak2_ReadQuantizedFloatAtAddress(base + sizes[i], range) == 100.0f, "the high end is exact");
        cursor = base + 2U * sizes[i];
        Test_Check(Polytrak2_ReadQuantizedFloatAndAdvance(&cursor, range) == 100.0f, "the advancing read agrees");
        Test_Check(cursor == base + 3U * sizes[i], "the reader advances by the width");
        LocalDecodeRange stream = {.unused = base, .range = range};
        Test_Check(Polytrak2_ReadQuantizedStreamValue(&stream) == -100.0f && stream.unused == base + sizes[i],
                   "a stream record reads and advances");
    }

    Test_Check(Polytrak2_UnpackUnitValue(0.0f, 1) == 0.0f && Polytrak2_UnpackUnitValue(63.0f, 6) == 1.0f,
               "unit values at both ends");
    Test_Check(Polytrak2_ScaleToRange(0.0f, -FLT_MAX, 0.0f) == -FLT_MAX, "a zero fraction is the low end");
    Test_Check(Polytrak2_ScaleToRange(1.0f, 0.0f, FLT_MAX) == FLT_MAX, "a full fraction is the high end");
    Test_Check(Polytrak2_ScaleToRange(0.5f, 3.0f, 3.0f) == 3.0f, "an empty range has one value");
}

static void test_packed_arrays(void) {
    u32 words[5] = {0}; /* a reader also loads the word after its field */
    const uintptr_t base = Polytrak2_ByteAddressToBitAddress(words);
    const Polytrak2QuantizationRange range = {.value = 7U, .start = 0.0f, .delta = 127.0f};
    for (s32 i = 0; i < 16; ++i)
        Polytrak2_WriteBitsAtAddress(base + (uintptr_t)i * 7U, 7U, i == 15 ? 127U : (u32)i);

    DecodeArray decoded;
    Polytrak2_InitializeQuantizedArray(&decoded, base, range, 16);
    Test_Check(decoded.count == 16 && Polytrak2_GetQuantizedArrayElement(&decoded, 0) == 0.0f, "the first element");
    Test_Check(Polytrak2_GetQuantizedArrayElement(&decoded, 15) == 127.0f, "the last element");

    DecodeArray unsignedArray;
    Polytrak2_InitializeUnsignedArray(&unsignedArray, base, range, 16);
    Test_Check(unsignedArray.base == base && unsignedArray.count == 16, "the array record");

    BitFieldSource source = {.base = base, .width = 7U};
    Test_Check(Polytrak2_GetUnsignedArrayElement(&source, 9) == 9, "an element across a word edge");
    Test_Check(Polytrak2_GetPackedHighBitsSetElement(&source, 0) == -128, "the high bits of a zero field are set");
    Test_Check(Polytrak2_GetPackedHighBitsSetElement(&source, 15) == -1, "a full field reads minus one");
    Polytrak2_SeekArrayElement(&source, 15);
    Test_Check(Polytrak2_GetUnsignedArrayElement(&source, 0) == 127, "seeking to the last element");
    Polytrak2_SeekArrayElement(&source, -15);
    Test_Check(source.base == base, "seeking back with a negative index");
}

static void test_output_pack(void) {
    s32 empty[8] = {0};
    Polytrak2_InitializeOutputPack(empty, 0);
    Test_Check(empty[0] == 0 && empty[1] == 8 && empty[2] == 0, "an empty pack holds only its first offset");

    s32 pack[32] = {0};
    Polytrak2_InitializeOutputPack(pack, 2);
    Test_Check(pack[0] == 2 && pack[1] == 16, "the data of two sections starts aligned");
    Test_Check((u32)pack[2] == 0xDEADBEEFU && (u32)pack[3] == 0xDEADBEEFU, "open slots hold the marker");
    const u8 bytes[4] = {1, 2, 3, 4};
    char *first = Polytrak2_AppendOutputPackSection(pack, bytes, 4);
    Test_Check(first == (char *)pack + 16 && memcmp(first, bytes, sizeof bytes) == 0, "the first section is copied");
    char *second = Polytrak2_AppendOutputPackSection(pack, NULL, 0);
    Test_Check(second == (char *)pack + 20 && pack[3] == 20, "an empty last section without a source");
}

/* The header of a translation track (segment count, low, high, value width) and the segments after it. */
static uintptr_t begin_curve(u32 *words, u32 segments, u32 width) {
    uintptr_t cursor = Polytrak2_ByteAddressToBitAddress(words);
    Polytrak2_WriteBitsAndAdvance(&cursor, 6U, segments);
    Polytrak2_WriteBitsAndAdvance(&cursor, 32U, float_bits(0.0f));
    Polytrak2_WriteBitsAndAdvance(&cursor, 32U, float_bits(255.0f));
    Polytrak2_WriteBitsAndAdvance(&cursor, 6U, width);
    return cursor;
}

static void write_segment(uintptr_t *cursor, u32 samples, const u32 keys[4]) {
    Polytrak2_WriteBitsAndAdvance(cursor, 6U, samples);
    for (int i = 0; i < 4; ++i)
        Polytrak2_WriteBitsAndAdvance(cursor, 8U, keys[i]);
}

static void test_degenerate_curve(void) {
    u32 words[WORDS] = {0};
    uintptr_t cursor = begin_curve(words, 1U, 0U);
    Polytrak2_WriteBitsAndAdvance(&cursor, 6U, 1U);
    uintptr_t stream = Polytrak2_ByteAddressToBitAddress(words);
    PackedCurveSegment curve = {0};
    g_motionTrackDecodeTranslation = 1;
    Polytrak2_InitializePackedCurve(&curve, &stream);
    Test_Check(curve.segmentCount == 1 && curve.segmentSampleCount == 1U, "one segment of one sample");
    Test_Check(curve.valueRange == 0.0f && curve.baseValue == 127.5f, "a width of zero holds the middle of the range");
    Test_Check(Polytrak2_EvaluateAnimationCurve((Stream *)&curve, 0.0f) == 127.5f, "the only sample");
}

static void test_curve_segments(void) {
    const u32 keys[2][4] = {{10U, 40U, 90U, 200U}, {255U, 255U, 255U, 255U}};
    u32 words[WORDS] = {0};
    uintptr_t cursor = begin_curve(words, 2U, 8U);
    write_segment(&cursor, 5U, keys[0]);
    write_segment(&cursor, 5U, keys[1]);
    uintptr_t stream = Polytrak2_ByteAddressToBitAddress(words);
    PackedCurveSegment curve = {0};
    g_motionTrackDecodeTranslation = 1;
    Polytrak2_InitializePackedCurve(&curve, &stream);
    Stream *view = (Stream *)&curve;
    Test_Check(Bitarray_GetCurveBitAddress((char *)view) == stream, "the segments start after the header");

    const struct {
        f32 time;
        f32 value;
    } samples[] = {{0.0f, 10.0f},  {1.0f, 40.0f}, {2.0f, 90.0f},  {4.0f, 200.0f}, {5.0f, 255.0f},
                   {9.0f, 255.0f}, {0.0f, 10.0f}, {4.0f, 200.0f}, {9.0f, 255.0f}, {1.0f, 40.0f}};
    for (size_t i = 0; i < sizeof samples / sizeof samples[0]; ++i)
        Test_Check(near_value(Polytrak2_EvaluateAnimationCurve(view, samples[i].time), samples[i].value),
                   "a key is met going forward and back over segments");

    Bitarray_SeekCurveSegment(view, 9U);
    Test_Check(view->segmentIndex == 1 && view->segmentStartSample == 5U, "seeking to the last sample");
    Bitarray_SeekCurveSegment(view, 5U);
    Test_Check(view->segmentIndex == 1, "seeking inside the active segment");
    Bitarray_SeekCurveSegment(view, 0U);
    Test_Check(view->segmentIndex == 0 && view->segmentStartSample == 0U, "seeking back to the start");

    f32 out[10][4] = {{0.0f}};
    uintptr_t track = Polytrak2_ByteAddressToBitAddress(words);
    Bitarray_ExpandCurveSamples(&track, &out[0][0], 0);
    Test_Check(out[0][0] == 0.0f && track == cursor, "no frames write nothing and still pass the track");
    track = Polytrak2_ByteAddressToBitAddress(words);
    Bitarray_ExpandCurveSamples(&track, &out[0][0], 10);
    Test_Check(near_value(out[0][0], 10.0f) && near_value(out[9][0], 255.0f), "the first and last frame");
    Test_Check(out[0][1] == 0.0f && out[9][3] == 0.0f && track == cursor, "only the first float of a record");
}

static void test_cubic_and_strided_floats(void) {
    const s32 one = (s32)float_bits(1.0f);
    const s32 two = (s32)float_bits(2.0f);
    Test_Check(Bitarray_EvaluateCubicPolynomial(one, two, two, two, 0, 0.0f) == 1.0f, "time zero is the constant");
    Test_Check(Bitarray_EvaluateCubicPolynomial(one, two, two, two, 0, 1.0f) == 7.0f, "time one sums the terms");
    Test_Check(Bitarray_EvaluateCubicPolynomial(one, two, two, two, 0, -1.0f) == -1.0f, "a negative time");

    u32 words[5] = {float_bits(FLT_MAX), float_bits(-FLT_MAX), float_bits(FLT_MIN), 0U, 0U};
    const uintptr_t base = Polytrak2_ByteAddressToBitAddress(words);
    uintptr_t cursor = base;
    f32 records[3][4] = {{0.0f}};
    Bitarray_ReadStridedFloatSamples(&cursor, &records[0][0], 0);
    Bitarray_ReadStridedFloatSamples(&cursor, &records[0][0], INT_MIN);
    Test_Check(cursor == base && records[0][0] == 0.0f, "no samples read nothing");
    Bitarray_ReadStridedFloatSamples(&cursor, &records[0][0], 3);
    Test_Check(records[0][0] == FLT_MAX && records[1][0] == -FLT_MAX && records[2][0] == FLT_MIN, "finite extremes");
    Test_Check(records[0][1] == 0.0f && cursor == base + 96U, "one float per record");
}

/* Appends a field to the curve stream, which starts after the two count bytes. */
static void put(void *encoded, u32 bit, u32 width, u32 value) {
    Polytrak2_WriteBitsAtAddress(Polytrak2_ByteAddressToBitAddress(encoded) + 16U + bit, width, value);
}

static void test_curve_channels(void) {
    s16 first[4] = {77, 77, 77, 77};
    s16 second[4] = {0};
    s16 *channels[2] = {first, second};

    u32 none[WORDS] = {0};
    Test_Check(Curve_DecodePackedChannels(channels, none, 1) == 0 && first[0] == 77, "no samples write nothing");

    u32 data[WORDS] = {0};
    u8 *encoded = (u8 *)data;
    encoded[1] = 4;
    Test_Check(Curve_DecodePackedChannels(channels, data, 0) == 4 && first[0] == 77, "no channels write nothing");

    /* One predictor code (shift 0, no prediction), then per channel a head byte and four deltas. */
    put(data, 6U, 8U, 100U);
    const u32 deltas[4] = {1U, 2U, 3U, 4U}; /* 4 is minus four in three bits */
    for (u32 i = 0; i < 4U; ++i)
        put(data, 14U + i * 3U, 3U, deltas[i]);
    put(data, 26U, 8U, 0x80U);
    put(data, 34U, 3U, 4U);
    Test_Check(Curve_DecodePackedChannels(channels, data, 2) == 4, "the sample count is read high byte first");
    const s16 rising[4] = {25601, 25603, 25606, 25602};
    Test_Check(memcmp(first, rising, sizeof rising) == 0, "the deltas accumulate on the head");
    Test_Check(second[0] == INT16_MIN && second[3] == INT16_MIN, "the output clamps at the low limit");

    u32 loud[WORDS] = {0};
    ((u8 *)loud)[1] = 4;
    put(loud, 0U, 6U, 13U);
    const u32 jumps[4] = {3U, 3U, 4U, 0U};
    for (u32 i = 0; i < 4U; ++i)
        put(loud, 14U + i * 3U, 3U, jumps[i]);
    Curve_DecodePackedChannels(channels, loud, 1);
    Test_Check(first[0] == 24576 && first[1] == INT16_MAX, "the output clamps at the high limit");
    Test_Check(first[2] == 16384 && first[3] == 16384, "the running sum is not clamped");

    u32 predicted[WORDS] = {0};
    ((u8 *)predicted)[1] = 4;
    put(predicted, 0U, 6U, 16U); /* coefficient pair 1 repeats the last delta */
    put(predicted, 14U, 3U, 1U);
    Curve_DecodePackedChannels(channels, predicted, 1);
    const s16 ramp[4] = {1, 2, 3, 4};
    Test_Check(memcmp(first, ramp, sizeof ramp) == 0, "the predictor carries a delta forward");
}

int main(void) {
    test_bit_arrays();
    test_sorted_lookup();
    test_memory();
    test_easing();
    test_packed_bits();
    test_quantization();
    test_packed_arrays();
    test_output_pack();
    test_degenerate_curve();
    test_curve_segments();
    test_cubic_and_strided_floats();
    test_curve_channels();
    return 0;
}
