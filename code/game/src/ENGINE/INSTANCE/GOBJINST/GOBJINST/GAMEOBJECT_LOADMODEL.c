#include "ENGINE/BITS.H"
#include "COMMON/OBJB.H"
#line 1
#include "COMMON/CCOLLISIONINFO2_T.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ACCESS_S8_10F.H"
#include "TYPES.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "RENDER/GETPACKSECTION.H"
#include "COMMON/OBJECT_INSTANCE_TRANSFORM_AND_RENDER_VIEWS.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/APPROACHLOCATION.H"
#include "COMMON/PPDECOM_UNPACKRESOURCE.H"
#include "COMMON/WORLD.H"
#include "COMMON/OBJRECAT4V7.H"
#include "stddef.h"
#include "ENGINE/INSTANCE/GAMEOBJECT_LOADMODEL.H"
#include "GAME/BUILDDIRECTIONMATRIX.H"
#include "COMMON/ACTOR_CALLS.H"

/* GOBJINST_2.CPP */
extern s32 GetDirectoryEntry(s32 *directory, s32 bankOffset, s32 level);
extern s32 LocatePackSection(void *, s32, s32, s32 *);
extern void Gastate_ResetAnimationReference(void *);
extern s32 Gobjinst_ChooseAnimationVariant(void *, s32, s32);
extern void Gobjinst_UpdateActorGroundRotation(LevelActor *actor, f32 frameStep);

void Gobjinst_LoadModel(void *actorStorage, s32 *modelDirectory, s32 directoryBank, s32 extra) {
    s32 *animationMetadata;
    void **resource1;
    void **resource2;
    s32 *entry;
    void *modelBounds;
    void *node;
    s32 key;
    void **found;

    ((LevelActor *)actorStorage)->resourceHandle = -1;
    ((LevelActor *)actorStorage)->resourceState = 0;
    ((LevelActor *)actorStorage)->resourceWindow = 0;
    BITS_CLEAR(((LevelActor *)actorStorage)->flags, 0x40000U);
    key = GetDirectoryEntry(modelDirectory, directoryBank, (u16)((LevelActor *)actorStorage)->modelIndex);
    resource1 = (void **)Cache_RequestResource(0, (u32)key, (u32)key, 24, 0, 0, 0, g_gameObjectAnimIndexText, 1);
    if (resource1 != 0) {
        entry = ((s32 *)(*(void **)resource1));
#line 48
        ((LevelActor *)actorStorage)->animationKey = GetDirectoryEntry(entry, key, 1);
        found = Cache_RequestWordCountedResource(0, (void **)&animationMetadata, ((LevelActor *)actorStorage)->animationKey, &s_animModelsIndexText, 1);
#line 49
        if (found != 0) {
            ((LevelActor *)actorStorage)->stateE7 = (u8)*animationMetadata;
            ((LevelActor *)actorStorage)->resourceAlignment = (__typeof__(((LevelActor *)actorStorage)->resourceAlignment))((u32)((*animationMetadata * 4) + 15) & ~7U);
            Cache_UnlockResource(0, (struct CacheResourceNode *)found);
        }
        ((LevelActor *)actorStorage)->resource = LocatePackSection(entry, key, 0, &((LevelActor *)actorStorage)->resourceFlags);
#line 55
        ((LevelActor *)actorStorage)->resourceKey = GetDirectoryEntry(entry, key, 2);
        resource2 = (void **)Cache_RequestResource(0, (u32)((LevelActor *)actorStorage)->resource,
                                 (u32)((LevelActor *)actorStorage)->resource, (u32)((LevelActor *)actorStorage)->resourceFlags,
                                 0, 0, 0, &g_gameObjectResetAnimInfoText, 1);
        if (resource2 != 0) {
            node = ((void *)(*(void **)resource2));
#line 62
            modelBounds = GetPackSection(node, 0);
            ((LevelActor *)actorStorage)->behavior.callback11C(actorStorage, &((LevelActor *)actorStorage)->behavior);
#line 63
            Graphu64_TransformBoundingBox((f32 (*)[4])(void *)&((LevelActor *)actorStorage)->transform, modelBounds, (ModelBoundingBox *)&((LevelActor *)actorStorage)->bounds);
#line 64
            Gastate_ResetAnimationReference(&((LevelActor *)actorStorage)->currentTrack.time);
            Gastate_ResetAnimationReference((char *)&((LevelActor *)actorStorage)->previousTrack.time);
            ((LevelActor *)actorStorage)->stateE6 = (u8)((ResourceManagerState *)GetPackSection(node, 1))->count;
            BITS_SET(((LevelActor *)actorStorage)->flags, 0x40000U);
            if (extra > 0) {
                extra = Gobjinst_ChooseAnimationVariant(actorStorage, extra, -1);
            } else {
                extra = -extra;
            }
            if (extra == -1) {
                extra = 0;
            }
            ((LevelActor *)actorStorage)->currentTrack.next = (s16)extra;
            ((LevelActor *)actorStorage)->currentTrack.blending = 0;
            if (((LevelActor *)actorStorage)->currentTrack.current != extra) {
                ((LevelActor *)actorStorage)->currentTrack.active = 1;
            }
            ((LevelActor *)actorStorage)->behavior.old_state = -1;
            ((LevelActor *)actorStorage)->behavior.state_result = (s8)extra;
            Cache_UnlockResource(0, (struct CacheResourceNode *)resource2);
        }
        Cache_UnlockResource(0, (struct CacheResourceNode *)resource1);
    }
}

/* Asks for the resources Gobjinst_LoadModel asks for, the same keys in the same order, and changes no actor. Each handle it gets
   is kept in pins, which the caller unlocks. A step that can be run again has a request that would wait issued without waiting
   and noted as a miss, so the resources not yet resident are read while the step is parked. */
void Gobjinst_PrefetchModel(void *modelDirectory, s32 directoryBank, s32 modelIndex, void **pins, s32 *pinCount) {
    s32 *animationMetadata;
    void **resource1;
    void **resource2;
    s32 *entry;
    s32 key;
    void **found;
    s32 animationKey;
    s32 resource;
    s32 resourceFlags;

    key = GetDirectoryEntry(modelDirectory, directoryBank, (u16)modelIndex);
    resource1 = (void **)Cache_RequestResource(0, (u32)key, (u32)key, 24, 0, 0, 0, g_gameObjectAnimIndexText, 1);
    if (resource1 == 0) {
        return;
    }
    pins[(*pinCount)++] = (void *)resource1;
    entry = ((s32 *)(*(void **)resource1));
    animationKey = GetDirectoryEntry(entry, key, 1);
    found = Cache_RequestWordCountedResource(0, (void **)&animationMetadata, animationKey, &s_animModelsIndexText, 1);
    if (found != 0) {
        pins[(*pinCount)++] = (void *)found;
    }
    resource = LocatePackSection(entry, key, 0, &resourceFlags);
    resource2 = (void **)Cache_RequestResource(0, (u32)resource, (u32)resource, (u32)resourceFlags, 0, 0, 0, &g_gameObjectResetAnimInfoText, 1);
    if (resource2 != 0) {
        pins[(*pinCount)++] = (void *)resource2;
    }
}

/* GOBJINST_3.CPP */
/* Update or blend object rotation when the movement state permits it. */
CQuatern Insthdr_BuildActorGroundRotation(void *);

 /* extern */
s32 InstHdr_UsesGroundRotation(void *);

 /* extern */
s32 InstHdr_GetActorMotionState(void *);

 /* extern */
void Graphu64_InterpolateQuaternionWithLinearFallback(void *, f32, void *, f32 *);

 /* extern */

 /* extern */
extern f32 g_actorGroundRotationBlendRates[];
extern f32 g_actorRotationBlendAndResourceTuning[];

extern CCollisionInfo2_t g_defaultActorCollisionInfo;


extern s32 Unicol_MoveActorWithCollision(void *actor, CVector3 pos, CCollisionInfo2_t *motionSettings, f32 frameStep);

extern void Link_DispatchObjectLinks(void *objectId, s32 triggerFlags, void *actor);

extern void Link_DispatchActorLinks(void *actor, s32 triggerFlags, void *eventContext);

void Gobjinst_UpdateActorRootDisplacement(LevelActor *actor, f32 frameStep) {
    CVector3 before, after;
    u32 flags, mode;
    void **resource;
    void *box;
    flags = (u32)actor->flags;
    if (!((u32)flags & 0x40000U)) return;
    if (g_world.mode == 4 && !((u32)flags & 0x2000U)) return;
    mode = (__typeof__(mode))((u32)flags & 0x300000U);
    before = actor->position0;
    Gobjinst_AdvanceActorRootMotion(actor, frameStep);
    after = actor->position0;
    actor->position0 = before;
    if (mode == 0 && *((s32 *)(actor->definition)) != 0) {
        Graphu64_SubtractVectors(&after, &after, &before);
        Graphu64_AddVec3(&after, &after, &actor->behavior.previousPosition);
        Gobjinst_MoveActorWithContactCallback((void *)actor, &after, frameStep);
        if (*((s32 *)(actor->definition)) == 1) {
            Scene_UpdateMovementTriggers(&g_world, actor, &before, &actor->position0);
        }
    }
    Gobjinst_UpdateActorGroundRotation(actor, frameStep);
    resource = (void **)Cache_RequestResource(0, (u32)actor->resource, (u32)actor->resource, (u32)actor->resourceFlags, 0, 0, 0, (const char *)s_actorModelAllocationTag, 1);
    if (resource != 0) {
        box = GetPackSection(((void *)(*(void **)resource)), 0);
        actor->behavior.callback11C(actor, &actor->behavior);
        Graphu64_TransformBoundingBox((f32 (*)[4])actor->transform, box, (ModelBoundingBox *)&actor->bounds);
        Cache_UnlockResource(0, (void *)resource);
    }
}

void Gobjinst_UpdateActorGroundRotation(LevelActor *actor, f32 frameStep) {
    CQuatern vec;
    f32 rotationBlend;
    f32 rotationBlendRate;
    s32 resetRotationFlag;
    s32 rotationState;
    s32 actorFlags;
    s32 flags;
    void *rotation;
    void *rotationDestination;
    actorFlags = actor->flags;
    flags = (__typeof__(flags))((u32)actorFlags & 0x300000U);
    if (BITS_HAS(actorFlags, 1U)) {
        return;
    }
    rotationState = InstHdr_GetActorMotionState(actor);
    if (((void *)(actor->model)) == NULL) {
        return;
    }
    vec = Insthdr_BuildActorGroundRotation(actor);
    resetRotationFlag = (s32)BITS_OF(((Node75 *)(actor->model))->flags, 1U);
    if (InstHdr_UsesGroundRotation(actor) == 0) {
        return;
    }
    if (resetRotationFlag != 0) {
        vec.x = vec.y = vec.z = 0.0f;
        vec.w = g_actorGroundRotationUnitW;
    }
    if (flags) {
        rotationDestination = &actor->rotation;
        const bool moves = !((u32)actor->flags & 0x1000U) && rotationState != 0;
        if (moves || resetRotationFlag != 0) {
            Graphu64_ApproachQuaternion(rotationDestination, &vec, frameStep);
        }
    } else {
        if ((rotationState != 0) && !((u32)actor->flags & 0x1000U)) {
            rotationBlend = frameStep; rotationBlendRate = g_actorGroundRotationBlendRates[0];
        } else {
            rotationBlend = frameStep; rotationBlendRate = g_actorGroundRotationBlendRates[1];
        }
        rotationBlend = rotationBlend * rotationBlendRate;
        rotation = &actor->rotation;
        if (rotationBlend > g_actorRotationBlendAndResourceTuning[0]) {
            rotationBlend = g_actorRotationBlendAndResourceTuning[0];
        }
        Graphu64_InterpolateQuaternionWithLinearFallback(rotation, rotationBlend, rotation, &vec.x);
    }
}

/* Tells what the actor touched, and runs the links of what it walked from and onto. */
static void dispatch_contact_links(char *actor, void *previous, s32 collided) {
    LevelActor *view = (LevelActor *)(void *)actor;
    const u16 *before = previous;
    const u16 *current = view->model;
    const s32 *definition = view->definition;
    const bool fighter = definition && *definition == 1;

    if (before && current && fighter) {
        if (*before != *current) {
            Link_DispatchObjectLinks(previous, 128, actor);
            Link_DispatchObjectLinks(((void *)(view->model)), 64, actor);
        }
    }
    const bool struck = collided && !((u32)view->flags & 0x300000U) && fighter;
    if (struck && ((uintptr_t)(g_currentActorInstance.actor)) && *((u8 *)(g_currentActorInstance.actor)) == 1) {
        Link_DispatchActorLinks(((void *)(g_currentActorInstance.actor)), 32, actor);
    }
}

/* Moves an actor with the collision response of its state and reports the contact. A state whose row names no response
   moves with the default one, as on the cartridge. */
void Gobjinst_MoveActorWithContactCallback(char *actor, CVector3 *destination, f32 frameStep) {
    LevelActor *view = (LevelActor *)(void *)actor;

    if (!((u32)view->flags & 0x10000U) || view->behavior.entry == 0) {
        view->position0 = *destination;
        return;
    }
    const StateEntry *state = view->behavior.entry;
    void *previous = view->model;
    CCollisionInfo2_t *collision = state->collision;
    if (collision == 0) {
        collision = &g_defaultActorCollisionInfo;
    }
    const f32 saved = collision->GravityAcceleration;
    if ((u32)(view->behavior.result - 11020) < 8) {
        collision->GravityAcceleration = 0.0f;
    }
    const s32 collided = Unicol_MoveActorWithCollision(actor, *destination, collision, frameStep);
    if (previous != view->model) view->behavior.previousModel = previous;
    collision->GravityAcceleration = saved;
    dispatch_contact_links(actor, previous, collided);
    if (view->behavior.updateStatus != 0) {
        view->behavior.updateStatus(view, &view->behavior, collision);
    }
}
