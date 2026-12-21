#include "COMMON/OBJB.H"
#include "PORT/STORAGE_VIEW.H"
#line 1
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

/* GOBJINST_2.CPP */
extern s32 GetDirectoryEntry(s32 *directory, s32 bankOffset, s32 level);
extern s32 LocatePackSection(void *, s32, s32, s32 *);
extern void Gastate_ResetAnimationReference(void *);
extern s32 Gobjinst_ChooseAnimationVariant(void *, s32, s32);
extern void Gobjinst_UpdateActorGroundRotation(ActorModelLoadState *actor);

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
    ((LevelActor *)actorStorage)->flags &= 0xFFFBFFFF;
    key = GetDirectoryEntry(modelDirectory, directoryBank, (u16)((LevelActor *)actorStorage)->modelIndex);
    resource1 = Cache_RequestResource(0, key, key, 24, 0, 0, 0, &g_gameObjectAnimIndexText, 1);
    if (resource1 != 0) {
        entry = ((s32 *)(*(void **)resource1));
#line 48
        ((LevelActor *)actorStorage)->animationKey = GetDirectoryEntry(entry, key, 1);
        found = Cache_RequestWordCountedResource(0, &animationMetadata, ((LevelActor *)actorStorage)->animationKey, &s_animModelsIndexText, 1);
#line 49
        if (found != 0) {
            ((LevelActor *)actorStorage)->stateE7 = (u8)*animationMetadata;
            ((LevelActor *)actorStorage)->resourceAlignment = ((*animationMetadata * 4) + 15) & ~7;
            Cache_UnlockResource(0, found);
        }
        ((LevelActor *)actorStorage)->resource = LocatePackSection(entry, key, 0, &((LevelActor *)actorStorage)->resourceFlags);
#line 55
        ((LevelActor *)actorStorage)->resourceKey = GetDirectoryEntry(entry, key, 2);
        resource2 = Cache_RequestResource(0, ((LevelActor *)actorStorage)->resource,
                                 ((LevelActor *)actorStorage)->resource, ((LevelActor *)actorStorage)->resourceFlags,
                                 0, 0, 0, &g_gameObjectResetAnimInfoText, 1);
        if (resource2 != 0) {
            node = ((void *)(*(void **)resource2));
#line 62
            modelBounds = GetPackSection(node, 0);
            ((void (*)(void *, void *))(((LevelActor *)actorStorage)->controllerUpdate))(actorStorage, &((LevelActor *)actorStorage)->behaviorFlags);
#line 63
            Graphu64_TransformBoundingBox(&((LevelActor *)actorStorage)->transform, modelBounds, &((LevelActor *)actorStorage)->bounds);
#line 64
            Gastate_ResetAnimationReference(&((LevelActor *)actorStorage)->animationTime);
            Gastate_ResetAnimationReference((char *)&((LevelActor *)actorStorage)->animationReference);
            ((LevelActor *)actorStorage)->stateE6 = (u8)((ResourceManagerState *)GetPackSection(node, 1))->count;
            ((LevelActor *)actorStorage)->flags |= 0x40000;
            if (extra > 0) {
                extra = Gobjinst_ChooseAnimationVariant(actorStorage, extra, -1);
            } else {
                extra = -extra;
            }
            if (extra == -1) {
                extra = 0;
            }
            ((LevelActor *)actorStorage)->nextAnimation = extra;
            ((LevelActor *)actorStorage)->animationPending = 0;
            if (((LevelActor *)actorStorage)->animation != extra) {
                ((LevelActor *)actorStorage)->animationChanged = 1;
            }
            ((LevelActor *)actorStorage)->animationState = -1;
            ((LevelActor *)actorStorage)->lean = extra;
            Cache_UnlockResource(0, resource2);
        }
        Cache_UnlockResource(0, resource1);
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
    resource1 = Cache_RequestResource(0, key, key, 24, 0, 0, 0, &g_gameObjectAnimIndexText, 1);
    if (resource1 == 0) {
        return;
    }
    pins[(*pinCount)++] = resource1;
    entry = ((s32 *)(*(void **)resource1));
    animationKey = GetDirectoryEntry(entry, key, 1);
    found = Cache_RequestWordCountedResource(0, &animationMetadata, animationKey, &s_animModelsIndexText, 1);
    if (found != 0) {
        pins[(*pinCount)++] = found;
    }
    resource = LocatePackSection(entry, key, 0, &resourceFlags);
    resource2 = Cache_RequestResource(0, resource, resource, resourceFlags, 0, 0, 0, &g_gameObjectResetAnimInfoText, 1);
    if (resource2 != 0) {
        pins[(*pinCount)++] = resource2;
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
extern float g_frameElapsedTime;
#define g_frameElapsedTime STORAGE_VIEW(g_frameElapsedTime, f32 [])

typedef struct CollisionInfo CollisionInfo;

extern CollisionInfo g_defaultActorCollisionInfo;

extern void * g_currentActorInstance;
#define g_currentActorInstance STORAGE_VIEW(g_currentActorInstance, ScreenMessageTextView)

extern s32 Unicol_MoveActorWithCollision(void *actor, CVector3 pos, CollisionInfo *motionSettings);

extern void Link_DispatchObjectLinks(void *objectId, s32 triggerFlags, void *actor);

extern void Link_DispatchActorLinks(void *actor, s32 triggerFlags, void *eventContext);

void Gobjinst_UpdateActorRootDisplacement(Actor36 *actor) {
    CVector3 before, after;
    u32 flags, mode;
    void **resource;
    void *box;
    flags = actor->flags;
    if (!(flags & 0x40000)) return;
    if (g_world.mode == 4 && !(flags & 0x2000)) return;
    mode = flags & 0x300000;
    before = actor->position;
    Gobjinst_AdvanceActorRootMotion(actor);
    after = actor->position;
    actor->position = before;
    if (mode == 0 && *((s32 *)(actor->kind)) != 0) {
#line 133
        Graphu64_SubtractVectors(&after, &after, &before);
        Graphu64_AddVec3(&after, &after, &actor->displacement);
        Gobjinst_MoveActorWithContactCallback((void *)actor, &after);
        if (*((s32 *)(actor->kind)) == 1) {
#line 137
            Scene_UpdateMovementTriggers(&g_world, actor, &before, &actor->position);
        }
    }
    Gobjinst_UpdateActorGroundRotation((void *)actor);
    resource = Cache_RequestResource(0, actor->size, actor->size, actor->alignment, 0, 0, 0, s_actorModelAllocationTag, 1);
    if (resource != 0) {
        box = GetPackSection(((void *)(*(void **)resource)), 0);
#line 144
        ((void (*)(void *, void *))(actor->update))(actor, actor->state);
#line 145
        Graphu64_TransformBoundingBox(actor->matrix, box, &actor->box);
        Cache_UnlockResource(0, (void *)resource);
    }
}

void Gobjinst_UpdateActorGroundRotation(ActorModelLoadState *actor) {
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
    flags = actorFlags & 0x300000;
    if (!(actorFlags & 1) && (rotationState = InstHdr_GetActorMotionState(actor), (((void *)(actor->modelHeader))!= NULL)) && (vec = Insthdr_BuildActorGroundRotation(actor), resetRotationFlag = ((PackedMaterialHalfwordView *)(actor->modelHeader))->spreadHighWord & 1, (InstHdr_UsesGroundRotation(actor) != 0))) {
#line 163
        if (resetRotationFlag != 0) {
            vec.x = vec.y = vec.z = 0.0f;
            vec.w = g_actorGroundRotationUnitW;
        }
        if (flags) {
            if ((!(actor->flags & 0x1000) && (rotationDestination = actor->rotation, (rotationState != 0))) || (rotationDestination = actor->rotation, (resetRotationFlag != 0))) {
                Graphu64_ApproachQuaternion(rotationDestination, &vec);
            }
        } else {
            if ((rotationState != 0) && !(actor->flags & 0x1000)) {
                rotationBlend = g_frameElapsedTime[0]; rotationBlendRate = g_actorGroundRotationBlendRates[0];
            } else {
                rotationBlend = g_frameElapsedTime[0]; rotationBlendRate = g_actorGroundRotationBlendRates[1];
            }
            rotationBlend = rotationBlend * rotationBlendRate;
            rotation = actor->rotation;
            if (rotationBlend > g_actorRotationBlendAndResourceTuning[0]) {
                rotationBlend = g_actorRotationBlendAndResourceTuning[0];
            }
            Graphu64_InterpolateQuaternionWithLinearFallback(rotation, rotationBlend, rotation, &vec);
        }
    }
}

void Gobjinst_MoveActorWithContactCallback(char *actor, CVector3 *destination) {
    CollisionInfo *collision;
    u16 *old_contact;
    s32 collided;
    f32 saved;
    void (*callback)(void *, void *, CollisionInfo *);

    if ((((ActorModelResourceView *)(actor))->flags & 0x10000) && ((ActorModelResourceView *)(actor))->collisionResource != 0) {
        ActorModelResourceView *view = (ActorModelResourceView *)actor;
        ActorCollisionResourceView *resource = ((void *)(uintptr_t)(view->collisionResource));
        u32 previous = view->model;
        u16 *current;
        s32 *definition;
        collision = resource ? ((void *)(uintptr_t)(resource->collisionInfo)) : 0;
#line 196
        if (collision == 0) {
            collision = &g_defaultActorCollisionInfo;
        }
        saved = ((ActorCollisionDataView *)(collision))->collisionParams.v0;
        if ((u32)(((ActorModelResourceView *)(actor))->typeId - 11020) < 8) {
            ((ActorCollisionDataView *)(collision))->collisionParams.v1 = 0;
        }
        old_contact = ((void *)(uintptr_t)(previous));
        collided = Unicol_MoveActorWithCollision(actor, *destination, collision);
        if (previous != view->model) view->previousModel = previous;
        ((ActorCollisionDataView *)collision)->collisionParams.v0 = saved;
        current = ((void *)(uintptr_t)(view->model));
        definition = ((void *)(uintptr_t)(view->definition));
        if (old_contact && current && *old_contact != *current && definition && *definition == 1) {
            Link_DispatchObjectLinks(((void *)(previous)), 128, actor);
            Link_DispatchObjectLinks(((void *)(view->model)), 64, actor);
        }
        if (collided && !(view->flags & 0x300000) && definition && *definition == 1 &&
            ((uintptr_t)(g_currentActorInstance.text)) && *((u8 *)(g_currentActorInstance.text)) == 1) {
#line 218
            Link_DispatchActorLinks(((void *)(g_currentActorInstance.text)), 32, actor);
#line 219
        }
        callback = (void (*)(void *, void *, CollisionInfo *))
            ((void (*)(void))(uintptr_t)(((ActorModelCallbackView *)actor)->callback));
#line 221
        if (callback != 0) {
            callback(actor, &((LevelActor *)actor)->behaviorFlags, collision);
        }
    } else {
        ((ActorModelResourceView *)(actor))->position0 = *destination;
    }
}
