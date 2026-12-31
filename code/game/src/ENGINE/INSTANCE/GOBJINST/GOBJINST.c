#include "ENGINE/BITS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/WORLD.H"
#include "COMMON/LONE/PARTICLE_COLLISION_PROBE_RESULT.H"
#include "COMMON/GROUP.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PARTICLE_LIGHTING.H"
#include "COMMON/ACCESS_S8_10F.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "COMMON/LISTHEADER.H"
#include "CAMERA/COLLISION_SWEEP_VIEWS.H"
#include "TYPES.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/GETPACKSECTION.H"
#include "LISTS/LISTS.H"
#include "COMMON/LEVEL_INPUT.H"
#include "ENGINE/INSTANCE/GOBJINST_INITIALIZEPLACEDACTOR.H"
#include "COMMON/GAME_SESSION.H"
#include "ENGINE/INSTANCE/GOBJINST/GOBJINST.H"

/* Returns the collisions an object would meet moving to a position, without committing the move: picks the collision set for the object
 * (g_portalAlternateCollisionQuery for flagged players; otherwise by Insthdr_IsInactiveOrCollisionOption4 and then Insthdr_GetModelCollisionFlag8 or Insthdr_GetModelCollisionFlag1 among
 * g_portalDefaultCollisionQuery, g_portalNoModelFlagCollisionQuery, g_portalModeCollisionQuery and g_portalAlternateCollisionQuery), reports it through the optional out pointer, runs
 * the collision mover Collision_ProbeGround_de and restores the object's 0x50-byte header. Adapted from
 * Gobjinst_HasClearPathToActor. */









extern s32 Insthdr_GetModelCollisionFlag1(ActorInstanceHeader *);

extern s32 Insthdr_IsInactiveOrCollisionOption4(ActorInstanceHeader *);

extern s32 Insthdr_GetModelCollisionFlag8(ActorInstanceHeader *);


extern f32 Gobjinst_GetActorHeight(ActorInstanceHeader *);


extern int InstHdr_GetActorMotionIndex(void *record);

/* Spawns and initializes an actor with model, transforms, collision body, effects and default bounds. */












extern void Gobjinst_DrawTeamMaskedModel(struct LevelActor *levelActor,
                                         struct Dest *behavior,
                                         struct ActorRenderSettings *settings);

struct Shared_World;
extern s32 Scene_FindModelIdIndex(struct Shared_World *, s32);

extern void GameObject_ResetActorMotion(char *);

extern CQuatern Insthdr_BuildActorGroundRotation(char *);

extern void Gastate_ResetAnimationReference(char *);

extern void Gobjinst_QueueAnimation(char *, s32);

extern void Graphu64_IdentityMatrix(char *);

extern void Actor_InitSpawnedActor(LevelActor *, struct Dest *, const struct ActorKindOperations *);

extern void Playerai_InitializeRouteCursor(struct RouteCursorState *, s32, CVector3 *);

extern void Gobjinst_LoadModel(char *, void *, s32, s32);
extern void Gobjinst_PrefetchModel(void *, s32, s32, void **, s32 *);


static inline struct ActorKindOperations *body_setup(char *obj) {
    u32 kind;
    s32 i;
    char *player;

    kind = (u32)((struct ActorDefinitionFlagsView *)(((LevelActor *)(void *)obj)->definition))->kind;
#line 96
    if (kind >= 15) {
        return 0;
    }
    if (kind == 11) {
        const s32 count = g_gameSession.menu[0].count;
        for (i = 0; i < count; i++) {
            player = ((char *)(g_gameSession.menu[0].m_Players)) + (size_t)i * sizeof(SharedPlayer);
            if (player == obj) {
                return 0;
            }
            if ((char *)&((SharedPlayer *)(void *)player)->weapon == obj) {
                return &g_actorDefinitionTable;
            }
        }
    }
    return g_actorTypeOperations[kind];
}

extern s32 g_lookupAIAnimTypeAnimObjectInfoText[];



extern s32 Defs_FindSortedValue(void *entries, s32 entryCount, s32 value);

extern void Lists_ClearWeightedTable(WeightedTable *);


s32 Gobjinst_ProbeActorMovement(ActorInstanceHeader *actorState, CVector3 position, char **out) {

    ActorInstanceHeader saved;
    char *set;
    s32 grounded;
    s32 collisions;
    LevelActor *actor = (LevelActor *)(void *)actorState;

    if (actor->kind == 1 && ((u32)actor->flags & 0x300000U) != 0) {
        set = (char *)&g_portalAlternateCollisionQuery;
    } else {
        grounded = Insthdr_GetModelCollisionFlag1(actorState);
        if (Insthdr_IsInactiveOrCollisionOption4(actorState) == 0) {
            set = (char *)&g_portalAlternateCollisionQuery;
            if (grounded != 0) {
                set = (char *)&g_portalModeCollisionQuery;
            }
        } else if (Insthdr_GetModelCollisionFlag8(actorState) == 0) {
            set = (char *)&g_portalNoModelFlagCollisionQuery;
        } else {
            set = (char *)&g_portalDefaultCollisionQuery;
        }
    }
    if (out != 0) {
        *out = set;
    }
    saved = *actorState;
    collisions = Unicol_MoveActorWithCollision((LevelActor *)(void *)actorState, position, (u32 *)(void *)set, g_frameElapsedTime);
    *actorState = saved;
    return collisions;
}

s32 Gobjinst_HasClearPathToActor(ActorInstanceHeader *from, ActorInstanceHeader *to) {

    ActorInstanceHeader savedFrom;
    CVector3 desired;
    f32 scale;
    s32 collisions;

    savedFrom = *from;
    scale = g_actorVisibilityProbeHeightScale;
    ((LevelActor *)(void *)from)->position0.y += Gobjinst_GetActorHeight(from) * scale;
    desired = ((LevelActor *)(void *)to)->position0;
    desired.y += Gobjinst_GetActorHeight(to) * scale;
    collisions = Unicol_MoveActorWithCollision((LevelActor *)(void *)from, desired, (u32 *)&g_particleCollisionProbeResult, g_frameElapsedTime);
    *from = savedFrom;

    return collisions == 0;
}

s32 Gobjinst_HasClearInstancePath(ActorInstanceHeader *actorState, CVector3 position, UnicolMotionSettings *collisionSettings) {
    ActorInstanceHeader saved;
    UnicolMotionSettings collision_info;
    s32 collisions;

    saved = *actorState;
    collision_info = *collisionSettings;
    collision_info.ground_behavior = 0;
    collision_info.instance_behavior = 1;
    Unicol_MoveActorWithCollision((LevelActor *)(void *)actorState, position, (u32 *)&collision_info, g_frameElapsedTime);
    *actorState = saved;

    collisions = g_currentActorInstance.actor || g_currentActorInstance.materialHit;
    return !collisions;
}

/** Thin wrapper around InstHdr_GetActorMotionIndex, discarding its result. */
void Gobjinst_ReadActorMotionIndex(void *record) {
    InstHdr_GetActorMotionIndex(record);
}

void Gobjinst_InitializeActor(char *obj, s32 model, s32 kind, s32 unused, void *info, s32 effect, void *owner, f32 heading,
                   CVector3 pos, s32 flags, CVector3 extent, CVector3 offset) {
    (void)unused;
    s32 lean;
    s32 delay;
    Shared_World *world;

    BITS_CLEAR(((LevelActor *)(void *)obj)->flags, 0x40000U);
    if (model == -1) {
        model = Scene_FindModelIdIndex(&g_world, kind);
        if (model == -1) {
            return;
        }
    }
    GameObject_ResetActorMotion(obj);
    *(u8 *)obj = 1;
    ((LevelActor *)(void *)obj)->modelIndex = (s16)model;
    ((((LevelActor *)(void *)obj)->definition) = (info));
#line 210
    ((LevelActor *)(void *)obj)->model = owner;
    ((LevelActor *)(void *)obj)->yaw = heading;
    ((LevelActor *)(void *)obj)->position0 = pos;
    ((LevelActor *)(void *)obj)->flags = flags;
    ((LevelActor *)(void *)obj)->scale = extent;
    ((LevelActor *)(void *)obj)->position1 = offset;
    ((LevelActor *)(void *)obj)->type = (u16)kind;
    ((LevelActor *)(void *)obj)->rotation = Insthdr_BuildActorGroundRotation(obj);
    ((LevelActor *)(void *)obj)->eyeHeight = 0;
    ((LevelActor *)(void *)obj)->stateE6 = 0;
    ((LevelActor *)(void *)obj)->stateE7 = 0;
    ((LevelActor *)(void *)obj)->state139 = 0;
    ((LevelActor *)(void *)obj)->state138 = 0;
    ((LevelActor *)(void *)obj)->renderFlags = 0x17800074;
    Gastate_ResetAnimationReference((char *)&((LevelActor *)(void *)obj)->currentTrack.time);
    Gastate_ResetAnimationReference((char *)&((LevelActor *)(void *)obj)->previousTrack.time);
    Gobjinst_QueueAnimation(obj, 0);
    ((LevelActor *)(void *)obj)->flags = (__typeof__(((LevelActor *)(void *)obj)->flags))(((u32)((LevelActor *)(void *)obj)->flags & ~0x400U) | 0x2100U);
    Graphu64_IdentityMatrix((char *)&((LevelActor *)(void *)obj)->transform);
    ((((LevelActor *)(void *)obj)->animationMatrices) = (void *)(0));
#line 230
    ((LevelActor *)(void *)obj)->alternateAnimationMatrices = 0;
    ((((LevelActor *)(void *)obj)->shadow) = (void *)(0));
#line 232
    ((LevelActor *)(void *)obj)->state13B = 0;
    BITS_SET(((LevelActor *)(void *)obj)->flags, 0x10000U);
    BITS_SET(((LevelActor *)(void *)obj)->flags, 0x20000U);
    if (((struct ActorDefinitionFlagsView *)(((LevelActor *)(void *)obj)->definition))->kind == 0 || ((u32)((LevelActor *)(void *)obj)->flags & 1U)) {
#line 236
        BITS_CLEAR(((LevelActor *)(void *)obj)->flags, 0x20000U);
    }
    lean = 0;
    delay = 0;

    Actor_InitSpawnedActor((LevelActor *)(void *)obj, &((LevelActor *)(void *)obj)->behavior, body_setup(obj));
    if (((LevelActor *)(void *)obj)->behavior.entry != 0) {
        lean = -((LevelActor *)(void *)obj)->behavior.state_result;
    }
    ((((LevelActor *)(void *)obj)->behavior.animation) = (void *)(0));
#line 247
    if (effect != -1) {
        Playerai_InitializeRouteCursor(&((LevelActor *)(void *)obj)->behavior.routeCursor, effect, &((LevelActor *)(void *)obj)->position0);
    }
    world = &g_world;
    Gobjinst_LoadModel(obj, world->indexedDirectory, world->indexedBank, lean);
#line 252
    if (delay != 0) {
        ((LevelActor *)(void *)obj)->currentTrack.time = (f32)delay;
        BITS_CLEAR(((LevelActor *)(void *)obj)->flags, 0x400U);
    }
    ((LevelActor *)(void *)obj)->lightSerial = (s32)((u32)Statinst_AdvanceResourceKey() << 10U);
    ((LevelActor *)(void *)obj)->litModel = 0;
    if ((u32)((LevelActor *)(void *)obj)->flags & 8U) {
        ((((LevelActor *)(void *)obj)->behavior.draw) = (Gobjinst_DrawTeamMaskedModel));
#line 259
        ((LevelActor *)(void *)obj)->lighting[0] = g_defaultParticleLighting;
        ((LevelActor *)(void *)obj)->lighting[1] = g_defaultParticleLighting;
    }
}

/* Asks for the model resources that Gobjinst_InitializePlacedActor with this placement will ask for, and changes nothing. The
   model is chosen as Gobjinst_InitializeActor chooses it. The handles it gets are kept in pins for the caller to unlock. */
void Gobjinst_PrefetchPlacedActor(LevelPlacedActorRecord *placement, void **pins, s32 *pinCount) {
    s32 model = placement->actorKind;
    Shared_World *world = &g_world;

    if (model == -1) {
        model = Scene_FindModelIdIndex(world, placement->actorVariant);
        if (model == -1) {
            return;
        }
    }
    Gobjinst_PrefetchModel(world->indexedDirectory, world->indexedBank, model, pins, pinCount);
}

s32 Gobjinst_ChooseAnimationVariant(LevelActor *owner, s32 animationKind, s32 excludedEntry) {
    WeightedTable table;
    void **resource;
    s32 *entries;
    void *data;
    s32 count;
    s32 total;
    s32 original;

    if (!((u32)owner->flags & 0x40000U)) {
        goto fail;
    }
    resource = (void **)Cache_RequestResource(0, (u32)owner->resource,
                             (u32)owner->resource, (u32)owner->resourceFlags,
                             0, 0, 0, (const char *)g_lookupAIAnimTypeAnimObjectInfoText, 1);
    if (resource == 0) {
        goto fail;
    }
    data = GetPackSection(((void *)(*(void **)resource)), 1);
#line 281
    entries = (__typeof__(entries))(void *)((char *)data + offsetof(struct MenuTextOwnerView, flags));
    total = ((s32 *)data)[1];
    count = Defs_FindSortedValue(entries, owner->stateE6, animationKind);
    if (count != -1) {
        original = count;
        while (count > 0) {
            if (entries[count - 1] != animationKind) {
                break;
            }
            count--;
        }

        Lists_ClearWeightedTable(&table);
        if (excludedEntry == -1) {
            while (count < total && entries[count] == animationKind) {
                Lists_AppendWeightedEntry(&table, (s16)count++, 10);
            }
        } else {
            while (count < total && entries[count] == animationKind) {
                if (excludedEntry != count) {
                    Lists_AppendWeightedEntry(&table, (s16)count, 10);
                }
                count++;
            }
        }
        if (table.count == 0) {
            Lists_AppendWeightedEntry(&table, (s16)original, 10);
        }
        count = Lists_ChooseWeightedTableEntry(&table);
    }
    Cache_UnlockResource(0, (struct CacheResourceNode *)resource);
    return count;

fail:
    return -1;
}
