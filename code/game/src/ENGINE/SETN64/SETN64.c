#include "PORT/STORAGE_VIEW.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "COMMON/HOST_LIBC.H"
#include "COMMON/RESULTS.H"
#include "TYPES.H"
#include "include_asm.h"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "RENDER/SETN64_GETPACKSECTION.H"
#include "SETN64/SETN64.H"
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

/* 8028FD2C_4.CPP */
s32 SetN64_GetPackSize(s32 *bitSet) {
    s32 *packBase;
    s32 packSize;
    SetN64_GetPackBaseAndSize(bitSet, &packBase, &packSize);
    return packSize;
}

/* 8028FD2C_6.CPP */
/** Return the byte address named by an indexed word offset from the base. */
void *SetN64_GetPackSection(void *table, s32 index) {
#if __SIZEOF_POINTER__ > 4
    /* The table, its entry word and the section it names are checked against the arena (code/assets/pack_loader.c). */
    return native_pack_ram_section(table, index);
#else
#line 36
    s32 *entry = (s32 *)table + index;
    return (char *)table + entry[1];
#endif
#line 38
}

s32 SetN64_GetSizedPackSection(s32 packAddress, s32 sectionIndex, s32 *sectionSizeOut) {

#if __SIZEOF_POINTER__ > 4
    unsigned int offset, size;
    native_pack_ram_span_words(guest_pointer((unsigned int)packAddress), sectionIndex, &offset, &size);
    *sectionSizeOut = (s32)size;
    return packAddress + (s32)offset;
#else
#line 42
    s32 *next = (s32 *)(packAddress + ((sectionIndex + 1) * 4));
    s32 *entry = (s32 *)(packAddress + (sectionIndex * 4));
#line 44
    *sectionSizeOut = next[1] - entry[1];
    return packAddress + entry[1];
#endif
#line 46
}

s32 SetN64_GetPackSectionSize(s32 *table, s32 index) {
#if __SIZEOF_POINTER__ > 4
    /* Most callers discard the size and pass a table that is no pack, so an unreadable or backwards pair is 0, not a stop. */
    return native_pack_ram_section_size(table, index);
#else
#line 49
    s32 nextIndex = index + 1;
    s32 *next = &table[nextIndex];
    s32 *entry = &table[index];
    s32 size;
    s32 *output = &size;
    *output = next[1] - entry[1];
    return size;
#endif
#line 56
}

/* 8028FD2C_7.CPP */
/** Add an indexed word from the first argument to the second argument. */
int SetN64_GetDirectoryEntry(int *directory, int bankOffset, int level) {
#if __SIZEOF_POINTER__ > 4
    unsigned int offset;
    native_pack_ram_offset(directory, level, &offset);
    return bankOffset + (int)offset;
#else
#line 61
    directory += level;
    return bankOffset + directory[1];
#endif
#line 63
}

s32 SetN64_LocatePackSection(void *directory, s32 bankOffset, s32 sectionIndex, s32 *sectionSizeOut) {
#if __SIZEOF_POINTER__ > 4
    unsigned int offset, size;
    native_pack_ram_span_words(directory, sectionIndex, &offset, &size);
    *sectionSizeOut = (s32)size;
    return bankOffset + (s32)offset;
#else
#line 66

    s32 *next = (s32 *)(directory + ((sectionIndex + 1) * 4));
    s32 *entry = (s32 *)(directory + (sectionIndex * 4));
    *sectionSizeOut = next[1] - entry[1];
    return bankOffset + entry[1];
#endif
#line 71
}

s32 SetN64_GetPackSectionOffsetAndSize(s32 directoryAddress, s32 sectionIndex, s32 *sectionSizeOut) {
#if __SIZEOF_POINTER__ > 4
    unsigned int offset, size;
    native_pack_ram_span_words(guest_pointer((unsigned int)directoryAddress), sectionIndex, &offset, &size);
    *sectionSizeOut = (s32)size;
    return (s32)offset;
#else
#line 74

    s32 *next = (s32 *)(directoryAddress + ((sectionIndex + 1) * 4));
    s32 *entry = (s32 *)(directoryAddress + (sectionIndex * 4));
    *sectionSizeOut = next[1] - entry[1];
    return entry[1];
#endif
#line 79
}

void SetN64_GetPackBaseAndSize(int *directory, int **packBaseOut, int *packSizeOut) {
#if __SIZEOF_POINTER__ > 4
    unsigned int total;
    *packBaseOut = directory;
    native_pack_ram_total(directory, &total);
    *packSizeOut = (int)total;
#else
#line 82
    int *p;
    *packBaseOut = directory;
    p = directory + *directory;
    *packSizeOut = p[1];
#endif
#line 86
}

/* 8028FD2C_9.CPP */
int SetN64_GetRecordBlockSize(int *recordHeader) {
    return recordHeader[0] * recordHeader[1] + 8;
}

void SetN64_GetChunkStorage(void *chunk, void **storageOut, s32 *sizeOut) {
    *storageOut = chunk;
    *sizeOut = ((((struct ActorAnimationEventTable *) ((s8 *) chunk))->entrySize) * (((struct ActorAnimationEventTable *) ((s8 *) chunk))->entryCount)) + 8;
}

/* 8028FD2C_11.CPP */
void *SetN64_GetChunkPayload(int *chunk, int *sizeOut) {
    *sizeOut = chunk[0] * chunk[1];
    return &((ResidentDataChunk *)(chunk))->data[0];
}

/* Transposes the byte matrix after its eight-byte dimensions header and optionally copies the result back. */



void SetN64_TransposeRecords(void *sourceBlock, void *destinationBlock, s32 copyBack)
{
  char *data = &((ResidentDataChunk *)(sourceBlock))->data[0];
  s32 columnCount;
  int first_column;
  s32 rowCount;
  s32 rowIndex;
  s32 columnIndex;
  s32 sourceOffset;
  u8 *sourceByte;
  u8 *destinationByte;
  first_column = 0;
  Libc_CopyBytes(destinationBlock, sourceBlock, 8);
  destinationByte = destinationBlock + 8;
  columnCount = ((struct IntPair *) sourceBlock)->second;
  rowCount = ((struct IntPair *) sourceBlock)->first;
  columnIndex = first_column;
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
    Libc_CopyBytes(sourceBlock, destinationBlock, (columnCount * rowCount) + 8);
  }
}

/* Spawns a pooled object and registers its bounds and height. */

void GameObject_ResetActorMotion(void *);
s32 Scene_FindModelIdIndex(struct Shared_World *, s32);
s32 Scene_GetIndexedModelResource(void *, s32);
void Scene_SampleWorldLighting(void *, CVector3 *, void *);
void SetN64_RecycleEffectNode(void *, void *);

extern s32 g_screenImageResourcesEnabled[];

void *SetN64_SpawnModelEffect(char *container, s32 *referenceCounter, s32 modelId, CVector3 rotation, CVector3 position, s32 effectOwner, f32 initialLifetime)
{
  CVector3 center;
  s32 type;
  f32 far_z;
  s32 modelResource;
  char *effectActor;
  char *previousActiveHead;
  if (((*g_screenImageResourcesEnabled) == 0) || ((type = Scene_FindModelIdIndex(&g_world, modelId), type == (-1))))
  {
    return 0;
  }
#if __SIZEOF_POINTER__ > 4
  if (GUEST_GET_WORD((((EffectSlotPool *)(container))->free))== 0)
#else
#line 175
  if ((((EffectSlotPool *)(container))->free) == 0)
#endif
#line 176
  {
#if __SIZEOF_POINTER__ > 4
    SetN64_RecycleEffectNode(container, GUEST_GET(((EffectSlotPool *)(container))->tail, void *));
#else
#line 177
    SetN64_RecycleEffectNode(container, ((EffectSlotPool *)(container))->tail);
#endif
#line 178
  }
#if __SIZEOF_POINTER__ > 4
  effectActor = GUEST_GET(((EffectSlotPool *)(container))->free, char *);
#else
#line 179
  effectActor = ((EffectSlotPool *)(container))->free;
#endif
#line 180
#if __SIZEOF_POINTER__ > 4
  previousActiveHead = GUEST_GET(((EffectSlotPool *)(container))->head, char *);
#else
#line 180
  previousActiveHead = ((EffectSlotPool *)(container))->head;
#endif
#line 181
#if __SIZEOF_POINTER__ > 4
  GUEST_SET_WORD(((EffectSlotPool *)(container))->free, GUEST_GET_WORD(((SceneEffect *)(effectActor))->next));
#else
#line 181
  ((EffectSlotPool *)(container))->free = (void *) (((SceneEffect *)(effectActor))->next);
#endif
#line 182
  if (previousActiveHead != 0)
  {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(((SceneEffect *)(previousActiveHead))->prev, effectActor);
#else
#line 184
    ((SceneEffect *)(previousActiveHead))->prev = effectActor;
#endif
#line 185
  }
#if __SIZEOF_POINTER__ > 4
  { char *next = GUEST_GET(((EffectSlotPool *)(container))->head, char *);
#else
#line 186
  { char *next = ((EffectSlotPool *)(container))->head;
#endif
#line 187
#if __SIZEOF_POINTER__ > 4
  GUEST_SET_WORD(((SceneEffect *)(effectActor))->prev, 0);
#else
#line 187
  ((SceneEffect *)(effectActor))->prev = 0;
#endif
#line 188
#if __SIZEOF_POINTER__ > 4
  GUEST_SET(((SceneEffect *)(effectActor))->next, next); }
#else
#line 188
  ((SceneEffect *)(effectActor))->next = next; }
#endif
#line 189
#if __SIZEOF_POINTER__ > 4
  GUEST_SET(((EffectSlotPool *)(container))->head, effectActor);
#else
#line 189
  ((EffectSlotPool *)(container))->head = effectActor;
#endif
#line 190
#if __SIZEOF_POINTER__ > 4
  if (GUEST_GET_WORD((((EffectSlotPool *)(container))->tail))== 0)
#else
#line 190
  if ((((EffectSlotPool *)(container))->tail) == 0)
#endif
#line 191
  {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(((EffectSlotPool *)(container))->tail, effectActor);
#else
#line 192
    ((EffectSlotPool *)(container))->tail = effectActor;
#endif
#line 193
  }
  ((SceneEffect *)(effectActor))->state = (s32) ((((SceneEffect *)(effectActor))->state) | 1);
  GameObject_ResetActorMotion(effectActor);
  ((SceneEffect *)(effectActor))->lifetime = 0;
  modelResource = Scene_GetIndexedModelResource(&g_world, type);
#if __SIZEOF_POINTER__ > 4
  GUEST_SET(((SceneEffect *)(effectActor))->counter, referenceCounter);
#else
#line 198
  ((SceneEffect *)(effectActor))->counter = referenceCounter;
#endif
#line 199
  if (referenceCounter != 0)
  {
    *referenceCounter += 1;
  }
  if (g_gameSettings.local != 0)
  {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(((SceneEffect *)(effectActor))->definition, &g_boundedEffectDefinition.header);
#else
#line 205
    ((SceneEffect *)(effectActor))->definition = &g_boundedEffectDefinition.header;
#endif
#line 206
  }
  else
  {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(((SceneEffect *)(effectActor))->definition, &g_defaultEffectDefinition);
#else
#line 209
    ((SceneEffect *)(effectActor))->definition = &g_defaultEffectDefinition;
#endif
#line 210
  }
  ((SceneEffect *)(effectActor))->lifetime = initialLifetime;
  ((SceneEffect *)(effectActor))->lifetimeState = 0;
  ((SceneEffect *)(effectActor))->model = type;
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
  ((SceneEffect *)(effectActor))->owner = effectOwner;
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

/* Updates a world's active actors: counts each actor's lifetime down by the frame time and expires it when the lifetime runs out or when its bounds leave the world box g_cameraVolumeBounds (unless it is flagged 0x200); an expired active actor loses its active bit, decrements its owner's counter and moves from the active list to the free list, and every other actor is updated through SetN64_UpdateEffectMotionAndBounds. */

extern float g_frameElapsedTime;

void SetN64_UpdateEffectPool(EffectSlotPool *world) {
    SceneEffect *actor;
    SceneEffect *next;
    s32 expired;
    f32 lifetime;

#if __SIZEOF_POINTER__ > 4
    next = GUEST_GET(world->head, SceneEffect *);
#else
#line 254
    next = world->head;
#endif
#line 255
    if (next == 0) {
        return;
    }
    do {
        actor = next;
#if __SIZEOF_POINTER__ > 4
        next = GUEST_GET(actor->next, SceneEffect *);
#else
#line 260
        next = actor->next;
#endif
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
            if (!(actor->flags & 0x200)) {
                expired = 1;
            }
        }
        if (expired) {
            if (actor->state & 1) {
                actor->state &= ~1;
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET_WORD(actor->counter)!= 0) {
#else
#line 279
                if (actor->counter != 0) {
#endif
#line 280
#if __SIZEOF_POINTER__ > 4
                    (*GUEST_GET(actor->counter, s32 *))--;
#else
#line 280
                    (*actor->counter)--;
#endif
#line 281
                }
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET_WORD(actor->prev)!= 0) {
#else
#line 282
                if (actor->prev != 0) {
#endif
#line 283
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(actor->prev, SceneEffect *)->next = actor->next;
#else
#line 283
                    actor->prev->next = actor->next;
#endif
#line 284
                }
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET_WORD(actor->next)!= 0) {
#else
#line 285
                if (actor->next != 0) {
#endif
#line 286
#if __SIZEOF_POINTER__ > 4
                    GUEST_GET(actor->next, SceneEffect *)->prev = actor->prev;
#else
#line 286
                    actor->next->prev = actor->prev;
#endif
#line 287
                }
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(world->head, SceneEffect *)== actor) {
#else
#line 288
                if (world->head == actor) {
#endif
#line 289
                    world->head = actor->next;
                }
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(world->tail, SceneEffect *)== actor) {
#else
#line 291
                if (world->tail == actor) {
#endif
#line 292
                    world->tail = actor->prev;
                }
                actor->next = world->free;
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(actor->prev, 0);
#else
#line 295
                actor->prev = 0;
#endif
#line 296
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(world->free, actor);
#else
#line 296
                world->free = actor;
#endif
#line 297
            }
        } else {
            SetN64_UpdateEffectMotionAndBounds(actor);
        }
    } while (next != 0);
}

void SetN64_InitializeEffectSlot(struct EffectSlot *effectSlot) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(effectSlot->definition, &g_defaultEffectDefinition);
#else
#line 305
    effectSlot->definition = &g_defaultEffectDefinition;
#endif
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

void SetN64_UpdateEffectMotionAndBounds(SceneEffect *effect)
{
  void *collisionContext;
  f32 motionHoldTime;
  f32 radius;
  f32 x;
  CVector3 saved;
  collisionContext = &g_secondaryCollisionContext;
#if __SIZEOF_POINTER__ > 4
  if (!(GUEST_GET(effect->definition, struct ActorDefinitionHeader *)->gate & 4))
#else
#line 324
  if (!(effect->definition->gate & 4))
#endif
#line 325
  {
    collisionContext = &g_primaryCollisionContext;
  }
  motionHoldTime = effect->lifetimeState;
  if (motionHoldTime > 0.0f)
  {
    effect->lifetimeState = (f32) (motionHoldTime - g_frameElapsedTime);
    saved = effect->position;
  }
  Simpinst_UpdateModelAndScale(effect);
#if __SIZEOF_POINTER__ > 4
  if (GUEST_GET(effect->definition, ActorDefinitionHeader *)!= (&g_defaultEffectDefinition))
#else
#line 335
  if (effect->definition != (&g_defaultEffectDefinition))
#endif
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

extern unsigned char g_cameraVolumeBoundsMinZ[];
#define g_cameraVolumeBoundsMinZ STORAGE_VIEW(g_cameraVolumeBoundsMinZ, f32 [])

extern s32 InstHdr_CanActorReceiveInteraction(void *actor);

/** Unlink an active node and return it to the global free list. */
void SetN64_RecycleGlobalEffectNode(EffectPoolNode *node) {
    EffectPoolNode *oldHead;

    if (node->flags & 1) {
        node->flags &= ~1;
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(node->reference_count)!= 0) {
#else
#line 371
        if (node->reference_count != 0) {
#endif
#line 372
#if __SIZEOF_POINTER__ > 4
            (*GUEST_GET(node->reference_count, int *))--;
#else
#line 372
            (*node->reference_count)--;
#endif
#line 373
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(node->previous)!= 0) {
#else
#line 374
        if (node->previous != 0) {
#endif
#line 375
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(node->previous, EffectPoolNode *)->next = node->next;
#else
#line 375
            node->previous->next = node->next;
#endif
#line 376
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(node->next)!= 0) {
#else
#line 377
        if (node->next != 0) {
#endif
#line 378
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(node->next, EffectPoolNode *)->previous = node->previous;
#else
#line 378
            node->next->previous = node->previous;
#endif
#line 379
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_effectPoolActiveHead, EffectPoolNode *) == node) {
#else
#line 380
        if (g_effectPoolActiveHead == node) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(g_effectPoolActiveHead, GUEST_GET(node->next, EffectPoolNode *));
#else
#line 381
            g_effectPoolActiveHead = node->next;
#endif
#line 382
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(g_effectPoolActiveTail, EffectPoolNode *) == node) {
#else
#line 383
        if (g_effectPoolActiveTail == node) {
#endif
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(g_effectPoolActiveTail, GUEST_GET(node->previous, EffectPoolNode *));
#else
#line 384
            g_effectPoolActiveTail = node->previous;
#endif
#line 385
        }
#if __SIZEOF_POINTER__ > 4
        oldHead = GUEST_GET(g_effectPoolFreeHead, EffectPoolNode *);
#else
#line 386
        oldHead = g_effectPoolFreeHead;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(node->previous, 0);
#else
#line 387
        node->previous = 0;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(node->next, oldHead);
#else
#line 388
        *(EffectPoolNode *volatile *) &node->next = oldHead;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(g_effectPoolFreeHead, node);
#else
#line 389
        g_effectPoolFreeHead = node;
#endif
    }
}

void SetN64_DrawVisibleEffects(char *effectPool, char *view) {
    EffectSlotPool *world = (void *)effectPool;
    GameplayCamera *camera = (void *)view;
    SceneEffect *entry;
    f32 value;
    f32 upper;
    f32 scale;
    f32 zero;

    Geometry_BeginModelBatch();
#if __SIZEOF_POINTER__ > 4
    entry = GUEST_GET(world->head, SceneEffect *);
#else
#line 403
    entry = world->head;
#endif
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
#if __SIZEOF_POINTER__ > 4
            entry = GUEST_GET(entry->next, SceneEffect *);
#else
#line 425
            entry = entry->next;
#endif
#line 426
        } while (entry != 0);
    }
    Geometry_FlushModelBatch();
}

void SetN64_CollectVisibleEffectNodes(VisibleEffectPoolView *effectPool, Results *results) {
    f32 *bounds;
    s32 count;
    s32 limit;
    NodeSetN64CollectVisibleEffectNodes *node;

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(effectPool->head, NodeSetN64CollectVisibleEffectNodes *);
#else
#line 437
    node = effectPool->head;
#endif
#line 438
    if (node != 0) {
        bounds = g_cameraVolumeBoundsMinZ + 1;
        limit = 512;
        do {
            Simpinst_ClearCachedResource(node);
            /* +0x19C is StaticObject's u16 flags. The cartridge loads the word at 0x19C and tests 0x30000 == 0x20000,
             * which is bits 0-1 of that u16 (the word's high half). */
            if (((node->flags & 3) == 2) &&
                (InstHdr_CanActorReceiveInteraction(node) != 0) &&
                !(node->flags & 0x100) &&
                (bounds[0] > node->x0) &&
                (bounds[-3] < node->y0) &&
                (bounds[2] > node->x2) &&
                (bounds[-1] < node->y2) &&
                (bounds[1] > node->x1) &&
                (bounds[-2] < node->y1)) {
                count = results->count;
                if (count != limit) {
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET(results->nodes[count], node);
#else
#line 456
                    results->nodes[count] = node;
#endif
#line 457
                    results->count = count + 1;
                }
            }
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(node->next, NodeSetN64CollectVisibleEffectNodes *);
#else
#line 460
            node = node->next;
#endif
#line 461
        } while (node != 0);
    }
}

void *SetN64_AllocateActorFromPool(ActorPoolFreeListView *container)
{
  void *actor;
  void *node;
  struct EffectPoolNode *next;
#if __SIZEOF_POINTER__ > 4
  if (GUEST_GET_WORD((container->freeHead))== 0)
#else
#line 470
  if ((container->freeHead) == 0)
#endif
#line 471
  {
#if __SIZEOF_POINTER__ > 4
    SetN64_RecycleEffectNode(container, GUEST_GET(container->activeTail, void *));
#else
#line 472
    SetN64_RecycleEffectNode(container, container->activeTail);
#endif
#line 473
  }
#if __SIZEOF_POINTER__ > 4
  node = GUEST_GET(container->freeHead, void *);
#else
#line 474
  node = container->freeHead;
#endif
#line 475
#if __SIZEOF_POINTER__ > 4
  next = GUEST_GET(container->next, struct EffectPoolNode *);
#else
#line 475
  next = container->next;
#endif
#line 476
  container->freeHead = ((VisibleEffectNodeLinks *)(node))->next;
  if (next != 0)
  {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(next->previous, node);
#else
#line 479
    next->previous = node;
#endif
#line 480
  }
#if __SIZEOF_POINTER__ > 4
  actor = GUEST_GET(container->next, void *);
#else
#line 481
  actor = container->next;
#endif
#line 482
#if __SIZEOF_POINTER__ > 4
  GUEST_SET_WORD(((VisibleEffectNodeLinks *)(node))->previous, 0);
#else
#line 482
  ((VisibleEffectNodeLinks *)(node))->previous = 0;
#endif
#line 483
#if __SIZEOF_POINTER__ > 4
  GUEST_SET(((VisibleEffectNodeLinks *)(node))->next, actor);
#else
#line 483
  ((VisibleEffectNodeLinks *)(node))->next = actor;
#endif
#line 484
#if __SIZEOF_POINTER__ > 4
  GUEST_SET(container->next, node);
#else
#line 484
  container->next = node;
#endif
#line 485
#if __SIZEOF_POINTER__ > 4
  if (GUEST_GET_WORD((container->activeTail))== 0)
#else
#line 485
  if ((container->activeTail) == 0)
#endif
#line 486
  {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(container->activeTail, node);
#else
#line 487
    container->activeTail = node;
#endif
#line 488
  }
  ((VisibleEffectNodeLinks *)(node))->flags |= 1;
  GameObject_ResetActorMotion(node);
  ((VisibleEffectNodeLinks *)(node))->clearedWord = 0;
  return node;
}

/* 800CA494.CPP */
/* ROM-grounded data: src/g_EngineSetn64RetainedWords1_Setn64.c */
const float g_EngineSetn64RetainedWords1[1] = {
    81.92f,
};

/* 800CA498.CPP */
/* ROM-grounded data: src/g_EngineSetn64RetainedWords2_Setn64.c */
const float g_EngineSetn64RetainedWords2[2] = {
    7.5f, 34.0f,
};
