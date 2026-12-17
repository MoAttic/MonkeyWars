#include "PORT/GUEST_ADDRESS.H"
#line 1
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/SCENERECAT10C0.H"
#include "SCENE/SCENE_UPDATEANDDRAWWORLD.H"
#include "TYPES.H"
#include "gbi.h"
#include "ENGINE/SCENE_DRAWOPAQUEACTORS.H"
#include "RENDER/SETN64_GETPACKSECTION.H"

char *Scene_GetLinkedResourceSection(void *world, s32 resourceId) {
#if __SIZEOF_POINTER__ > 4
    return SetN64_GetPackSection((GUEST_GET(((struct ScenePackResourceView *) ((s8 *) world))->pack, void *)), resourceId);
#else
#line 15
    return SetN64_GetPackSection((((struct ScenePackResourceView *) ((s8 *) world))->pack), resourceId);
#endif
#line 16
}

/** Return an indexed record from the table at object offset 0xA0. */
void *Scene_GetStridedWorldRecord(struct Shared_World *object, int index) {
#if __SIZEOF_POINTER__ > 4
    char *base = GUEST_GET(object->records, char *);
#else
#line 20
    char *base = (char *)object->records;
#endif
#line 21
    int stride = *(int *)base;
    return base + (index * stride + 8);
}

/* Draws a scene's object list inside a Geometry_BeginModelBatch and Geometry_FlushModelBatch pass: writes four G_MOVEWORD commands setting the words at 4, 0xC, 0x14 and 0x1C to 5, 5, 0xFFFB and 0xFFFB, then draws each object through Gobjinst_DrawVisibleCachedActor unless its flag 4 is set, in which case it is deferred to the scene's 64-entry late list. */






#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 46
extern Gfx *g_displayListCursor;
#endif


extern void Gobjinst_DrawVisibleCachedActor(LevelActor *object, void *camera);

void Scene_DrawOpaqueActors(SceneActorUpdateLists *scene, void *camera) {
    LevelActor *object;
    s32 count;
    s32 i;
    s32 late;
    LevelActor **objects;

    Geometry_BeginModelBatch();
    count = scene->count;
#if __SIZEOF_POINTER__ > 4
    gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, 4, 5);
#else
#line 60
    gSPMoveWord(g_displayListCursor++, G_MW_CLIP, 4, 5);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, 12, 5);
#else
#line 61
    gSPMoveWord(g_displayListCursor++, G_MW_CLIP, 12, 5);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, 20, 0xFFFB);
#else
#line 62
    gSPMoveWord(g_displayListCursor++, G_MW_CLIP, 20, 0xFFFB);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPMoveWord(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_MW_CLIP, 28, 0xFFFB);
#else
#line 63
    gSPMoveWord(g_displayListCursor++, G_MW_CLIP, 28, 0xFFFB);
#endif
#if __SIZEOF_POINTER__ > 4
    {
        N64cGuestPtr *gobjects = scene->objects;
        for (i = 0; i < count; i++) {
            object = GUEST_GET(gobjects[i], LevelActor *);
            if (object->flags & 4) {
                late = scene->lateCount;
                if (late != 64) {
                    GUEST_SET(scene->late[late], object);
                    scene->lateCount = late + 1;
                }
            } else {
                Gobjinst_DrawVisibleCachedActor(object, camera);
            }
        }
    }
#else
#line 50
    objects = scene->objects;
    for (i = 0; i < count; i++) {
        object = objects[i];
        if (object->flags & 4) {
            late = scene->lateCount;
            if (late != 64) {
                scene->late[late] = object;
                scene->lateCount = late + 1;
            }
        } else {
            Gobjinst_DrawVisibleCachedActor(object, camera);
        }
    }
#endif
#line 62
    Geometry_FlushModelBatch();
}


extern void Particle_DrawRenderList(void *world, void *view);
#if RAGE_NATIVE_SETTINGS
#include "PORT/PARTICLE_PASS.H"
extern void Particle_DrawRenderListPass(void *world, void *view, ParticlePass pass);
#endif

#if RAGE_NATIVE_SETTINGS
void Scene_DrawWorldParticlesPass(void *world, void *view, ParticlePass pass) {
#else
void Scene_DrawWorldParticles(void *world, void *view) {
#endif
    Gfx *cmd;

#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 72
    cmd = g_displayListCursor++;
#endif
    gSPMoveWord(cmd, G_MW_CLIP, 4, 1);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 74
    cmd = g_displayListCursor++;
#endif
    gSPMoveWord(cmd, G_MW_CLIP, 12, 1);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 76
    cmd = g_displayListCursor++;
#endif
    gSPMoveWord(cmd, G_MW_CLIP, 20, 0xFFFF);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 78
    cmd = g_displayListCursor++;
#endif
    gSPMoveWord(cmd, G_MW_CLIP, 28, 0xFFFF);
    Geometry_BeginModelBatch();
#if RAGE_NATIVE_SETTINGS
    Particle_DrawRenderListPass((char *)world + 6920, view, pass);
#else
    Particle_DrawRenderList((char *)world + 6920, view);
#endif
    Geometry_FlushModelBatch();
}
#if RAGE_NATIVE_SETTINGS
void Scene_DrawWorldParticles(void *world, void *view) {
    Scene_DrawWorldParticlesPass(world, view, ParticlePass_All());
}
#endif

s32 Scene_FindModelIdIndex(struct Shared_World *world, s32 modelId)
{
  s32 count;
  s32 i;
  u16 *ptr;
  void *base;
  s32 masked;
#if __SIZEOF_POINTER__ > 4
  base = GUEST_GET(world->modelIds, void *);
#else
#line 93
  base = world->modelIds;
#endif
#line 94
  count = ((struct SceneModelIdTable *)(base))->count;
  ptr = &((struct SceneModelIdTable *)(base))->entries[0];
  i = 0;
  if (count <= 0)
  {
    goto fail;
  }
  masked = modelId & 0xFFFF;
  loop_2:
  if ((*ptr) == masked)
  {
 do { return i; } while (0);
  }

  i += 1;
  ptr += 1;
  if (i < count)
  {
    goto loop_2;
  }
  fail:
  return -1;

}

int Scene_GetModelIdAtIndex(void *world, int modelIndex) {
#if __SIZEOF_POINTER__ > 4
    unsigned short *base = (unsigned short *)(GUEST_GET(((struct Shared_World *)(world))->modelIds, char *) + 8);
#else
#line 120
    unsigned short *base = (unsigned short *)((char *)((struct Shared_World *)(world))->modelIds + 8);
#endif
#line 121
    return base[modelIndex];
}

/* Changes an object's model when the requested model id is present in the resource bank, then rebuilds its model data. */



extern void Gobjinst_LoadModel(ObjectSceneChangeInstanceModel *,void *,s32,s32);
static inline s32 find(SceneModelIdTable *table,u16 id) {
 s32 index=0,count; u16 *entry;entry=table->entries;count=table->count;
 if(count>0) { do {if(*entry==id) return index; index++;entry++;} while(index<count); }
 return -1;
}
void Scene_ChangeInstanceModel(SceneModelBankView *modelBank,ObjectSceneChangeInstanceModel *draw,s32 modelId,s32 extra) {
 s32 index=0;
 if(draw->id!=modelId) {
#if __SIZEOF_POINTER__ > 4
 index=find(GUEST_GET(modelBank->table, SceneModelIdTable *),modelId);
#else
#line 137
 index=find(modelBank->table,modelId);
#endif
#line 138
 if(index!=-1){draw->index=index;draw->id=modelId;Gobjinst_LoadModel(draw,GUEST_PTR(modelBank->modelDirectory, void *),modelBank->directoryBank,extra);}
 }
}


void *Scene_GetModelRecordByIndexPointer(Shared_World *world, u16 *modelIndex) {
#if __SIZEOF_POINTER__ > 4
    void *sections;
    char *section;
    if (!modelIndex) return 0;
    sections = GUEST_GET(world->modelSections, void *);
    if (!sections) return 0;
    section = SetN64_GetPackSection(sections, 0);
    if (!section) return 0;
    return section + 8 + *modelIndex * 100;
#else
#line 144
    s32 base;
    s32 idx;

    if (modelIndex == 0) {
        return 0;
    }
    base = GUEST_WORD(int, ((char *)SetN64_GetPackSection(world->modelSections, 0)) + 8);
    idx = *modelIndex;
    return (void *)(base + idx * 100);
#endif
#line 153
}


u32 Scene_GetModelSectionTwoIndex(Shared_World *world, s32 modelId) {
#if __SIZEOF_POINTER__ > 4
    void *sections;
    u8 *section;
    u8 *record;
    u32 base, word;
    if (modelId == 0) return (u32)-1;
    sections = GUEST_GET(world->modelSections, void *);
    if (!sections) return (u32)-1;
    section = SetN64_GetPackSection(sections, 2);
    record = n64c_guest_to_host(modelId, 32);
    if (!n64c_host_to_guest(section, 8, &base) || !n64c_host_to_guest(record, 32, &word) ||
        word < base + 8 || (word - base - 8) % 32) return (u32)-1;
    return (word - base - 8) / 32;
#else
#line 157
    s32 offset;
    s32 result;

    if (modelId == 0) {
        return -1;
    }
    offset = GUEST_WORD(int, ((char *)SetN64_GetPackSection(world->modelSections, 2)) + 8);
    result = modelId - offset;
    return (u32)result >> 5;
#endif
#line 166
}







s32 Scene_GetModelSectionTwoRecord(void *world, s32 modelId) {
#if __SIZEOF_POINTER__ > 4
    void *sections = GUEST_GET(((Shared_World *)world)->modelSections, void *);
    StridedTable *table;
    u32 start, offset;
    if (!sections || modelId < 0) return 0;
    table = SetN64_GetPackSection(sections, 2);
    if (!n64c_host_to_guest(table, 8, &start) || modelId >= table->count ||
        (u32)modelId > (0xffffffffu - 40) / 32) return 0;
    offset = 8 + (u32)modelId * 32;
    if (!n64c_host_to_guest(table, offset + 32, &start)) return 0;
    return start + offset;
#else
#line 175
    s32 raw;
    s32 base;

    raw = GUEST_WORD(int, SetN64_GetPackSection(((Shared_World *)world)->modelSections, 2));
    base = raw + 8;
    if (modelId < 0 || modelId >= ((StridedTable *)raw)->count) {
        return 0;
    }
    return base + (modelId << 5);
#endif
#line 184
}

extern s32 SetN64_GetPackSectionSize(s32 *table, s32 index);




void Scene_SetSecondaryLevelBit(struct Shared_World *world, s32 index, s32 bitIndex, s32 enabled) {
    void *table;
    u8 *base1;
    u8 *base2;
    s32 mask;
    s32 idx;
    s32 idx2;

#if __SIZEOF_POINTER__ > 4
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(GUEST_GET(world->secondaryLevels, void *), 0), index), 0);
#else
#line 199
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(world->secondaryLevels, 0), index), 0);
#endif
#line 200
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    base1 = (u8 *) SetN64_GetPackSection(table, 1);
    base2 = base1;
    mask = 1 << (bitIndex & 7);
    if (enabled != 0) {
        idx = bitIndex;
        if (bitIndex < 0) {
            idx = bitIndex + 7;
        }
        base1[idx >> 3] |= mask;
        return;
    }
    idx2 = bitIndex;
    if (idx2 < 0) {
        idx2 += 7;
    }
    base2[idx2 >> 3] &= ~mask;
}

void Scene_EmptyHandlerAfterSetSecondaryLevelBit(void) {
}





void Scene_SetCurrentSecondaryLevelBit(struct Shared_World *world, s32 bitIndex, s32 enabled) {
    void *secondaryLevels;
    s32 levelIndex;
    void *table;
    u8 *base1;
    u8 *base2;
    s32 mask;
    s32 idx;
    s32 idx2;

#if __SIZEOF_POINTER__ > 4
    secondaryLevels = GUEST_GET(world->secondaryLevels, void *);
#else
#line 237
    secondaryLevels = world->secondaryLevels;
#endif
#line 238
    levelIndex = world->level;
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(secondaryLevels, 0), levelIndex), 0);
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    base1 = (u8 *) SetN64_GetPackSection(table, 1);
    base2 = base1;
    mask = 1 << (bitIndex & 7);
    if (enabled != 0) {
        idx = bitIndex;
        if (bitIndex < 0) {
            idx = bitIndex + 7;
        }
        base1[idx >> 3] |= mask;
        return;
    }
    idx2 = bitIndex;
    if (idx2 < 0) {
        idx2 += 7;
    }
    base2[idx2 >> 3] &= ~mask;
}





s32 Scene_TestCurrentSecondaryLevelBit(struct Shared_World *world, s32 bitIndex) {
    void *secondaryLevels;
    s32 levelIndex;
    void *table;
    u8 *stateBits;
    s32 mask;
    s32 i;

#if __SIZEOF_POINTER__ > 4
    secondaryLevels = GUEST_GET(world->secondaryLevels, void *);
#else
#line 272
    secondaryLevels = world->secondaryLevels;
#endif
#line 273
    levelIndex = world->level;
    table = SetN64_GetPackSection(SetN64_GetPackSection(SetN64_GetPackSection(secondaryLevels, 0), levelIndex), 0);
    SetN64_GetPackSection(table, 0);
    SetN64_GetPackSectionSize(table, 1);
    stateBits = (u8 *) SetN64_GetPackSection(table, 1);
    mask = 1 << (bitIndex & 7);
    i = bitIndex;
    if (i < 0) {
        i += 7;
    }
    return (stateBits[i >> 3] & mask) != 0;
}
