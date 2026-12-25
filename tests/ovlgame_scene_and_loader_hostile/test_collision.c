/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile level data against the collision builder: no triangles, a failed allocation or unpack,
 * heights that are not numbers, short bit sets and backwards sections. The output block is
 * allocated at exactly the size asked for. The real unit, pack reader and record transpose run. */
#include "COMMON/OBJB.H"
#include "COMMON/PACKED.H"
#include "COMMON/WORLD.H"
#include "MENU/SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS.H"
#include "TYPES.H"
#include "hostile_pack.h"

#include <math.h>

extern void Scene_BuildCollisionGeometry(uintptr_t argument,
                                         struct ResourceLoadRequest *loadRequest);

enum { MOST = 1337, VERTICES = 3, SURFACE = 0x40, DISABLED = 0x2000, FACE = sizeof(Packed) };

int g_defaultCameraSurfaceType = SURFACE;

static Shared_World world;
static CollisionBuildMeshHandle block, output;
static void *output_bytes;
static s32 asked;
static int unpack_result = 1, refuse_block, replaced, in_window;
static void *replacement;
static u16 given_flags;

s32 Ppdecom_UnpackResource(void ***handle, s32 retainUncompressed) {
    (void)handle;
    (void)retainUncompressed;
    return unpack_result;
}

struct CacheResourceBlockView *Cache_AllocResourceBlock(s32 cache, void *handle, s32 total) {
    (void)cache;
    (void)handle;
    asked = total;
    if (refuse_block) {
        return NULL;
    }
    Test_Check(total >= 24, "the block holds its header");
    output_bytes = malloc((size_t)total);
    Test_Check(output_bytes != NULL, "the block is allocated");
    output.payload.data = output_bytes;
    return &output.canonical;
}

void Cache_ReplaceResourceBlock(s32 unused, struct CacheResourceBlockView **handle,
                                struct CacheResourceBlockView *with) {
    (void)unused;
    (void)handle;
    replacement = with;
    replaced++;
}

void Region_ScaleWordsToFloats(void *wordStorage) {
    (void)wordStorage;
}

void Region_DecodePackedRegion(CGameRegion *dst, Packed *src, char *base, int unused, char *extra) {
    CollisionBuildTriangle *tri = (CollisionBuildTriangle *)dst;
    CollisionBuildTriangle *first = (CollisionBuildTriangle *)extra;
    (void)src;
    (void)unused;
    memset(tri, 0, sizeof *tri);
    for (int i = 0; i < 3; i++) {
        tri->fields.v[i] = (CollisionBuildVertex *)base + i;
    }
    /* Each triangle neighbours the first one. */
    tri->fields.adj[1] = first;
    tri->fields.flags = tri == first ? given_flags : 0;
}

int Cinema_IsSequenceInWindow(void) {
    return in_window;
}

/* A section of count records of width bytes, as the byte planes the transpose reads. */
static unsigned char *planes(s32 width, s32 count, const void *records, uint32_t *size) {
    const unsigned char *from = records;
    *size = 8U + (uint32_t)width * (uint32_t)count;
    unsigned char *section = calloc(1, *size);
    Test_Check(section != NULL, "a section is allocated");
    memcpy(section, &width, 4);
    memcpy(section + 4, &count, 4);
    for (s32 i = 0; from != NULL && i < count; i++) {
        for (s32 r = 0; r < width; r++) {
            section[8 + r * count + i] = from[i * width + r];
        }
    }
    return section;
}

static const u8 *bit_bytes;
static uint32_t bit_size;

static void build(s32 triangles, const float heights[VERTICES]) {
    static const s32 header[2] = {1, 1};
    CollisionBuildVertex vertices[VERTICES] = {{0}};
    for (int i = 0; i < VERTICES; i++) {
        vertices[i].y = heights[i];
    }
    uint32_t first_size, vertex_size, face_size, last_size;
    unsigned char *first = planes(8, 2, NULL, &first_size);
    unsigned char *vertex = planes(16, VERTICES, vertices, &vertex_size);
    unsigned char *faces = planes(FACE, triangles, NULL, &face_size);
    unsigned char *last = planes(8, 1, NULL, &last_size);
    const Hostile_Section sections[4] = {
        {first, first_size}, {vertex, vertex_size}, {faces, face_size}, {last, last_size}};
    void *node = Hostile_Pack(4, sections);

    const Hostile_Section group[2] = {{header, 8}, {bit_bytes, bit_size}};
    void *group_table = Hostile_Pack(2, group);
    const Hostile_Section level[1] = {Hostile_Nested(group_table)};
    void *level_table = Hostile_Pack(1, level);
    const Hostile_Section levels[1] = {Hostile_Nested(level_table)};
    void *levels_table = Hostile_Pack(1, levels);
    const Hostile_Section root[1] = {Hostile_Nested(levels_table)};
    void *root_table = Hostile_Pack(1, root);
    world.secondaryLevels = root_table;
    world.level = 0;

    free(output_bytes);
    output_bytes = NULL;
    block.payload.data = node;
    block.payload.size = (s32)Hostile_Nested(node).size;
    CollisionBuildMeshHandle *held = &block;
    Scene_BuildCollisionGeometry((uintptr_t)&world, (struct ResourceLoadRequest *)&held);

    free(root_table);
    free(levels_table);
    free(level_table);
    free(group_table);
    free(node);
    free(first);
    free(vertex);
    free(faces);
    free(last);
}

static const CollisionBuildTriangleList *built(void) {
    const CollisionBuildHeader *header = output_bytes;
    Test_Check(header->count == 4 && header->offsets[0] == 24, "all four parts are copied");
    Test_Check(header->offsets[4] == asked, "the block is filled to its end");
    return (const CollisionBuildTriangleList *)((const char *)output_bytes + header->offsets[2]);
}

static void odd_counts(void) {
    static const int counts[] = {0, 1, 37, 419, MOST};
    static const uint32_t sizes[] = {0, 1, 7, 168};
    static const float heights[VERTICES] = {-37.0f, 984.0f, 1.0f};
    u8 bits[168];
    for (int i = 0; i < 168; i++) {
        bits[i] = (u8)(0xA5U ^ ((unsigned)i * 13U));
    }
    bit_bytes = bits;
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; s++) {
        bit_size = sizes[s];
        for (size_t c = 0; c < sizeof counts / sizeof counts[0]; c++) {
            world.resources.minimumCollisionY = 0.0f;
            build(counts[c], heights);
            const CollisionBuildTriangleList *list = built();
            Test_Check(list->count == counts[c] && replacement == &output.canonical,
                       "every face becomes a triangle");
            Test_Check(world.resources.minimumCollisionY == (counts[c] ? -37.0f : 0.0f),
                       "the lowest vertex is kept");
            for (int j = 0; j < counts[c]; j++) {
                const int set =
                    (uint32_t)(j / 8) < sizes[s] && (bits[j / 8] & (1U << ((unsigned)j % 8U)));
                Test_Check(((list->items[j].fields.flags & 0x400U) != 0) == set,
                           "only a face inside the bitmap takes its bit");
                Test_Check(list->items[j].fields.mask == SURFACE, "a face takes the surface");
            }
        }
    }
}

static void hostile_heights(void) {
    static const float nans[VERTICES] = {NAN, NAN, NAN};
    static const float mixed[VERTICES] = {INFINITY, NAN, -INFINITY};
    bit_size = 0;
    world.resources.minimumCollisionY = 5.0f;
    build(3, nans);
    Test_Check(world.resources.minimumCollisionY == 5.0f, "a height that is no number is ignored");
    build(3, mixed);
    Test_Check(isinf(world.resources.minimumCollisionY) && world.resources.minimumCollisionY < 0,
               "an endless depth is kept");
}

static void refusals(void) {
    static const float heights[VERTICES] = {-1.0f, -2.0f, -3.0f};
    bit_size = 0;
    given_flags = DISABLED;
    in_window = 1;
    build(2, heights);
    Test_Check(built()->items[1].fields.mask == SURFACE, "a disabled neighbour takes the surface");
    given_flags = 0;
    in_window = 0;

    world.resources.minimumCollisionY = 0.0f;
    refuse_block = 1;
    replaced = 0;
    build(37, heights);
    Test_Check(replaced == 1 && replacement == NULL && world.resources.minimumCollisionY == 0.0f,
               "a refused block replaces the resource with nothing");
    refuse_block = 0;

    unpack_result = 0;
    replaced = 0;
    asked = -1;
    build(37, heights);
    Test_Check(replaced == 0 && asked == -1, "a failed unpack builds nothing");
    unpack_result = 1;
}

static void corrupt_tables(void) {
    static const uint32_t backwards[6] = {4, 24, 16, 24, 24, 24};
    static const uint32_t short_table[3] = {0, 8, 0};
    CollisionBuildMeshHandle *held = &block;
    block.payload.data = (void *)backwards;
    block.payload.size = sizeof backwards;
    HOSTILE_EXPECT_FATAL(
        Scene_BuildCollisionGeometry((uintptr_t)&world, (struct ResourceLoadRequest *)&held),
        "a backwards section stops the game");
    block.payload.data = (void *)short_table;
    block.payload.size = sizeof short_table;
    HOSTILE_EXPECT_FATAL(
        Scene_BuildCollisionGeometry((uintptr_t)&world, (struct ResourceLoadRequest *)&held),
        "a table with no section stops the game");
}

static void reload_cycles(void) {
    static const float heights[VERTICES] = {-8.0f, 0.0f, 8.0f};
    bit_size = 0;
    world.resources.minimumCollisionY = 0.0f;
    for (int i = 0; i < 37; i++) {
        build(37, heights);
        Test_Check(built()->count == 37 && world.resources.minimumCollisionY == -8.0f,
                   "a reload builds the same block");
    }
}

int main(void) {
    _Static_assert(sizeof(Packed) <= sizeof(CollisionBuildTriangle), "faces fit their triangles");
    odd_counts();
    hostile_heights();
    refusals();
    corrupt_tables();
    reload_cycles();
    free(output_bytes);
    (void)puts("collision: ok");
    return 0;
}
