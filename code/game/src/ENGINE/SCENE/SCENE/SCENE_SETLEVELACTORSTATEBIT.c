#include "COMMON/WORLDRECAT1B6A4.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "ENGINE/SCENE_SETLEVELACTORSTATEBIT.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/WORLD.H"
#include "COMMON/LIGHT_VOLUME_AND_TRIGGER_VIEWS.H"
#include "COMMON/WORLDSORTENTRY.H"
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "TYPES.H"
#include "RENDER/GETPACKSECTION.H"
#include "include_asm.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "COMMON/SCENE_CALLS.H"

/* SCENE_7.CPP */
extern s32 GetPackSectionSize(s32 *table, s32 index);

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

/* The state table of one level: kind 0 holds the actors, 1 the records and 2 the triggers. */
static void *levelStateTable(const Shared_World *world, s32 level, s32 kind) {
    return GetPackSection(GetPackSection(GetPackSection(((void *)(world->bitSections)), 0), level), kind);
}

/* The counter of one trigger, or null when the index names none. */
static u8 *triggerCounter(const Shared_World *world, s32 triggerIndex) {
    void *sections = GetPackSection(((void *)(world->bitSections)), 1);
    if (triggerIndex < 0 || triggerIndex >= GetPackSectionSize((s32 *)sections, 1)) return 0;
    return (u8 *)GetPackSection(sections, 1) + triggerIndex;
}

void Scene_SetLevelActorStateBit(void *world, s32 index, s32 actorIndex, s32 enabled) {
    Shared_World *scene = world;
    LevelActor *entry;
    LevelActor *cond;

    if (scene->mode == 2) {
        return;
    }
    if (scene->level == index && actorIndex >= 0 && actorIndex < scene->actorCount) {
        entry = &((LevelActor *)(scene->actors))[actorIndex];
#line 35
        cond = ((LevelActor *)(entry->definition));
#line 36
        if ((u32) (cond->kind - 9) < 2) {
            if ((u32)cond->modelIndex & 0x200u) {
                return;
            }
        }
    }
#line 43
    writeStateBit(levelStateTable(scene, index, 0), actorIndex, enabled);
}

void Scene_SetRecordBitForLevel(Shared_World *worldState, s32 index, s32 recordBitIndex, s32 enabled) {
#line 73
    writeStateBit(levelStateTable(worldState, index, 1), recordBitIndex, enabled);
}

void Scene_SetLevelRecordStateBit(void *world, struct StaticObject *object, s32 recordIndex) {
    Shared_World *scene = world;
#line 106
    writeStateBit(levelStateTable(scene, scene->level, 1), object->levelIndex, recordIndex);
}

void Scene_SetTriggerBitForLevel(Shared_World *worldState, s32 index, s32 triggerBitIndex, s32 enabled) {
#line 159
    writeStateBit(levelStateTable(worldState, index, 2), triggerBitIndex, enabled);
}

void Scene_SetTriggerStateBit(void *world, void *trigger, s32 triggerIndex) {
    Shared_World *scene = world;
    Record14 *item = trigger;
#line 193
    writeStateBit(levelStateTable(scene, scene->level, 2), item->reserved13, triggerIndex);
}

s32 Scene_TestTriggerStateBit(Shared_World *world, void *trigger) {
    s32 bitIndex = ((Record14 *)trigger)->reserved13;
#line 225
    const u8 *byte = stateByte(levelStateTable(world, world->level, 2), bitIndex);
    return byte && ((u32)*byte & (1u << ((u32)bitIndex % 8u))) != 0u;
}

/* SCENE_8.CPP */
void Scene_DecrementTriggerCounter(void *world, s32 triggerIndex) {
#line 260
    u8 *counter = triggerCounter(world, triggerIndex);
    if (counter) *counter -= 1;
}

/* SCENE_9.CPP */
extern s32 Defs_FindSortedValue(void *entries, s32 entryCount, s32 value);

extern s32 LocatePackSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut);


extern void CResource_UnpackRequest(uintptr_t argument, struct ResourceLoadRequest *loadRequest);


s32 Scene_TestTriggerCounterZero(void *world, s32 triggerIndex) {
#line 277
    const u8 *counter = triggerCounter(world, triggerIndex);
    return counter && *counter == 0;
}

void *Scene_RequestBinaryResourceByKey(Shared_World *world, s32 resourceId, s32 mode, s32 direct) {
    StridedTable *table;
    s32 idx;
    s32 resourceSize;
    s32 result;

    table = ((StridedTable *)(world->lookupTable));
#line 289
    idx = Defs_FindSortedValue(table->data, table->count, resourceId);
    if (idx == -1) {
        return 0;
    }
    result = LocatePackSection(((void *)(world->lookupDirectory)), world->lookupBank, idx, &resourceSize);
#line 294
    return Cache_RequestResource(0, (u32)result, (u32)result, (u32)resourceSize, (u32)mode, 0, (void *)&CResource_UnpackRequest, s_binaryBlockText, (u32)direct);
}

/* Starts a sound effect from the world's sound table: looks the id up (0 or unknown returns 0),
 * picks the effect's behaviour table (ids 5 and 7 have their own, everything else the default), sets
 * the loop/priority bits 0x4 or 0x18 from the id's range, and queues it through Cache_RequestResource. */

extern void CResource_UnpackRequest(uintptr_t argument, struct ResourceLoadRequest *loadRequest);

extern void Scene_UnpackImagesWithLowBoost(void *, void **);
extern void Scene_UnpackImagesWithHighBoost(void *, void **);
extern s32 s_graphicsetText;
/* The effects that take the loop and priority bits 0x18: the ids 1 to 7 and 100 to 104. The others take bit 4. */
static bool takes_priority(s32 id) {
    const bool first = id >= 1 && id <= 7;
    const bool second = id >= 100 && id <= 104;
    return first || second;
}

void *Scene_StartWorldEffect(Shared_World *world, s32 id, s32 flags, s32 extra) {
    s32 index;
    void *behaviour;
    s32 handle;
    s32 out;

    if (id == 0) {
        return 0;
    }
    index = Defs_FindSortedValue(((struct SceneModelIdTable *)(world->resourceKindTable))->entries, ((struct SceneModelIdTable *)(world->resourceKindTable))->count, id);
#line 312
    if (index == -1) {
        return 0;
    }
    switch (id) {
    case 5:
        behaviour = (void *)&Scene_UnpackImagesWithLowBoost;
        break;
    case 7:
        behaviour = (void *)&Scene_UnpackImagesWithHighBoost;
        break;
    default:
        behaviour = (void *)&CResource_UnpackRequest;
        break;
    }
    flags = (s32)((u32)flags | (takes_priority(id) ? 0x18u : 4u));
    handle = LocatePackSection(((void *)(world->resourceKindDirectory)), world->resourceKindBank, index, &out);
#line 346
    return Cache_RequestResource(0, (u32)handle, (u32)handle, (u32)out, (u32)flags, (uintptr_t)world, behaviour, (const char *)&s_graphicsetText, (u32)extra);
#line 347
}
