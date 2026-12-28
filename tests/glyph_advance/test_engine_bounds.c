/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The bounds of the engine helpers: the decoders, the weighted choices, the bit arrays and the small float maths each
 * hold their edge cases. The real units run, with the game words they read defined here. */
#include <math.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdint.h>
#include <string.h>

#include "TYPES.H"
#include "COMMON/ACTORRECAT5E0.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/LISTHEADER.H"
#include "COMMON/OBJRECAT5F14.H"
#include "COMMON/VECTOR4F.H"
#include "test_check.h"

extern s32 Defs_CompareMemory(u8 *leftBytes, u8 *rightBytes, s32 byteCount);
extern s32 Defs_TestBit(void *bitArray, s32 index);
extern void Defs_SetBitValue(u8 *bitArray, s32 index, s32 found);
extern void Defs_ToggleBit(u8 *bitArrayAddress, s32 index);
extern int Defs_GetBitArrayByteCount(int bitCount);
extern f32 Defs_CosineEase(f32 fraction);
extern s32 Defs_FindSortedValue(void *entries, s32 entryCount, s32 value);
extern int Defs_IsAddressInStaticRanges(uintptr_t address);
extern int Defs_IsAddressInCodeRanges(uintptr_t address);
extern s16 Lists_ChooseWeightedEntry(s16 *weightedEntries);
extern s16 Lists_ChooseWeightedTableEntry(WeightedTable *weightedTable);
extern s32 AnimPool_ReadSignedBits(BitReader *reader, s32 bitCount);
extern float Control_SampleEffectCurve(SampledEffectCurveState *p);
extern s8 Control_CombineStick(s32 sum);
extern f32 Link_GetLightAnimationOffset(void *link);
extern void Link_ApplyPackedVertexDeltas(void *table, s32 count, CVector3 *vtx);
extern s16 Ghot_ParticleLifetime(f32 lifetime);
extern s32 ContPad_SwapButtonPairs(s32 buttons);

f32 g_cosineEaseUpperBound = 1.0f;
f32 g_cosineEaseAngleScale = 3.14159298f;
f32 g_cosineEaseOutputConstants[2] = {1.0f, 0.5f};
f32 g_controllerInputScale = 0.25f;
s32 g_gameLoopFrameCount;
s8 g_lightAnimationOffsetTable[100];

static jmp_buf s_stopped;
static bool s_expect_stop;
static s32 s_vertex_table[5];

void G_Fatal(const char *format, ...) {
    if (s_expect_stop) {
        longjmp(s_stopped, 1);
    }
    (void)fprintf(stderr, "FAIL: the game stopped: %s\n", format);
    exit(EXIT_FAILURE);
}

s32 Graphu64_NextRandom(void) {
    return 7;
}

void *GetPackSection(void *table, s32 index) {
    (void)table;
    (void)index;
    return s_vertex_table;
}

static void test_compare(void) {
    _Alignas(4) u8 left[12] = {1, 2, 3, 4, 9, 0, 0, 0, 0, 0, 0, 0};
    _Alignas(4) u8 right[12] = {1, 2, 3, 4, 5, 0, 0, 0, 0, 0, 0, 0};
    _Alignas(4) u8 first[8] = {0, 0, 0, 9, 0, 0, 0, 0};
    _Alignas(4) u8 second[8] = {0, 0, 0, 1, 0, 0, 0, 0};
    Test_Check(Defs_CompareMemory(left, right, 12) == 1, "the larger left byte compares high");
    Test_Check(Defs_CompareMemory(right, left, 12) == -1, "the smaller left byte compares low");
    Test_Check(Defs_CompareMemory(first, second, 8) == 1, "a difference in the first word reads only the buffers");
    Test_Check(Defs_CompareMemory(left, right, 4) == 0, "equal words are equal");
    Test_Check(Defs_CompareMemory(left, right, -1) == 0, "no bytes are equal");
}

static void test_bits(void) {
    u8 bits[3] = {0, 0, 0};
    Test_Check(Defs_GetBitArrayByteCount(0) == 0 && Defs_GetBitArrayByteCount(9) == 2, "bytes of a bit count");
    Test_Check(Defs_GetBitArrayByteCount(INT32_MAX) == INT32_MAX / 8 + 1, "the largest count does not overflow");
    Defs_SetBitValue(bits, 17, 1);
    Test_Check(bits[2] == 2 && Defs_TestBit(bits, 17), "a bit is set in its byte");
    Defs_ToggleBit(bits, 17);
    Test_Check(!Defs_TestBit(bits, 17), "a bit toggles back");
    Test_Check(!Defs_TestBit(bits, -1), "a missing row has no bit");
    s_expect_stop = true;
    if (setjmp(s_stopped) == 0) {
        Defs_SetBitValue(bits, -1, 1);
        Test_Check(false, "a bit before the array stops the game");
    }
    s_expect_stop = false;
}

static void test_search_and_ease(void) {
    s32 values[3] = {2, 4, 8};
    Test_Check(Defs_FindSortedValue(values, 3, 8) == 2, "a sorted value is found");
    Test_Check(Defs_FindSortedValue(values, -1, 8) == -1, "a negative count holds nothing");
    Test_Check(Defs_CosineEase(NAN) == 0.0f, "a fraction that is no number starts the ease");
    static const s32 word = 3;
    Test_Check(Defs_IsAddressInStaticRanges((uintptr_t)&word), "constant data is static");
    Test_Check(Defs_IsAddressInCodeRanges((uintptr_t)&test_bits), "a function is code");
    Test_Check(!Defs_IsAddressInCodeRanges((uintptr_t)&word), "constant data is no code");
}

static void test_weighted(void) {
    s16 empty[] = {-1};
    s16 weightless[] = {3, 0, 4, 0, -1};
    s16 one[] = {5, 10, -1};
    WeightedTable table = {.count = 1, .entries = {{6, 0}}};
    Test_Check(Lists_ChooseWeightedEntry(empty) == -1, "an empty list offers nothing");
    Test_Check(Lists_ChooseWeightedEntry(weightless) == -1, "weightless entries offer nothing");
    Test_Check(Lists_ChooseWeightedEntry(one) == 5, "the only entry is chosen");
    Test_Check(Lists_ChooseWeightedTableEntry(&table) == -1, "a weightless table offers nothing");
}

static void test_signed_bits(void) {
    u8 data[8] = {0x05, 0xFF, 0xFF, 0xFF, 0x80, 0, 0, 0};
    BitReader reader = {.data = data, .bitPos = 0};
    Test_Check(AnimPool_ReadSignedBits(&reader, 3) == -3, "three bits keep their sign");
    Test_Check(AnimPool_ReadSignedBits(&reader, 0) == 0, "no bits read as zero");
    reader.bitPos = 8;
    Test_Check(AnimPool_ReadSignedBits(&reader, 32) == (s32)0x80FFFFFFU, "a whole word keeps its bits");
}

static void test_curve(void) {
    SampledCurve curve = {.type = 0, .samples = {0}, .length = 1.0f};
    curve.samples[15] = 255;
    SampledEffectCurveState player = {.curve = &curve, .time = 5.0f, .value = 0.0f};
    Test_Check(Control_SampleEffectCurve(&player) == 1.0f, "a finished curve holds its last sample");
    player.time = NAN;
    Test_Check(Control_SampleEffectCurve(&player) == 0.0f, "a time that is no number takes the first sample");
    curve.length = 0.0f;
    Test_Check(Control_SampleEffectCurve(&player) == 0.0f, "a curve without a length has no level");
}

static void test_small_maths(void) {
    Test_Check(Control_CombineStick(160) == 40, "two full sticks keep their direction");
    Test_Check(Control_CombineStick(-508) == -80 && Control_CombineStick(508) == 80, "the sum stays in reach");
    Test_Check(Ghot_ParticleLifetime(INFINITY) == INT16_MAX, "a model of no scale takes the longest life");
    Test_Check(Ghot_ParticleLifetime(NAN) == 0 && Ghot_ParticleLifetime(12.5f) == 12, "ordinary lifetimes truncate");
    Test_Check(ContPad_SwapButtonPairs(0x10000) == 8 && ContPad_SwapButtonPairs(8) == 0x10000, "bit 3 and 16 swap");
    Test_Check(ContPad_SwapButtonPairs(0x80004) == 0x80004 && ContPad_SwapButtonPairs(4) == 0x80000, "bit 2 and 19");
}

static void test_links(void) {
    SceneLightVolume volume = {0};
    for (int i = 0; i < 100; ++i) {
        g_lightAnimationOffsetTable[i] = (s8)i;
    }
    g_gameLoopFrameCount = INT32_MIN;
    const f32 offset = Link_GetLightAnimationOffset(&volume);
    Test_Check(offset >= 0.0f && offset < 90.0f, "a wrapped frame counter stays inside the table");

    /* The table moves one vertex: the second word lies past it. */
    s_vertex_table[1] = 1;
    s_vertex_table[2] = 0x00020202;
    s_vertex_table[3] = 0x00020202;
    CVector3 vertices[2] = {{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f}};
    Link_ApplyPackedVertexDeltas(s_vertex_table, 2, vertices);
    Test_Check(vertices[0].y == 4.0f && vertices[1].y == 0.0f, "a longer vertex list keeps its tail");
}

int main(void) {
    test_compare();
    test_bits();
    test_search_and_ease();
    test_weighted();
    test_signed_bits();
    test_curve();
    test_small_maths();
    test_links();
    puts("engine_bounds: ok");
    return 0;
}
