/* SPDX-License-Identifier: GPL-3.0-or-later */
/* What a level load binds from its geometry: the light direction of the level, and the group bits of its faces. A level
 * with no direction keeps none, and a group past the level's bitmap reads nothing. The real unit runs. */
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJB.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

extern void Scene_LoadSceneLight(Shared_World *scene);
extern void Scene_UnpackVisibilityGeometry(uintptr_t argument, struct ResourceLoadRequest *loadRequest);

u8 g_playerModelLighting[16];
u8 g_savedPlayerModelLighting[4];
u8 g_savedSecondaryMenuByteOptions[4];
u8 g_sceneLightDirection[8];
float g_lightDirectionLength = 127.0f;

static Shared_World world;
static struct IntPair index_section, record_count = {0, 2}, no_records;
static struct {
    s32 width, count;
    Face faces[2];
} records;
/* One byte of bitmap: group 1 is set. The byte after it is all set and belongs to no group. */
static u8 bitmap[2] = {0x02, 0xFF};
static int node, groups, level_bits;

void Graphu64_ScaleVector(f32 *out, f32 *in, f32 scale)
{
    int i;
    for (i = 0; i < 3; i++) {
        out[i] = in[i] * scale;
    }
}

s32 Ppdecom_UnpackResource(void ***handle, s32 retainUncompressed)
{
    (void)handle;
    (void)retainUncompressed;
    return 1;
}

void *GetPackSection(void *table, s32 index)
{
    if (table == &node) {
        void *sections[4] = {&record_count, &records, &no_records, &index_section};
        return sections[index];
    }
    if (table == &groups) {
        return &level_bits;
    }
    if (table == &level_bits) {
        return index == 2 ? (void *)&world : (void *)&level_bits;
    }
    return index == 1 ? (void *)bitmap : (void *)&index_section;
}

s32 GetPackSectionSize(s32 *table, s32 index)
{
    (void)table;
    (void)index;
    return 1;
}

void List_InitializeIntrusive(IntrusiveList *list, s32 prevOffset, s32 nextOffset)
{
    (void)list;
    (void)prevOffset;
    (void)nextOffset;
}

void List_AppendIntrusive(void *list, void *element)
{
    (void)list;
    (void)element;
}

int main(void)
{
    struct CROMLevel_t level = {0};
    void *payload = &node;
    void **resource = &payload;

    world.levelInfo = &level;
    world.lightDirection[0] = world.lightDirection[1] = world.lightDirection[2] = 5;
    Scene_LoadSceneLight(&world);
    Test_Check(world.lightDirection[0] == 0 && world.lightDirection[1] == 0 && world.lightDirection[2] == 0,
               "a level with no direction keeps none of the level before");
    level.m_Direction[2] = -2;
    Scene_LoadSceneLight(&world);
    Test_Check(world.lightDirection[2] == -127, "a direction is scaled to the light length");

    world.bitSections = &groups;
    records.faces[0].group = 1;
    records.faces[1].group = 9;
    records.faces[1].hidden = 1;
    records.faces[1].flags = 1;
    Scene_UnpackVisibilityGeometry((uintptr_t)&world, (struct ResourceLoadRequest *)&resource);
    Test_Check(records.faces[0].flags == 0xF0, "a face of a set group is marked");
    Test_Check(records.faces[1].flags == 0, "a group past the bitmap is not set and a hidden face is not solid");
    puts("scene_geometry: ok");
    return 0;
}
