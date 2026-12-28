/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The record sort, the resource unpack step and the mesh material helpers. */
#include <math.h>
#include <setjmp.h>
#include <string.h>

#include "ANIM/PPDECOM_SELECTIONSORTRANGE.H"
#include "COMMON/PACKEDMESHMATERIAL.H"
#include "RENDER/PARTICLE_SPAWNINTERPOLATEDTRAIL.H"
#include "RENDER/RUMBLE_EXPANDMESHMATERIAL.H"
#include "qcommon/com_rng.h"
#include "test_check.h"

void Test_Data(void);
f32 Rumble_SamplePackedFloatRange(s32 packedRange);
s32 Ppdecom_UnpackResource(void **handle, s32 retainUncompressed);
void Cache_ReplaceResourceBlock(s32 kind, void **handle, void *block);
void *Cache_AllocResourceBlock(s32 kind, void *handle, s32 size);
void G_Fatal(const char *format, ...);
void Textload_LocateTextureResource(s32 *resourceId, s32 sectionIndex);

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
    test_sort();
    test_unpack();
    test_material();
}
