#include "COMMON/RUNTIME_GLOBALS.H"
#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/LONE/PARTICLE_PITCH_MATRIX_SCRATCH.H"

extern void Graphu64_IdentityMatrix(void *matrix);
extern void List_InitializeIntrusive(void *list, s32 nextOffset, s32 prevOffset);
extern void List_AppendIntrusive(void *list, void *node);
extern void Playerai_InitializeCompactAnimationState(void *definition);
extern void BuildPitchMatrix(void *matrix, f32 angle);
extern s32 g_particleActorDefinition;

#include <stddef.h>
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/SCENE_RESOURCE_STATE.H"

_Static_assert(offsetof(Shared_Particle, inst.kind) == offsetof(LevelActor, kind), "particle inst.kind matches LevelActor");
_Static_assert(offsetof(Shared_Particle, inst.type) == offsetof(LevelActor, modelIndex), "particle inst.type matches LevelActor");
_Static_assert(offsetof(Shared_Particle, inst.pos) == offsetof(LevelActor, position0), "particle inst.pos matches LevelActor");
_Static_assert(offsetof(Shared_Particle, inst.region) == offsetof(LevelActor, model), "particle inst.region matches LevelActor");
_Static_assert(offsetof(Shared_Particle, inst.definition) == offsetof(LevelActor, definition), "particle inst.definition matches LevelActor");
_Static_assert(offsetof(Shared_Particle, inst.velocity) == offsetof(LevelActor, position1), "particle inst.velocity matches LevelActor");
_Static_assert(offsetof(Shared_Particle, inst.instanceFlags) == offsetof(LevelActor, motionState), "particle inst.instanceFlags matches LevelActor");
_Static_assert(offsetof(Shared_Particle, inst.floorHeight) == offsetof(LevelActor, floorHeight), "particle inst.floorHeight matches LevelActor");
_Static_assert(offsetof(Shared_Particle, inst.floorDirection) == offsetof(LevelActor, floorDirection), "particle inst.floorDirection matches LevelActor");

typedef struct PoolVertex {
    s16 x;
    s16 y;
    s16 z;
    s16 flag;
    s16 s;
    s16 t;
    u8 color[4];
} PoolVertex;




/* Sets up a batch of count 0x40-byte entries starting at entries: remembers the block and half its count, runs
 * Graphu64_IdentityMatrix on every entry, then hands the batch to Map_ResetFramePool. */
void Batch_InitEntryBatch(EntryBlock *batch, s32 *entries, s32 count) {
    s32 i;

    ((batch->entries) = (entries));
    batch->half = count / 2;
    for (i = 0; i < count; i++) {
        Graphu64_IdentityMatrix(&entries[i * 16]);
    }
    Map_ResetFramePool(batch);
}

/* Initialises a pool of 128 slots of 0x1F8 bytes: every slot gets kind 2, the shared definition g_particleActorDefinition and
 * cleared words; the free list takes all slots, then the live list and the three group lists are emptied. Sets
 * the unit quad g_particleSpriteVertices (corner signs and texture corners per vertex, white), builds the matrix g_particlePitchMatrixScratch
 * for a quarter turn and records the owner word. */
void Batch_InitSlotPool(SlotPool *pool, void *resource) {
    s32 i;
    s32 corner;

    for (i = 0; i < 128; i++) {
        pool->effects[i].inst.definition = &g_particleActorDefinition;
        pool->effects[i].inst.kind = 2;
        pool->effects[i].flags = 0;
        pool->effects[i].initialMotion = 0.0f;
        pool->effects[i].list = NULL;
    }
    List_InitializeIntrusive(&pool->free, offsetof(Shared_Particle, last), offsetof(Shared_Particle, next));
    for (i = 0; i < 128; i++) {
        List_AppendIntrusive(&pool->free, &pool->effects[i]);
    }
    List_InitializeIntrusive(&pool->groups, offsetof(Shared_Particle, drawLast), offsetof(Shared_Particle, groupNext));
    for (i = 0; i < 3; i++) {
        List_InitializeIntrusive(&pool->lists[i], offsetof(Shared_Particle, last), offsetof(Shared_Particle, next));
    }
    Playerai_InitializeCompactAnimationState(&g_particleActorDefinition);
    for (corner = 0; corner < 4; corner++) {
        PoolVertex *v = &g_particleSpriteVertices[corner];
        switch (corner) {
        case 0:
            v->x = -1;
            v->y = 1;
            v->s = -0x8000;
            v->t = -0x8000;
            break;
        case 1:
            v->x = 1;
            v->y = 1;
            v->s = 0;
            v->t = -0x8000;
            break;
        case 2:
            v->x = 1;
            v->y = -1;
            v->s = 0;
            v->t = 0;
            break;
        case 3:
            v->x = -1;
            v->y = -1;
            v->s = -0x8000;
            v->t = 0;
            break;
        }
        v->z = 0;
        v->flag = 0;
        v->color[0] = 0xFF;
        v->color[1] = 0xFF;
        v->color[2] = 0xFF;
        v->color[3] = 0xFF;
    }
    BuildPitchMatrix(g_particlePitchMatrixScratch, 1.5707964f);
    pool->resource = resource;
    pool->last = NULL;
}

#if defined(VERSION_DE)
unsigned int g_batchLinkGapWords[3] = {
    0x14A20003, 0x00000000, 0x08112DD8,
};
#endif
#if defined(VERSION_US)
unsigned int g_batchConstantWords[3] = {
    0x616D6552, 0x00000400, 0x00000800,
};
#endif
#if defined(VERSION_EU)
unsigned int g_batchConstantWordsBlock1[3] = {
    0x14400048, 0x00000000, 0x93B10127,
};
#endif
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
unsigned int g_batchLinkGapWordsBlock1[3] = {
    0x3C010002, 0x01010821, 0x8C30B40C,
};
#endif
#if defined(__has_include)
#endif
/* end of guest layout checks */
