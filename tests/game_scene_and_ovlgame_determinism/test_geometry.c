/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The visibility records a level binds, the collision mesh it builds, and the trigger queries over
 * the records. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/LEVEL.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/OBJB.H"
#include "COMMON/PACKED.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/WORLD.H"
#include "MENU/SCENE_RESOURCE_PREVIEW_AND_COLLISION_VIEWS.H"
#include "SYSTEM/LIST.H"
#include "stubs.h"
#include "test_check.h"

#include <string.h>

enum { MAX_FACES = 61, MAX_VERTICES = 47, ACTORS = 9, LEVELS = 3, BITMAP_BYTES = 3 };

extern void Scene_UnpackVisibilityGeometry(uintptr_t argument,
                                           struct ResourceLoadRequest *loadRequest);
extern void Scene_BuildCollisionGeometry(uintptr_t argument,
                                         struct ResourceLoadRequest *loadRequest);
extern void Scene_FindActorTriggerRange(char *world, void *levelActor, uintptr_t *firstIndex,
                                        s32 *lastIndex);
extern s32 Scene_FindAlternateTriggerRange(char *world, u16 *triggerIds, uintptr_t *firstIndex,
                                           s32 *lastIndex);
extern void Scene_ActivateTriggersOfKind(Shared_World *world, s32 triggerKind);
extern s32 Scene_TestTriggerKindFlags(char *object, s32 type);
extern void Scene_DispatchSelectedEntityKinds(Shared_World *world);
extern void Scene_DispatchAndRecycleQueuedTriggers(Shared_World *scene);
extern void Scene_UpdatePendingObjects(Shared_World *pendingWorld);

float g_regionWordToFloatScaleDe;

static Shared_World s_world;

/* The records a callback was given, by their place in the primary or alternate array. */
static void record_call(const void *record) {
    const uintptr_t at = (uintptr_t)record;
    const uintptr_t primary = (uintptr_t)s_world.recordArray;

    if (at >= primary && at - primary < (uintptr_t)s_world.recordCount * sizeof(Record14)) {
        Run_Value(g_stubRun, (int64_t)(at - primary));
    } else {
        Run_Value(g_stubRun, -(int64_t)(at - (uintptr_t)s_world.alternateRecordArray) - 1);
    }
}

s32 Cinema_IsSequenceInWindow(void) {
    return 0;
}

void Cinema_ClearPlaybackFlag(void) {
    Run_Value(g_stubRun, 101);
}

void Cinema_SetPlaybackFlag(void) {
    Run_Value(g_stubRun, 102);
}

void Scene_DispatchEnabledEntityTrigger(Shared_World *world, void *item) {
    (void)world;
    record_call(item);
}

void Link_ActivateTrigger(void *trigger) {
    record_call(trigger);
}

void Link_DispatchTrigger(void *trigger) {
    record_call(trigger);
}

/* A pack that reaches the bitmap of a level: a table of levels, then `depth` tables that lead to
 * it. */
static void *level_bits(Run *run, int level, int slot, int slots, const u8 *bitmap) {
    const s32 unused = 0;
    const void *bitSections[2] = {&unused, bitmap};
    const size_t bitSizes[2] = {sizeof unused, BITMAP_BYTES};
    void *group = Run_Pack(run, 2, bitSections, bitSizes);
    const size_t groupSize = ((uint32_t *)group)[3];
    const void *levelSections[3] = {&unused, &unused, &unused};
    size_t levelSizes[3] = {sizeof unused, sizeof unused, sizeof unused};
    const void *levels[LEVELS];
    size_t sizes[LEVELS];
    const void *root[1];
    size_t rootSize[1];
    void *one;
    void *table;
    int i;

    levelSections[slot] = group;
    levelSizes[slot] = groupSize;
    one = Run_Pack(run, slots, levelSections, levelSizes);
    for (i = 0; i < LEVELS; i++) {
        levels[i] = i == level ? one : (const void *)&unused;
        sizes[i] = i == level ? ((uint32_t *)one)[1 + slots] : sizeof unused;
    }
    table = Run_Pack(run, LEVELS, levels, sizes);
    root[0] = table;
    rootSize[0] = ((uint32_t *)table)[1 + LEVELS];
    return Run_Pack(run, 1, root, rootSize);
}

typedef struct IndexSection {
    s32 tag;
    s32 count;
    u32 keys[MAX_FACES];
} IndexSection;

typedef struct RecordSection {
    s32 stride;
    s32 count;
    Record14 records[MAX_FACES];
} RecordSection;

static void fill_records(const Variant *variant, IndexSection *index, RecordSection *records,
                         int count, int keys) {
    int i;

    index->tag = 4;
    index->count = count;
    records->stride = (s32)sizeof(Record14);
    records->count = count;
    for (i = 0; i < count; i++) {
        Face *face = (Face *)&records->records[i];

        index->keys[i] = (u32)(i * keys / count);
        memset(face, 0, sizeof *face);
        records->records[i].coordinates[0] = (u32)(i * variant->width);
        records->records[i].coordinates[2] = (u32)(i * variant->height);
        face->flags = (u8)((i * 13) % 128);
        face->hidden = (u8)(i % 4);
        face->group = (u8)((i * 7) % 40);
    }
}

static void digest_records(Run *run, const void *index, const void *records, int count) {
    Run_Value(run, count);
    Run_Bytes(run, index, (size_t)count * sizeof(u32));
    Run_Bytes(run, records, (size_t)count * sizeof(Record14));
}

static void trigger_queries(Run *run) {
    LevelActor *actors = Run_Alloc(run, ACTORS * sizeof *actors);
    const size_t recordBytes = (size_t)s_world.recordCount * sizeof(Record14);
    const size_t alternateBytes = (size_t)s_world.alternateRecordCount * sizeof(Record14);
    uintptr_t first;
    s32 count;
    u16 id;
    int i;

    s_world.actors = actors;
    s_world.actorCount = ACTORS;
    for (i = 0; i < ACTORS; i++) {
        actors[i].flags = i == 4 ? 0x80000 : 0;
        first = 0;
        count = -1;
        Scene_FindActorTriggerRange((char *)&s_world, &actors[i], &first, &count);
        Run_Value(run, count);
        if (count != 0) {
            Run_Offset(run, (void *)first, s_world.recordArray, recordBytes);
        }
    }
    for (id = 0; id < 8; id++) {
        first = 0;
        count = -1;
        Run_Value(run, Scene_FindAlternateTriggerRange((char *)&s_world, &id, &first, &count));
        Run_Value(run, count);
        Run_Offset(run, (void *)first, s_world.alternateRecordArray, alternateBytes);
    }
    for (i = 0; i < 8; i++) {
        Run_Value(run, Scene_TestTriggerKindFlags((char *)&s_world, i % 4));
        Scene_ActivateTriggersOfKind(&s_world, i % 4);
    }
    Scene_DispatchSelectedEntityKinds(&s_world);
    Scene_UpdatePendingObjects(&s_world);

    for (i = 0; i < s_world.recordCount && i < 5; i++) {
        CActiveLink *link = (CActiveLink *)s_world.freeLinks.head;

        List_RemoveIntrusive(&s_world.freeLinks, link);
        link->object = &((Record14 *)s_world.recordArray)[i];
        List_AppendIntrusive(&s_world.activeLinks, link);
    }
    Scene_DispatchAndRecycleQueuedTriggers(&s_world);
    Run_Value(run, s_world.activeLinks.count);
    Run_Value(run, s_world.freeLinks.count);
}

static void visibility(Run *run) {
    static IndexSection index;
    static IndexSection alternateIndex;
    static RecordSection records;
    static RecordSection alternate;
    const Variant *variant = &run->variant;
    const int count = Variant_Count(variant, MAX_FACES);
    const int alternateCount = Variant_Count(variant, 17);
    const int level = variant->width % LEVELS;
    const u8 bitmap[BITMAP_BYTES] = {(u8)variant->width, (u8)variant->height, 0x5A};
    const void *sections[4];
    size_t sizes[4];
    void *node;
    void *request;
    CActiveLink *link;

    fill_records(variant, &index, &records, count, ACTORS);
    fill_records(variant, &alternateIndex, &alternate, alternateCount, 6);
    sections[0] = &index;
    sizes[0] = 8 + (size_t)count * sizeof(u32);
    sections[1] = &records;
    sizes[1] = 8 + (size_t)count * sizeof(Record14);
    sections[2] = &alternateIndex;
    sizes[2] = 8 + (size_t)alternateCount * sizeof(u32);
    sections[3] = &alternate;
    sizes[3] = 8 + (size_t)alternateCount * sizeof(Record14);
    node = Run_Pack(run, 4, sections, sizes);

    memset(&s_world, run->poison, sizeof s_world);
    s_world.level = level;
    s_world.bitSections = level_bits(run, level, 2, 3, bitmap);
    request = Run_Resource(run, node, ((uint32_t *)node)[5]);
    Scene_UnpackVisibilityGeometry((uintptr_t)&s_world, request);

    digest_records(run, s_world.recordIndex, s_world.recordArray, s_world.recordCount);
    digest_records(run, s_world.alternateRecordIndex, s_world.alternateRecordArray,
                   s_world.alternateRecordCount);
    Run_Value(run, s_world.freeLinks.count);
    Run_Value(run, s_world.activeLinks.count);
    for (link = (CActiveLink *)s_world.freeLinks.head; link != NULL;
         link = (CActiveLink *)link->next) {
        Run_Offset(run, link, s_world.linkPool, sizeof s_world.linkPool);
    }
    trigger_queries(run);
}

/* Lays records out as the byte planes TransposeRecords turns back into records. */
static void *planes(Run *run, const void *records, int stride, int count) {
    const size_t size = 8 + (size_t)stride * (size_t)count;
    s32 *block = Run_Alloc(run, size);
    u8 *out = (u8 *)&block[2];
    const u8 *in = records;
    int column;
    int row;

    block[0] = stride;
    block[1] = count;
    for (column = 0; column < count; column++) {
        for (row = 0; row < stride; row++) {
            out[row * count + column] = in[column * stride + row];
        }
    }
    return block;
}

static void collision(Run *run) {
    const Variant *variant = &run->variant;
    const int vertexCount = 2 + Variant_Count(variant, MAX_VERTICES);
    const int triangleCount = Variant_Count(variant, MAX_FACES);
    const int level = variant->height % LEVELS;
    const u8 bitmap[BITMAP_BYTES] = {(u8)variant->height, 0xC3, (u8)variant->width};
    s32 vertices[MAX_VERTICES + 2][4];
    Packed faces[MAX_FACES];
    u8 leading[64];
    u8 trailing[40];
    const void *sections[4];
    size_t sizes[4];
    void *node;
    void *request;
    const CollisionBuildHeader *header;
    const CollisionBuildVertexList *vertexList;
    const CollisionBuildTriangleList *triangles;
    size_t blockBytes;
    int i;
    int k;

    for (i = 0; i < vertexCount; i++) {
        vertices[i][0] = (s32)(((int64_t)i * variant->width) % 30011) * 256;
        vertices[i][1] = -(s32)(((int64_t)i * variant->height) % 20011) * 16;
        vertices[i][2] = (s32)(((int64_t)i * 977) % (variant->height + 1)) * 256;
        vertices[i][3] = i * 64;
    }
    memset(faces, 0, sizeof faces);
    for (i = 0; i < triangleCount; i++) {
        faces[i].kind = (unsigned short)(i % 5);
        faces[i].flags = (unsigned short)(i % 3 == 0 ? 0x2000 : i);
        faces[i].mask = (i % 4) * 2;
        for (k = 0; k < 3; k++) {
            faces[i].first[k] = (unsigned short)((i + k) % vertexCount);
            faces[i].second[k] =
                (unsigned short)((i + k) % 4 == 0 ? 0xFFFF : (i * 3 + k) % triangleCount);
        }
    }
    for (i = 0; i < (int)sizeof leading; i++) {
        leading[i] = (u8)(i * 3 + variant->width);
    }
    for (i = 0; i < (int)sizeof trailing; i++) {
        trailing[i] = (u8)(i * 5 + variant->height);
    }
    sections[0] = planes(run, leading, 8, 8);
    sizes[0] = 8 + sizeof leading;
    sections[1] = planes(run, vertices, 16, vertexCount);
    sizes[1] = 8 + (size_t)vertexCount * 16;
    sections[2] = planes(run, faces, (int)sizeof(Packed), triangleCount);
    sizes[2] = 8 + (size_t)triangleCount * sizeof(Packed);
    sections[3] = planes(run, trailing, 8, 5);
    sizes[3] = 8 + sizeof trailing;
    node = Run_Pack(run, 4, sections, sizes);

    memset(&s_world, run->poison, sizeof s_world);
    s_world.level = level;
    s_world.secondaryLevels = level_bits(run, level, 0, 1, bitmap);
    s_world.resources.minimumCollisionY = 1.0e9f;
    g_defaultCameraSurfaceType = 6;
    g_regionWordToFloatScaleDe = 1.0f / 256.0f;
    request = Run_Resource(run, node, ((uint32_t *)node)[5]);
    Scene_BuildCollisionGeometry((uintptr_t)&s_world, request);

    header = Run_ResourceData(request);
    Run_Value(run, header->count);
    Run_Bytes(run, header->offsets, sizeof header->offsets);
    blockBytes = (size_t)header->offsets[4];
    Run_Bytes(run, (const u8 *)header + header->offsets[0], sizes[0]);
    vertexList = (const void *)((const u8 *)header + header->offsets[1]);
    Run_Bytes(run, vertexList, sizes[1]);
    triangles = (const void *)((const u8 *)header + header->offsets[2]);
    Run_Value(run, triangles->kind);
    Run_Value(run, triangles->count);
    for (i = 0; i < triangleCount; i++) {
        const CollisionBuildTriangle *triangle = &triangles->items[i];

        Run_Value(run, triangle->fields.kind);
        Run_Value(run, triangle->fields.flags);
        Run_Value(run, triangle->fields.mask);
        for (k = 0; k < 3; k++) {
            Run_Offset(run, triangle->fields.v[k], header, blockBytes);
            Run_Offset(run, triangle->fields.adj[k], header, blockBytes);
        }
    }
    Run_Bytes(run, (const u8 *)header + header->offsets[3], sizes[3]);
    Run_Float(run, s_world.resources.minimumCollisionY);
}

void Geometry_Scenario(Run *run) {
    g_stubRun = run;
    visibility(run);
    collision(run);
}
