/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Sky_UpdateSceneEffects reads a camera through SkyEffectHostView. The camera keeps the model resource as a 32 bit guest
   word at +0x58 and its zoom blend float at +0x5C. A view that holds the resource as a host pointer reads both words as one
   64 bit pointer, so a non zero word next to the resource sent Scene_GetModelRecordByIndexPointer into unmapped memory
   (attract demo 2, retrace 9333). It also moved the host speed from +0x12C to +0x130. This test fills the words next to
   the resource with non zero data and checks the lookup, the sampled floats and the speed that reach the callees. */
#define _GNU_SOURCE
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "COMMON/DESCRIPTORRECAT29.H"
#include "COMMON/GAMEPLAY_REACTIONS.H"
#include "COMMON/WORLD.H"
#include "SCHED/SKY_POSTSCREENMESSAGE.H"
#include "TYPES.H"

#if __SIZEOF_POINTER__ <= 4
#error "this test covers the 64 bit guest pointer path"
#endif

extern void Sky_UpdateSceneEffects(Scene *scene, void *host);
extern s32 g_skyLayerDescriptorCount;
extern f32 g_frameElapsedTime;

#define GUEST_BASE 0x80300000u
#define CAMERA_SIZE 0x140
#define RESOURCE_OFFSET 0x58
#define ZOOM_OFFSET 0x5C
#define SPEED_OFFSET 0x12C
#define MODEL_INDEX 3

static struct {
    u16 modelIndex;
    char pad[14];
    unsigned char pack[8 + 8 * 100];
    CROMSkyLayer layers[2];
    SkyLayerRuntimeView objects[2];
    Scene scene;
    unsigned char camera[CAMERA_SIZE];
} arena;

Shared_World g_world;
int g_skyLayerDescriptors;
s32 g_skyLayerDescriptorCount;
f32 g_frameElapsedTime;
float g_skyRotorSpinScale;

void *n64c_guest_pointer(unsigned int word) {
    if (word < GUEST_BASE || word - GUEST_BASE >= sizeof arena) return 0;
    return (char *)&arena + (word - GUEST_BASE);
}

unsigned int n64c_guest_word(const void *host) {
    if (host == 0) return 0;
    if ((const char *)host >= (const char *)&arena && (const char *)host < (const char *)&arena + sizeof arena)
        return (unsigned int)((const char *)host - (const char *)&arena) + GUEST_BASE;
    return 0;
}

void *SetN64_GetPackSection(void *table, s32 index) {
    assert(index == 0);
    assert(table == &arena.pack[0] || table == (void *)&arena);
    return arena.pack;
}

static int height_calls;
static void *height_resource;
static f32 height_x, height_z;

f32 Region_GetPolygonHeight(void *resource, f32 x, f32 z) {
    height_calls++;
    height_resource = resource;
    height_x = x;
    height_z = z;
    return 5.0f;
}

void Gsky_GetObjectPositionAt260(CVector3 *out, void *host) {
    (void)host;
    out->x = out->y = out->z = 0.0f;
}

static int locate_calls;
void Textload_LocateTextureResource(s32 *texture, s32 section) {
    (void)texture;
    assert(section == 7);
    locate_calls++;
}

void List_RemoveIntrusive(void *list, void *node) {
    IntrusiveList *l = list;
    SkyLayerRuntimeView *n = node;
    assert(GUEST_GET(l->head, void *) == node);
    l->head = n->next;
}

s32 List_AppendIntrusive(IntrusiveList *list, void *node) {
    SkyLayerRuntimeView *n = node;
    GUEST_SET(n->next, (void *)0);
    GUEST_SET(list->head, node);
    return 0;
}

void List_PrependIntrusive(void *list, void *node) {
    (void)list;
    (void)node;
    assert(!"an active effect object was returned to the free list");
}

static void write_u32(unsigned int offset, unsigned int value) {
    memcpy(arena.camera + offset, &value, sizeof value);
}

static void write_f32(unsigned int offset, f32 value) {
    memcpy(arena.camera + offset, &value, sizeof value);
}

static void reset(void) {
    unsigned int offset;
    f32 height = 100.0f;
    u16 mask = 1;

    memset(&arena, 0, sizeof arena);
    memset(&g_world, 0, sizeof g_world);
    height_calls = 0;
    locate_calls = 0;
    height_resource = 0;

    GUEST_SET(g_world.modelSections, &arena.pack[0]);
    arena.modelIndex = MODEL_INDEX;
    /* The record Scene_GetModelRecordByIndexPointer returns for index 3: height at +0x20, flags at +0x44, mask at +0x56. */
    memcpy(&arena.pack[8 + MODEL_INDEX * 100 + 0x20], &height, sizeof height);
    memcpy(&arena.pack[8 + MODEL_INDEX * 100 + 0x56], &mask, sizeof mask);

    arena.layers[0].texture = 7;
    arena.layers[0].baseSpeed = 10.0f;
    arena.layers[0].hostScale = 2.0f;
    arena.layers[0].throttleRate = 1.0f;
    arena.layers[0].flags = 1;
    g_skyLayerDescriptors = (int)n64c_guest_word(&arena.layers[0]);
    g_skyLayerDescriptorCount = 1;
    g_frameElapsedTime = 0.5f;

    GUEST_SET(arena.scene.freeObjects.head, &arena.objects[0]);
    GUEST_SET(arena.scene.freeObjects.tail, &arena.objects[1]);
    GUEST_SET(arena.objects[0].next, &arena.objects[1]);

    /* Every word of the camera is non zero, so a field read at the wrong width or offset finds data. */
    for (offset = 0; offset < CAMERA_SIZE; offset += 4) write_u32(offset, 0x7ffe0000u + offset);
    write_u32(0x24, 0); /* stalled */
    write_f32(0x38, 11.0f); /* floorSampleX, the polygon height x */
    write_f32(0x40, 13.0f); /* floorSampleZ, the polygon height z */
    write_u32(RESOURCE_OFFSET, n64c_guest_word(&arena.modelIndex));
    write_u32(ZOOM_OFFSET, 0x3f800000u); /* zoomBlend 1.0f beside the resource word */
    write_f32(SPEED_OFFSET, 3.0f);
    write_f32(SPEED_OFFSET + 4, 99.0f); /* the word a shifted speed field would read */
}

int main(void) {
    SkyLayerRuntimeView *object;
    f32 depth;

    assert(sizeof(((Scene *)0)->objects) == 4);

    /* A resource word with a non zero neighbour finds the model record and spawns and updates the effect. */
    reset();
    Sky_UpdateSceneEffects(&arena.scene, arena.camera);
    assert(height_calls == 1);
    assert(height_resource == &arena.modelIndex);
    assert(height_x == 11.0f && height_z == 13.0f);
    assert(locate_calls == 1);
    assert(arena.scene.effectMask == 1);
    object = GUEST_GET(arena.scene.objects, SkyLayerRuntimeView *);
    assert(object == &arena.objects[0]);
    assert(GUEST_GET(object->descriptor, CROMSkyLayer *) == &arena.layers[0]);
    assert(object->throttle == 0.5f);
    depth = 10.0f + 3.0f * 2.0f; /* baseSpeed plus camera speed at +0x12C times hostScale */
    assert(object->depth == depth);

    /* A null resource word returns before any lookup. */
    reset();
    write_u32(RESOURCE_OFFSET, 0);
    Sky_UpdateSceneEffects(&arena.scene, arena.camera);
    assert(height_calls == 0);
    assert(arena.scene.effectMask == 0);

    /* A resource word outside guest memory resolves to no pointer and returns without a fault. */
    reset();
    write_u32(RESOURCE_OFFSET, 0x12345678u);
    Sky_UpdateSceneEffects(&arena.scene, arena.camera);
    assert(height_calls == 0);
    assert(arena.scene.effectMask == 0);

    puts("sky_host_view_guest64: ok");
    return 0;
}
