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
#include "COMMON/WORLD.H"
#include "ENGINE/SCENE_DRAWOPAQUEACTORS.H"
#include "ENGINE/SCENE_MODEL_RECORD.H"
#include "RENDER/GETPACKSECTION.H"

char *Scene_GetLinkedResourceSection(void *world, s32 resourceId) {
    return GetPackSection((((void *)(((Shared_World *)world)->objectSections))), resourceId);
#line 16
}

/** Return an indexed record from the table at object offset 0xA0. */
void *Scene_GetStridedWorldRecord(struct Shared_World *object, int index) {
    char *base = ((char *)(object->records));
#line 21
    int stride = *(int *)base;
    return base + (index * stride + 8);
}

extern void Gobjinst_DrawVisibleCachedActor(LevelActor *object, void *camera);

void Scene_DrawOpaqueActors(Shared_World *scene, void *camera) {
    LevelActor *object;
    s32 count;
    s32 i;
    s32 late;
    LevelActor **objects;

    Geometry_BeginModelBatch();
    count = scene->registeredCount;
    {
        void **gobjects = scene->registered;
        for (i = 0; i < count; i++) {
            object = ((LevelActor *)(gobjects[i]));
            if (object->flags & 4) {
                late = scene->drawableCount;
                if (late != 64) {
                    ((scene->drawables[late]) = (object));
                    scene->drawableCount = late + 1;
                }
            } else {
                Gobjinst_DrawVisibleCachedActor(object, camera);
            }
        }
    }
#line 62
    Geometry_FlushModelBatch();
}


extern void Particle_DrawRenderList(void *world, void *view);
#include "PORT/PARTICLE_PASS.H"
extern void Particle_DrawRenderListPass(void *world, void *view, ParticlePass pass);

void Scene_DrawWorldParticlesPass(void *world, void *view, ParticlePass pass) {
    Geometry_BeginModelBatch();
    Particle_DrawRenderListPass(&((Shared_World *)world)->batchSlotPool, view, pass);
    Geometry_FlushModelBatch();
}
void Scene_DrawWorldParticles(void *world, void *view) {
    Scene_DrawWorldParticlesPass(world, view, ParticlePass_All());
}

s32 Scene_FindModelIdIndex(struct Shared_World *world, s32 modelId)
{
  s32 count;
  s32 i;
  u16 *ptr;
  void *base;
  s32 masked;
  base = ((void *)(world->modelIds));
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
    unsigned short *base = (unsigned short *)(((char *)(((struct Shared_World *)(world))->modelIds)) + 8);
#line 121
    return base[modelIndex];
}

/* Changes an object's model when the requested model id is present in the resource bank, then rebuilds its model data. */

extern void Gobjinst_LoadModel(void *, void *, s32, s32);
static inline s32 find(SceneModelIdTable *table,u16 id) {
 s32 index=0,count; u16 *entry;entry=table->entries;count=table->count;
 if(count>0) { do {if(*entry==id) return index; index++;entry++;} while(index<count); }
 return -1;
}
void Scene_ChangeInstanceModel(Shared_World *world, ObjectSceneChangeInstanceModel *draw,
                               s32 modelId, s32 extra) {
    LevelActor *actor = (LevelActor *)draw;
    if (actor->type == modelId) return;
    s32 index = find(world->modelIds, modelId);
    if (index == -1) return;
    actor->modelIndex = index;
    actor->type = modelId;
    Gobjinst_LoadModel(actor, world->indexedDirectory, world->indexedBank, extra);
}

const Shared_Surface *Scene_GetModelRecordByIndexPointer(const Shared_World *world, const u16 *modelIndex) {
    void *sections;
    char *section;
    if (!modelIndex) return 0;
    sections = ((void *)(world->modelSections));
    if (!sections) return 0;
    section = GetPackSection(sections, 0);
    if (!section) return 0;
    return (const Shared_Surface *)(section + 8 + *modelIndex * SCENE_MODEL_RECORD_STRIDE);
#line 153
}


u32 Scene_GetModelSectionTwoIndex(Shared_World *world, void *record) {
    if (!world->modelSections || !record) return (u32)-1;
    StridedTable *table = GetPackSection(world->modelSections, 2);
    uintptr_t offset = (uintptr_t)record - (uintptr_t)table - 8;
    if (offset % sizeof(Node75) || offset / sizeof(Node75) >= (uintptr_t)table->count) return (u32)-1;
    return (u32)(offset / sizeof(Node75));
}

void *Scene_GetModelSectionTwoRecord(void *world, s32 modelId) {
    void *sections = ((void *)(((Shared_World *)world)->modelSections));
    if (!sections || modelId < 0) return 0;
    StridedTable *table = GetPackSection(sections, 2);
    if (modelId >= table->count) return 0;
    return &table->data[(uintptr_t)modelId * sizeof(Node75)];
}

extern s32 GetPackSectionSize(s32 *table, s32 index);

void Scene_SetSecondaryLevelBit(struct Shared_World *world, s32 index, s32 bitIndex, s32 enabled) {
    void *table;
    u8 *base1;
    u8 *base2;
    s32 mask;
    s32 idx;
    s32 idx2;

    table = GetPackSection(GetPackSection(GetPackSection(((void *)(world->secondaryLevels)), 0), index), 0);
#line 200
    GetPackSection(table, 0);
    GetPackSectionSize(table, 1);
    base1 = (u8 *) GetPackSection(table, 1);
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

    secondaryLevels = ((void *)(world->secondaryLevels));
#line 238
    levelIndex = world->level;
    table = GetPackSection(GetPackSection(GetPackSection(secondaryLevels, 0), levelIndex), 0);
    GetPackSection(table, 0);
    GetPackSectionSize(table, 1);
    base1 = (u8 *) GetPackSection(table, 1);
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

    secondaryLevels = ((void *)(world->secondaryLevels));
#line 273
    levelIndex = world->level;
    table = GetPackSection(GetPackSection(GetPackSection(secondaryLevels, 0), levelIndex), 0);
    GetPackSection(table, 0);
    GetPackSectionSize(table, 1);
    stateBits = (u8 *) GetPackSection(table, 1);
    mask = 1 << (bitIndex & 7);
    i = bitIndex;
    if (i < 0) {
        i += 7;
    }
    return (stateBits[i >> 3] & mask) != 0;
}
