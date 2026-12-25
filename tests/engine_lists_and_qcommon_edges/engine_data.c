/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The curve stream decoder, the record sort, the resource unpack step and the mesh material
 * helpers. */
#include <math.h>
#include <setjmp.h>
#include <string.h>

#include "ANIM/PPDECOM_SELECTIONSORTRANGE.H"
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "ENGINE/CURVE.H"
#include "RENDER/PARTICLE_SPAWNINTERPOLATEDTRAIL.H"
#include "RENDER/RUMBLE_EXPANDMESHMATERIAL.H"
#include "qcommon/com_rng.h"
#include "test_check.h"

void Test_Data(void);
f32 Rumble_SamplePackedFloatRange(s32 packedRange);
s32 Curve_DecodePackedChannels(s16 **destinations, void *encoded, s32 channel_count);
s32 Ppdecom_UnpackResource(void **handle, s32 retainUncompressed);
void Cache_ReplaceResourceBlock(s32 kind, void **handle, void *block);
void *Cache_AllocResourceBlock(s32 kind, void *handle, s32 size);
void G_Fatal(const char *format, ...);
void Textload_LocateTextureResource(s32 *resourceId, s32 sectionIndex);

u32 g_curvePredictorBitWindow, g_curveSampleBitWindow;
s32 g_curvePredictorBitCount, g_curveSampleBitCount_de;
void *g_curvePredictorByteCursor, *g_curveSampleByteCursor;
s32 g_curvePredictorFirstCoefficients[4], g_curvePredictorSecondCoefficients[4];

static jmp_buf fatal;
static int allocations, replacements, located;
static bool refuse_allocation;
static void *replaced_block;
static unsigned char storage[16];
static void *block_slot = storage;

void G_Fatal(const char *format, ...) {
    (void)format;
    longjmp(fatal, 1);
}

void *Cache_AllocResourceBlock(s32 kind, void *handle, s32 size) {
    (void)kind;
    (void)handle;
    (void)size;
    ++allocations;
    return refuse_allocation ? NULL : (void *)&block_slot;
}

void Cache_ReplaceResourceBlock(s32 kind, void **handle, void *block) {
    (void)kind;
    (void)handle;
    ++replacements;
    replaced_block = block;
}

void Textload_LocateTextureResource(s32 *resourceId, s32 sectionIndex) {
    ++located;
    *resourceId = sectionIndex;
}

/* A stream of count samples over an all zero body, but for the bytes the caller sets. */
static void decode(const unsigned char *packed, s16 *out, s32 expected) {
    s16 *channels[1] = {out};
    Test_Check(Curve_DecodePackedChannels(channels, (void *)packed, 1) == expected,
               "curve: sample count");
}

static void test_curve(void) {
    unsigned char packed[256] = {0};
    s16 out[66];
    out[0] = 123;
    decode(packed, out, 0);
    Test_Check(out[0] == 123, "curve: an empty stream writes nothing");
    s16 *none[1] = {NULL};
    Test_Check(Curve_DecodePackedChannels(none, packed, 0) == 0, "curve: no channel");

    /* Four samples take 6 control bits, so the signed head byte is bits 6 to 13 of the body: here
     * 0x80. */
    packed[1] = 4;
    packed[3] = 0x20;
    out[4] = 123;
    decode(packed, out, 4);
    for (int i = 0; i < 4; ++i)
        Test_Check(out[i] == -32768, "curve: the head sample alone");
    Test_Check(out[4] == 123, "curve: stops at the count");

    /* Shift 15 on every group and every delta -4 drives the running sample onto the lower clamp. */
    memset(packed, 0, sizeof packed);
    packed[1] = 64;
    for (unsigned group = 0; group < 16U; ++group)
        for (unsigned bit = group * 6U; bit < group * 6U + 4U; ++bit)
            packed[2U + bit / 8U] |= (unsigned char)(1U << (bit % 8U));
    const unsigned samples = 2U + 16U * 6U / 8U;
    packed[samples] = 0x7F;
    for (unsigned bit = 8U + 2U; bit < 8U + 64U * 3U; bit += 3U)
        packed[samples + bit / 8U] |= (unsigned char)(1U << (bit % 8U));
    out[64] = 123;
    decode(packed, out, 64);
    Test_Check(out[63] == -32768 && out[64] == 123, "curve: clamps low");
}

typedef struct {
    int key;
    int tag;
} Record;

static int compare(void *left, void *right) {
    const int a = ((Record *)left)->key, b = ((Record *)right)->key;
    return (a > b) - (a < b);
}

static void swap(void *left, void *right) {
    const Record held = *(Record *)left;
    *(Record *)left = *(Record *)right;
    *(Record *)right = held;
}

static void test_sort(void) {
    enum { MOST = 1000 };
    static const u32 sizes[] = {0, 1, 2, 7, 8, 9, 31, MOST};
    static Record records[MOST + 2];
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s)
        for (int pattern = 0; pattern < 4; ++pattern) {
            const u32 n = sizes[s];
            long long before = 0, after = 0;
            records[0].key = records[n + 1].key = -77;
            for (u32 i = 0; i < n; ++i) {
                const int keys[] = {(int)i, (int)(n - i), 5, (int)(i * 7919U % 101U)};
                records[i + 1] = (Record){keys[pattern], (int)i};
                before += keys[pattern];
            }
            PpDecom_QuickSortRecords((char *)(records + 1), n, sizeof(Record), compare, swap);
            for (u32 i = 0; i < n; ++i) {
                after += records[i + 1].key;
                Test_Check(!i || records[i].key <= records[i + 1].key, "sort: ordered");
            }
            Test_Check(before == after && records[0].key == -77 && records[n + 1].key == -77,
                       "sort: the same keys inside the range");
        }
    PpDecom_QuickSortRecords((char *)records, 5, 0, NULL, NULL);
}

static void test_unpack(void) {
    alignas(4) static unsigned char payload[8] = {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h'};
    struct ResourcePayloadSizeView source = {payload, sizeof payload};
    void *resource = &source;
    void **handle = &resource;

    Test_Check(Ppdecom_UnpackResource(handle, 1) == 1 && !allocations && !replacements,
               "unpack: retained");
    Test_Check(Ppdecom_UnpackResource(handle, 0) == 1 && replacements == 1 &&
                   !memcmp(storage, payload, 8),
               "unpack: copied");
    source.byteCount = 0;
    memset(storage, 0, sizeof storage);
    Test_Check(Ppdecom_UnpackResource(handle, 0) == 1 && !storage[0], "unpack: empty resource");
    /* A refused allocation still reaches the replace step, with no block. */
    refuse_allocation = true;
    Test_Check(Ppdecom_UnpackResource(handle, 0) == 0 && replacements == 3 && !replaced_block,
               "unpack: allocation refused");

    const s32 compressed = 0x524E4301;
    memcpy(payload, &compressed, sizeof compressed);
    if (!setjmp(fatal)) {
        (void)Ppdecom_UnpackResource(handle, 1);
        Test_Check(false, "unpack: a compressed stream is fatal");
    }
}

static void test_material(void) {
    CROMSection section = {.textureId = -1, .flags = 0x40, .renderMode = 0xFFFF, .width = 0xFFFF};
    MeshMaterial material;
    Rumble_ExpandMeshMaterial(&material, &section);
    Test_Check(material.renderMode == -1 && !material.texture && material.width == 0xFFFF &&
                   !located,
               "material: no texture, render mode wraps");
    section.textureId = 0;
    section.flags = 0;
    Rumble_ExpandMeshMaterial(&material, &section);
    Test_Check(material.renderMode == -2 && located == 1, "material: texture zero is looked up");

    /* With no spread the high half is the whole float. The shared stream needs a seed first. */
    Com_RngReseed(1);
    Test_Check(Rumble_SamplePackedFloatRange(0) == 0.0f, "range: zero");
    Test_Check(Rumble_SamplePackedFloatRange(0x3F800000) == 1.0f, "range: one");
    Test_Check(isinf(Rumble_SamplePackedFloatRange(0x7F800000)), "range: infinity");
    Test_Check(isnan(Rumble_SamplePackedFloatRange(0x7FC00000)), "range: not a number");
    for (int i = 0; i < 64; ++i) {
        const f32 value = Rumble_SamplePackedFloatRange(0x3F803F80);
        Test_Check(value >= 1.0f && value <= 2.0f, "range: inside one to two");
    }
}

void Test_Data(void) {
    test_curve();
    test_sort();
    test_unpack();
    test_material();
}
