#include <string.h>
#include <stddef.h>
#include <stdint.h>
#include "PORT/GAME_FAIL.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/HOST_LIBC.H"
#include "COMMON/RESULTS.H"
#include "TYPES.H"
#include "include_asm.h"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "RENDER/GETPACKSECTION.H"
#include "GAMEFLOW/GAMEFLOW.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "RENDER/EFFECT_POOL_OPERATIONS.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/TRIPLE.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "RENDER/VISIBLE_EFFECT_NODE_VIEWS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "WORLD/BARREL_SPAWNACTOREFFECT_DATA.H"
#include "GAMEFLOW/SPAWN_MODEL_EFFECT.H"

/* 8028FD2C_4.CPP */
s32 GetPackSize(s32 *bitSet) {
    s32 *packBase;
    s32 packSize;
    GetPackBaseAndSize(bitSet, &packBase, &packSize);
    return packSize;
}

/**
 * Checks a pack table and the index of one of its sections. A pack table is the word count N, N offsets from the table
 * start and the total byte size. A table that is no pack stops the game.
 * @param table Start of the pack table.
 * @param index Section index.
 * @return The table as words.
 */
static const uint32_t *pack_table(const void *table, int index) {
    const uint32_t *words = table;

    if (words == NULL || index < 0 || (uint32_t)index >= words[0]) {
        G_Fatal("pack table %p has no section %d", table, index);
    }
    return words;
}

/**
 * Reads the byte span of one section of a pack table.
 * @param table Start of the pack table.
 * @param index Section index.
 * @param offset Receives the section offset from the table start.
 * @param size Receives the section size in bytes.
 */
static void pack_span(const void *table, int index, unsigned int *offset, unsigned int *size) {
    const uint32_t *words = pack_table(table, index);
    const uint32_t end = (uint32_t)index + 1u < words[0] ? words[2 + index] : words[1 + words[0]];

    if (end < words[1 + index]) {
        G_Fatal("pack table %p has a backwards section %d", table, index);
    }
    *offset = words[1 + index];
    *size = end - words[1 + index];
}

/* 8028FD2C_6.CPP */
/** Return the byte address named by an indexed word offset from the base. */
void *GetPackSection(void *table, s32 index) {
    return (u8 *)table + pack_table(table, index)[1 + index];
}

void *GetSizedPackSection(void * packAddress, s32 sectionIndex, s32 *sectionSizeOut) {

    unsigned int offset, size;
    pack_span(packAddress, sectionIndex, &offset, &size);
    *sectionSizeOut = (s32)size;
    return (u8 *)packAddress + offset;
}

s32 GetPackSectionSize(s32 *table, s32 index) {
    const uint32_t *words = (const uint32_t *)table;
    unsigned int offset, size;

    if (words == NULL || index < 0 || (uint32_t)index >= words[0]) {
        return 0;
    }
    pack_span(table, index, &offset, &size);
    return (s32)size;
}

/* 8028FD2C_7.CPP */
/** Add an indexed word from the first argument to the second argument. */
int GetDirectoryEntry(int *directory, int bankOffset, int level) {
    return bankOffset + (int)pack_table(directory, level)[1 + level];
}

s32 LocatePackSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut) {
    unsigned int offset, size;
    pack_span(directory, sectionIndex, &offset, &size);
    *sectionSizeOut = (s32)size;
    return bankOffset + (s32)offset;
}

s32 GetPackSectionOffsetAndSize(s32 directoryAddress, s32 sectionIndex, s32 *sectionSizeOut) {
    unsigned int offset, size;
    pack_span((const void *)(uintptr_t)(unsigned int)directoryAddress, sectionIndex, &offset, &size);
    *sectionSizeOut = (s32)size;
    return (s32)offset;
}

void GetPackBaseAndSize(int *directory, int **packBaseOut, int *packSizeOut) {
    const uint32_t *words = (const uint32_t *)directory;

    if (words == NULL) {
        G_Fatal("the pack table is missing");
    }
    *packBaseOut = directory;
    *packSizeOut = (int)words[1 + words[0]];
}

/* The payload size of a block whose header names two dimensions. A negative one, or a payload whose block with its
 * eight byte header passes 32 bits, stops the game. */
static s32 payload_bytes(s32 first, s32 second) {
    const s64 bytes = (s64)first * second;

    if (first < 0 || second < 0 || bytes > INT32_MAX - 8) {
        G_Fatal("data block of %d by %d has no size", first, second);
    }
    return (s32)bytes;
}

/* 8028FD2C_9.CPP */
int GetRecordBlockSize(int *recordHeader) {
    return payload_bytes(recordHeader[0], recordHeader[1]) + 8;
}

void GetChunkStorage(void *chunk, void **storageOut, s32 *sizeOut) {
    const struct ActorAnimationEventTable *table = chunk;

    *storageOut = chunk;
    *sizeOut = payload_bytes(table->entrySize, table->entryCount) + 8;
}

/* 8028FD2C_11.CPP */
void *GetChunkPayload(int *chunk, int *sizeOut) {
    *sizeOut = payload_bytes(chunk[0], chunk[1]);
    return &((ResidentDataChunk *)(chunk))->data[0];
}

/* Transposes the byte matrix after its eight-byte dimensions header and optionally copies the result back. */



void TransposeRecords(void *sourceBlock, void *destinationBlock, s32 copyBack)
{
  u8 *data = &((ResidentDataChunk *)(sourceBlock))->data[0];
  s32 columnCount;
  int first_column;
  s32 rowCount;
  s32 rowIndex;
  s32 columnIndex;
  s32 sourceOffset;
  u8 *sourceByte;
  u8 *destinationByte;
  first_column = 0;
  memcpy(destinationBlock, sourceBlock, 8);
  destinationByte = destinationBlock + 8;
  columnCount = ((struct IntPair *) sourceBlock)->second;
  rowCount = ((struct IntPair *) sourceBlock)->first;
  columnIndex = first_column;
  /* Checked before anything moves: one negative dimension would copy back a negative size. */
  (void)payload_bytes(rowCount, columnCount);
  if (columnCount > first_column)
  {
    do
    {
      rowIndex = 0;
      if (rowCount > 0)
      {
        sourceOffset = columnIndex;
        do
        {
          sourceByte = data + sourceOffset;
          sourceOffset += columnCount;
          rowIndex += 1;
          *destinationByte = *sourceByte;
          destinationByte += 1;
        }
        while (rowIndex < rowCount);
      }
      columnIndex += 1;
    }
    while (columnIndex < columnCount);
  }
  if (copyBack != 0)
  {
    memcpy(sourceBlock, destinationBlock, (columnCount * rowCount) + 8);
  }
}

/* Spawns a pooled object and registers its bounds and height. */

void GameObject_ResetActorMotion(void *);
s32 Scene_FindModelIdIndex(struct Shared_World *, s32);
s32 Scene_GetIndexedModelResource(void *, s32);
void Scene_SampleWorldLighting(void *, CVector3 *, void *);
void RecycleEffectNode(void *, void *);

extern s32 g_screenImageResourcesEnabled[];

_Static_assert(offsetof(struct EffectSlot, position) == offsetof(LevelActor, position0), "EffectSlot.position matches LevelActor");
_Static_assert(offsetof(struct EffectSlot, definition) == offsetof(LevelActor, definition), "EffectSlot.definition matches LevelActor");
_Static_assert(offsetof(struct EffectSlot, rotation) == offsetof(LevelActor, position1), "EffectSlot.rotation matches LevelActor");
_Static_assert(offsetof(struct EffectSlot, motionState) == offsetof(LevelActor, motionState), "EffectSlot.motionState matches LevelActor");
_Static_assert(offsetof(struct EffectSlot, flags) == offsetof(struct StaticObject, flags), "EffectSlot.flags matches StaticObject");
_Static_assert(offsetof(struct EffectSlot, lights) == offsetof(struct StaticObject, lights), "EffectSlot.lights matches StaticObject");
_Static_assert(offsetof(struct EffectSlot, cached) == offsetof(struct StaticObject, cached), "EffectSlot.cached matches StaticObject");
_Static_assert(offsetof(struct EffectSlot, next) == offsetof(SceneEffect, next), "EffectSlot.next matches SceneEffect");
_Static_assert(offsetof(SceneEffect, room) == offsetof(struct StaticObject, room), "SceneEffect.room matches StaticObject");
_Static_assert(offsetof(SceneEffect, definition) == offsetof(struct StaticObject, type), "SceneEffect.definition matches StaticObject");

void *SpawnModelEffect(char *container, s32 *referenceCounter, s32 modelId, CVector3 rotation, CVector3 position, void *room, f32 initialLifetime)
{
  CVector3 center;
  s32 type;
  f32 far_z;
  s32 modelResource;
  char *effectActor;
  char *previousActiveHead;
  if ((*g_screenImageResourcesEnabled) == 0)
  {
    return 0;
  }
  type = Scene_FindModelIdIndex(&g_world, modelId);
  if (type == (-1))
  {
    return 0;
  }
  if (((uintptr_t)((((EffectSlotPool *)(container))->free)))== 0)
#line 176
  {
    RecycleEffectNode(container, ((void *)(((EffectSlotPool *)(container))->tail)));
#line 178
  }
  /* An empty pool, or one whose oldest node cannot be recycled, has no node to give. */
  if (((EffectSlotPool *)(container))->free == NULL)
  {
    return 0;
  }
  effectActor = ((char *)(((EffectSlotPool *)(container))->free));
#line 180
  previousActiveHead = ((char *)(((EffectSlotPool *)(container))->head));
#line 181
  ((((EffectSlotPool *)(container))->free) = (void *)(((uintptr_t)(((SceneEffect *)(effectActor))->next))));
#line 182
  if (previousActiveHead != 0)
  {
    ((((SceneEffect *)(previousActiveHead))->prev) = (effectActor));
#line 185
  }
  { char *next = ((char *)(((EffectSlotPool *)(container))->head));
#line 187
  ((((SceneEffect *)(effectActor))->prev) = (void *)(0));
#line 188
  ((((SceneEffect *)(effectActor))->next) = (next)); }
#line 189
  ((((EffectSlotPool *)(container))->head) = (SceneEffect *)(effectActor));
#line 190
  if (((uintptr_t)((((EffectSlotPool *)(container))->tail)))== 0)
#line 191
  {
    ((((EffectSlotPool *)(container))->tail) = (SceneEffect *)(effectActor));
#line 193
  }
  ((SceneEffect *)(effectActor))->state = (s32) ((u32)(((SceneEffect *)(effectActor))->state) | 1U);
  GameObject_ResetActorMotion(effectActor);
  ((SceneEffect *)(effectActor))->lifetime = 0;
  modelResource = Scene_GetIndexedModelResource(&g_world, type);
  ((((SceneEffect *)(effectActor))->counter) = (referenceCounter));
#line 199
  if (referenceCounter != 0)
  {
    *referenceCounter += 1;
  }
  if (g_gameSettings.local != 0)
  {
    ((((SceneEffect *)(effectActor))->definition) = (&g_boundedEffectDefinition.header));
#line 206
  }
  else
  {
    ((((SceneEffect *)(effectActor))->definition) = (&g_defaultEffectDefinition.header));
#line 210
  }
  ((SceneEffect *)(effectActor))->lifetime = initialLifetime;
  ((SceneEffect *)(effectActor))->lifetimeState = 0;
  ((SceneEffect *)(effectActor))->model = (s16)type;
  position.y += 10.24f;
  ((SceneEffect *)(effectActor))->position = position;
  ((SceneEffect *)(effectActor))->angle = 0;
  ((SceneEffect *)(effectActor))->angleState = 0;
  ((SceneEffect *)(effectActor))->collisionState = 0;
  ((SceneEffect *)(effectActor))->collisionScale = 1.0f;
  ((SceneEffect *)(effectActor))->collisionFlags = 0;
  ((SceneEffect *)(effectActor))->minX = (f32) (position.x - 81.92f);
  ((SceneEffect *)(effectActor))->minY = (f32) (position.y - 81.92f);
  ((SceneEffect *)(effectActor))->minZ = (f32) (position.z - 81.92f);
  ((SceneEffect *)(effectActor))->maxX = (f32) (position.x + 81.92f);
  ((SceneEffect *)(effectActor))->maxY = (f32) (position.y + 81.92f);
  far_z = position.z;
  ((SceneEffect *)(effectActor))->resource = modelResource;
  ((SceneEffect *)(effectActor))->animation = -1;
  ((SceneEffect *)(effectActor))->frame = 0;
  ((SceneEffect *)(effectActor))->frameState = 0;
  ((SceneEffect *)(effectActor))->room = room;
  ((SceneEffect *)(effectActor))->boundsState = 0;
  ((SceneEffect *)(effectActor))->flags = 0x1A;
  ((SceneEffect *)(effectActor))->maxZ = (f32) (far_z + 81.92f);
  ((SceneEffect *)(effectActor))->rotation = rotation;
  ((SceneEffect *)(effectActor))->effectState = 0;
  center.x = ((SceneEffect *)(effectActor))->position.x;
  center.y = (((SceneEffect *)(effectActor))->position.y) + (Gobjinst_GetActorHeight(effectActor) * 0.5f);
  center.z = ((SceneEffect *)(effectActor))->position.z;
  Scene_SampleWorldLighting(&g_world, &center, &((StaticObject *)effectActor)->lights);
  return effectActor;
}

/* Updates a world's active actors: counts each actor's lifetime down by the frame time and expires it when the lifetime runs out or when its bounds leave the world box g_cameraVolumeBounds (unless it is flagged 0x200); an expired active actor loses its active bit, decrements its owner's counter and moves from the active list to the free list, and every other actor is updated through UpdateEffectMotionAndBounds. */

extern float g_frameElapsedTime;

void UpdateEffectPool(EffectSlotPool *world) {
    SceneEffect *actor;
    SceneEffect *next;
    s32 expired;
    f32 lifetime;

    next = ((SceneEffect *)(world->head));
#line 255
    if (next == 0) {
        return;
    }
    do {
        actor = next;
        next = ((SceneEffect *)(actor->next));
#line 261
        expired = 0;
        if (actor->lifetime > 0.0f) {
            lifetime = actor->lifetime - g_frameElapsedTime;
            actor->lifetime = lifetime;
            if (lifetime <= 0.0f) {
                expired = 1;
            }
        }
        if (!((g_cameraVolumeBounds.max.x > actor->minX) && (g_cameraVolumeBounds.min.x < actor->maxX) &&
              (g_cameraVolumeBounds.max.z > actor->minZ) && (g_cameraVolumeBounds.min.z < actor->maxZ) &&
              (g_cameraVolumeBounds.max.y > actor->minY) && (g_cameraVolumeBounds.min.y < actor->maxY))) {
            if (!((u32)actor->flags & 0x200U)) {
                expired = 1;
            }
        }
        if (expired) {
            if ((u32)actor->state & 1U) {
                actor->state = (s32)((u32)actor->state & ~1U);
                if (((uintptr_t)(actor->counter))!= 0) {
#line 280
                    (*((s32 *)(actor->counter)))--;
#line 281
                }
                if (((uintptr_t)(actor->prev))!= 0) {
#line 283
                    ((SceneEffect *)(actor->prev))->next = actor->next;
#line 284
                }
                if (((uintptr_t)(actor->next))!= 0) {
#line 286
                    ((SceneEffect *)(actor->next))->prev = actor->prev;
#line 287
                }
                if (((SceneEffect *)(world->head))== actor) {
#line 289
                    world->head = actor->next;
                }
                if (((SceneEffect *)(world->tail))== actor) {
#line 292
                    world->tail = actor->prev;
                }
                actor->next = world->free;
                ((actor->prev) = (void *)(0));
#line 296
                ((world->free) = (actor));
#line 297
            }
        } else {
            UpdateEffectMotionAndBounds(actor);
        }
    } while (next != 0);
}

void InitializeEffectSlot(struct EffectSlot *effectSlot) {
    ((effectSlot->definition) = (&g_defaultEffectDefinition.header));
#line 306
    effectSlot->active = 3;
    effectSlot->state = 0;
}

extern char g_primaryCollisionContext;
extern char g_secondaryCollisionContext;

extern void Simpinst_UpdateModelAndScale(SceneEffect *);
/* The definition (UNICOL.c) takes the target as one record. Three float arguments travel in three registers on a 64 bit
   host and the record in two, so the callee read the target shifted by one member. */
extern int Unicol_MoveActorWithCollision(SceneEffect *, CVector3, void *);
#line 315

void UpdateEffectMotionAndBounds(SceneEffect *effect)
{
  void *collisionContext;
  f32 motionHoldTime;
  f32 radius;
  f32 x;
  collisionContext = &g_secondaryCollisionContext;
  if (!((u32)((struct ActorDefinitionHeader *)(effect->definition))->gate & 4U))
#line 325
  {
    collisionContext = &g_primaryCollisionContext;
  }
  motionHoldTime = effect->lifetimeState;
  if (motionHoldTime > 0.0f)
  {
    effect->lifetimeState = (f32) (motionHoldTime - g_frameElapsedTime);
  }
  Simpinst_UpdateModelAndScale(effect);
  if (((ActorDefinitionHeader *)(effect->definition))!= (&g_defaultEffectDefinition.header))
#line 336
  {
    effect->rotation.x = 0.0f;
    effect->rotation.y = 0.0f;
    effect->rotation.z = 0.0f;
  }
  Unicol_MoveActorWithCollision(effect, effect->position, collisionContext);
#line 342
  x = effect->position.x;
  radius = g_effectDefaultRadius;
  effect->minX = (f32) (x - radius);
  effect->minY = (f32) (effect->position.y - radius);
  effect->minZ = (f32) (effect->position.z - radius);
  effect->maxX = (f32) (effect->position.x + radius);
  {
    f32 z = effect->position.z + radius;
    f32 y = effect->position.y + radius;
    effect->maxY = y;
    effect->maxZ = z;
  }
}

/* 8028FD2C_12.CPP */
extern s32 Visdata_TestBoxAgainstFrustum(void *frustum, void *box);

extern void Simple_DrawCachedModel(void *obj);


extern s32 InstHdr_CanActorReceiveInteraction(void *actor);

/** Unlink an active node and return it to the global free list. */
void RecycleGlobalEffectNode(SceneEffect *node) {
    SceneEffect *oldHead;

    if ((u32)node->state & 1U) {
        node->state = (s32)((u32)node->state & ~1U);
        if (node->counter != NULL) {
            (*((s32 *)(node->counter)))--;
        }
        if (node->prev != NULL) {
            ((SceneEffect *)(node->prev))->next = node->next;
        }
        if (node->next != NULL) {
            ((SceneEffect *)(node->next))->prev = node->prev;
        }
        if (((SceneEffect *)(g_world.system11778.head)) == node) {
            g_world.system11778.head = node->next;
        }
        if (((SceneEffect *)(g_world.system11778.tail)) == node) {
            g_world.system11778.tail = node->prev;
        }
        oldHead = ((SceneEffect *)(g_world.system11778.free));
        node->prev = NULL;
        node->next = oldHead;
        g_world.system11778.free = node;
    }
}

void DrawVisibleEffects(char *effectPool, char *view) {
    EffectSlotPool *world = (void *)effectPool;
    GameplayCamera *camera = (void *)view;
    SceneEffect *entry;
    f32 value;
    f32 upper;
    f32 scale;
    f32 zero;

    Geometry_BeginModelBatch();
    entry = ((SceneEffect *)(world->head));
#line 404
    if (entry != 0) {
        zero = 0.0f;
        upper = g_effectDefaultUpperBound;
        scale = g_effectDefaultScale;
        do {
            if ((camera->clipBounds[1].x > entry->minX) &&
                (camera->clipBounds[0].x < entry->maxX) &&
                (camera->clipBounds[1].z > entry->minZ) &&
                (camera->clipBounds[0].z < entry->maxZ) &&
                (camera->clipBounds[1].y > entry->minY) &&
                (camera->clipBounds[0].y < entry->maxY) &&
                (Visdata_TestBoxAgainstFrustum(camera->clipPlanes, &entry->minX) != 0)) {
                value = entry->lifetime;
                g_menuModelFillEnabled = 0;
                if ((value > zero) && (value <= upper)) {
                    g_menuModelFillEnabled = 1;
                    g_menuModelFillColor[3] = value * scale;
                }
                Simple_DrawCachedModel(entry);
                g_menuModelFillEnabled = 0;
            }
            entry = ((SceneEffect *)(entry->next));
#line 426
        } while (entry != 0);
    }
    Geometry_FlushModelBatch();
}

void CollectVisibleEffectNodes(EffectSlotPool *effectPool, Shared_World *world) {
    s32 count;
    s32 limit;
    SceneEffect *node;

    node = (SceneEffect *)(effectPool->head);
    if (node != NULL) {
        limit = 512;
        do {
            Simpinst_ClearCachedResource(node);
            if ((((u32)node->flags & 3U) == 2U) &&
                (InstHdr_CanActorReceiveInteraction(node) != 0) &&
                !((u32)node->flags & 0x100U) &&
                (g_cameraVolumeBounds.max.x > node->minX) &&
                (g_cameraVolumeBounds.min.x < node->maxX) &&
                (g_cameraVolumeBounds.max.z > node->minZ) &&
                (g_cameraVolumeBounds.min.z < node->maxZ) &&
                (g_cameraVolumeBounds.max.y > node->minY) &&
                (g_cameraVolumeBounds.min.y < node->maxY)) {
                count = world->interactiveCount;
                if (count != limit) {
                    world->interactive[count] = node;
                    world->interactiveCount = count + 1;
                }
            }
            node = (SceneEffect *)(node->next);
        } while (node != NULL);
    }
}

void *AllocateActorFromPool(EffectSlotPool *container)
{
  SceneEffect *actor;
  SceneEffect *node;
  SceneEffect *next;
  if (container->free == NULL)
  {
    RecycleEffectNode(container, container->tail);
  }
  /* An empty pool, or one whose oldest node cannot be recycled, has no node to give. */
  if (container->free == NULL)
  {
    return NULL;
  }
  node = (SceneEffect *)(container->free);
  next = (SceneEffect *)(container->head);
  container->free = node->next;
  if (next != NULL)
  {
    next->prev = node;
  }
  actor = (SceneEffect *)(container->head);
  node->prev = NULL;
  node->next = actor;
  container->head = node;
  if (container->tail == NULL)
  {
    container->tail = node;
  }
  node->state = (s32)((u32)node->state | 1U);
  GameObject_ResetActorMotion(node);
  node->lifetime = 0;
  return node;
}

/* 800CA494.CPP */
/* ROM-grounded data: src/g_EngineGameFlowRetainedWords1_GameFlow.c */
const float g_EngineGameFlowRetainedWords1[1] = {
    81.92f,
};

/* 800CA498.CPP */
/* ROM-grounded data: src/g_EngineGameFlowRetainedWords2_GameFlow.c */
const float g_EngineGameFlowRetainedWords2[2] = {
    7.5f, 34.0f,
};
