#include "ENGINE/BITS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "ENGINE/INSTANCE/GOBJINST_INITIALIZEPLACEDACTOR.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "RENDER/GETPACKSECTION.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/OBJRECV5.H"
#include "ENGINE/INSTANCE/GOBJINST/GOBJINST_FINDNEARESTBONEBOUNDS.H"

/* Finds the hit box of an object nearest a point: with the object's bone matrices (0xB4, else 0xB8) and its
 * hit-box resource from Gobjinst_RequestAnimatedModelVariant, each box whose mask matches the object's mask 0x17C has the average
 * of its eight corners carried through its bone matrix, and the box whose center lies nearest the point is
 * copied out, taking weight 1 for a controlled actor unless the global option g_gameSettings.local is set. The
 * resource is released afterwards; returns whether a box was found. */








extern void **Gobjinst_RequestAnimatedModelVariant(char *, int);



extern void Graphu64_AddVec3(CVector3 *, CVector3 *, CVector3 *);

extern void Graphu64_ScaleVector(CVector3 *, CVector3 *, f32);

extern void Graphu64_ConvertMatrixToFloat(f32 *, char *);


extern void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);





extern void *Scene_GetActorDefinition(void *, s32);


extern void Gobjinst_InitializeActor(void *, int, int, s32, void *, s32, void *, f32,
                          CVector3, int, CVector3, CVector3);

/* One hit box entry of the model hit box table: the shield record, then the 4 byte actor mask. */
typedef struct BoneBoundsEntry {
    struct Shield shield;
    s32 mask;
} BoneBoundsEntry;
_Static_assert(sizeof(BoneBoundsEntry) == 0x70, "bone bounds entry record");

s32 Gobjinst_FindNearestBoneBounds(char *obj, CVector3 point, struct Shield *out) {
    CVector3 center;
    CVector3 diff;
    f32 matrix[16];
    void **resource;
    s32 count;
    struct ActorAnimationEventTable *table;
    BoneBoundsEntry *box;
    BoneBoundsEntry *best;
    char *bones;
    s32 i;
    s32 j;
    f32 dist;
    f32 bestDist;

    bones = ((char *)(((LevelActor *) (void *)obj)->animationMatrices));
#line 71
    if (bones == 0) {
        bones = ((char *)(((LevelActor *) (void *)obj)->alternateAnimationMatrices));
#line 73
        if (bones == 0) {
            return 0;
        }
    }
    resource = Gobjinst_RequestAnimatedModelVariant(obj, ((LevelActor *) (void *)obj)->team);
    if (resource == 0) {
        return 0;
    }
    table = Geometry_ModelHitboxes(Geometry_ModelBlockKey(*resource));
    if (table == 0) {
        Cache_UnlockResource(0, (struct CacheResourceNode *)resource);
        return 0;
    }
#line 82
    count = table->entryCount;
    bestDist = 3.4028235e38f;
    best = 0;
    for (i = 0; i < count; i++) {
        box = (BoneBoundsEntry *)(void *)((char *)table + (i * table->entrySize + 8));
        if (BITS_HAS(box->mask, ((LevelActor *) (void *)obj)->behavior.handle)) {
            center = box->shield.corners[0];
            for (j = 1; j < 8; j++) {
                Graphu64_AddVec3(&center, &center, &box->shield.corners[j]);
            }
            Graphu64_ScaleVector(&center, &center, 0.125f);
            Graphu64_ConvertMatrixToFloat(matrix, (char *)&((Matrix *)(void *)bones)[i]);
            Graphu64_TransformPoint(matrix, &center, &diff);
            Graphu64_SubtractVectors(&diff, &diff, &point);
            dist = diff.x * diff.x + diff.y * diff.y + diff.z * diff.z;
            if (dist < bestDist) {
                best = box;
                bestDist = dist;
            }
        }
    }
    if (best != 0) {
        *out = best->shield;
        if (((u32)((LevelActor *) (void *)obj)->flags & 0x300000U) && g_gameSettings.local == 0) {
            out->factor = 1.0f;
        }
    }
    Cache_UnlockResource(0, (struct CacheResourceNode *)resource);
    return best != 0;
}

void Gobjinst_DispatchActorTypeUpdate(char *actor)
{
    s32 type;
    s32 i;
    s32 count;
    s32 limit;
    char *object;
    struct ActorKindOperations *entry;

    type = ((struct ActorDefinitionFlagsView *)(((struct LevelActor *)(void *)(actor))->definition))->kind;
#line 123
    if ((u32)type < 15) {
        goto valid_type;
    }
zero_entry:
    entry = 0;
    goto selected;
special_entry:
    entry = &g_actorDefinitionTable;
    goto selected;
valid_type:
    if (type == 11) {
        count = g_gameSession.menu[0].count;
        i = 0;
        if (count > 0) {
            limit = count;
            object = ((char *)(g_gameSession.menu[0].m_Players));
            do {
                if (object == actor) {
                    goto zero_entry;
                }
                if ((char *)&((SharedPlayer *)(void *)object)->weapon == actor) {
                    goto special_entry;
                }
                i++;
                object += sizeof(SharedPlayer);
            } while (i < limit);
        }
    }
    entry = g_actorTypeOperations[type];

selected:
    if (entry != 0 && entry->start != 0) {
        entry->start((LevelActor *)(void *)actor, &((LevelActor *)(void *)actor)->behavior);
    }
    if (((u32)((struct LevelActor *)(void *)(actor))->flags & 0x08000000U) != 0) {
        (((struct LevelActor *)(void *)(actor))->behavior.busy)++;
    }
}

void Gobjinst_InitializePlacedActor(void *actorStorage, LevelPlacedActorRecord *placement, void *mode, s32 index) {
    (void)mode;
    (void)index;
    void *resource0;
    void *resource1;
    s32 amountRaw;
    f32 fzero;
    f32 amount;
    CVector3 zero;

    resource0 = Scene_GetActorDefinition(&g_world, placement->resource22);
    if (placement->resource20 == 0xFFFF) {
        resource1 = 0;
    } else {
        resource1 = Scene_GetModelSectionTwoRecord(&g_world, placement->resource20);
    }
    amountRaw = placement->amount24;
    fzero = 0.0f;
    amount = (f32)amountRaw * g_actorOffsetTransformConstants[1];
    zero.x = zero.y = zero.z = fzero;
    /* The console tests the actor's state bit here (Rumble_TestActorStateBit) and drops the answer. The test only reads,
       and it would read actor->flags before Gobjinst_InitializeActor writes that word, so it is left out. */
    Gobjinst_InitializeActor(actorStorage, placement->actorKind, placement->actorVariant, placement->actorId,
                  resource0, placement->ownerIndex == 0xFF ? -1 : placement->ownerIndex,
                  resource1, amount, *(CVector3 *)placement->vec4, placement->spawnFlags,
                  *(CVector3 *)placement->vec10, zero);
}

void Gobjinst_UpdateModelBounds(void *actorStorage, void *model) {
    LevelActor *actor = actorStorage;
    actor->behavior.callback11C(actor, &actor->behavior);
    Graphu64_TransformBoundingBox((f32 (*)[4])actor->transform, ((ModelBoundingBox *)(model)), (ModelBoundingBox *)&actor->bounds);
}
