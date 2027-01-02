#include <stdlib.h>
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
#include "COMMON/SCENE_CALLS.H"
#include "PORT/GAME_FAIL.H"

void Scene_KeepDrawable(Shared_World *scene, void *instance) {
    if (scene->drawableCount == scene->drawableCapacity) {
        const s32 grown = scene->drawableCapacity ? scene->drawableCapacity * 2 : 64;
        void **moved = realloc((void *)scene->drawables, (size_t)grown * sizeof *moved);
        if (moved == NULL) {
            /* invariant: the host holds a few bytes for each thing that a view draws */
            G_Fatal("Scene_KeepDrawable: out of memory for %d instances", (int)grown);
        }
        scene->drawables = moved;
        scene->drawableCapacity = grown;
    }
    scene->drawables[scene->drawableCount++] = instance;
}

char *Scene_GetLinkedResourceSection(void *world, s32 resourceId) {
    return GetPackSection((((void *)(((Shared_World *)world)->objectSections))), resourceId);
#line 16
}

/** Return an indexed record from the table at object offset 0xA0. */
void *Scene_GetStridedWorldRecord(struct Shared_World *object, int index) {
    char *base = ((char *)(object->records));
#line 21
    int stride = *(int *)(void *)base;
    return base + (index * stride + 8);
}

extern void Gobjinst_DrawVisibleCachedActor(LevelActor *object, void *camera);

void Scene_DrawOpaqueActors(Shared_World *scene, void *camera) {
    LevelActor *object;
    s32 count;
    s32 i;

    Geometry_BeginModelBatch();
    count = scene->registeredCount;
    {
        void **gobjects = scene->registered;
        for (i = 0; i < count; i++) {
            object = ((LevelActor *)(gobjects[i]));
            if ((u32)object->flags & 4u) {
                Scene_KeepDrawable(scene, object);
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
  masked = (s32)((u32)modelId & 0xFFFFu);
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

/* The model id at a row of the id table, or -1 when the index names no row. */
int Scene_GetModelIdAtIndex(void *world, int modelIndex) {
    const struct SceneModelIdTable *table = (const struct SceneModelIdTable *)((struct Shared_World *)world)->modelIds;
#line 121
    if (modelIndex < 0 || modelIndex >= table->count) return -1;
    return table->entries[modelIndex];
}

/* Changes an object's model when the requested model id is present in the resource bank, then rebuilds its model data. */

extern void Gobjinst_LoadModel(void *, void *, s32, s32);
static inline s32 find(SceneModelIdTable *table,u16 id) {
 s32 index=0,count; u16 *entry;entry=table->entries;count=table->count;
 if(count>0) { do {if(*entry==id) return index; index++;entry++;} while(index<count); }
 return -1;
}
void Scene_ChangeInstanceModel(Shared_World *world, void *drawnActor, s32 modelId, s32 extra) {
    LevelActor *actor = drawnActor;
    if (actor->type == modelId) return;
    s32 index = find(world->modelIds, (u16)modelId);
    if (index == -1) return;
    actor->modelIndex = (s16)index;
    actor->type = (u16)modelId;
    Gobjinst_LoadModel(actor, world->indexedDirectory, world->indexedBank, extra);
}

extern s32 GetPackSectionSize(s32 *table, s32 index);

const Shared_Surface *Scene_GetModelRecordByIndexPointer(const Shared_World *world, const u16 *modelIndex) {
    void *sections;
    const char *section;
    u32 recordCount;
    size_t end;
    if (!modelIndex) return 0;
    sections = ((void *)(world->modelSections));
    if (!sections) return 0;
    /* Section 0 is the stride word, the record count word and then the records. */
    section = GetPackSection(sections, 0);
    recordCount = ((const u32 *)(const void *)section)[1];
    end = 8u + ((size_t)*modelIndex + 1u) * SCENE_MODEL_RECORD_STRIDE;
    if (*modelIndex >= recordCount || end > (size_t)GetPackSectionSize((s32 *)sections, 0)) return 0;
    return (const Shared_Surface *)(const void *)(section + end - SCENE_MODEL_RECORD_STRIDE);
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

/* Section 1 of a state table holds one bit for each index. An index outside it names no bit. */
static u8 *stateByte(void *table, s32 bitIndex) {
    if (bitIndex < 0 || bitIndex / 8 >= GetPackSectionSize((s32 *)table, 1)) return 0;
    return (u8 *)GetPackSection(table, 1) + bitIndex / 8;
}

static void writeStateBit(void *table, s32 bitIndex, s32 enabled) {
    u8 *byte = stateByte(table, bitIndex);
    const u32 mask = 1u << ((u32)bitIndex % 8u);
    if (!byte) return;
    *byte = (u8)(enabled ? (u32)*byte | mask : (u32)*byte & ~mask);
}

static void Scene_SetSecondaryLevelBit(struct Shared_World *world, s32 index, s32 bitIndex, s32 enabled) {
    void *table = GetPackSection(GetPackSection(GetPackSection(((void *)(world->secondaryLevels)), 0), index), 0);
#line 200
    writeStateBit(table, bitIndex, enabled);
}

void Scene_SetCurrentSecondaryLevelBit(struct Shared_World *world, s32 bitIndex, s32 enabled) {
    Scene_SetSecondaryLevelBit(world, world->level, bitIndex, enabled);
}

s32 Scene_TestCurrentSecondaryLevelBit(struct Shared_World *world, s32 bitIndex) {
    void *table = GetPackSection(GetPackSection(GetPackSection(((void *)(world->secondaryLevels)), 0), world->level), 0);
#line 273
    const u8 *byte = stateByte(table, bitIndex);
    return byte && ((u32)*byte & (1u << ((u32)bitIndex % 8u))) != 0u;
}
