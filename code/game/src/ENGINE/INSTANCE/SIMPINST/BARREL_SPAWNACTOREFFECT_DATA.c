#include "ENGINE/BITS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PROPGEOMETRY.H"
#include "TYPES.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "GAME/BUILDDIRECTIONMATRIX.H"
#include "WORLD/BARREL_SPAWNACTOREFFECT_DATA.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "include_asm.h"
#include "COMMON/ACTOR_CALLS.H"

extern void Cache_ReleaseResource(void *cache, void *resource);

CQuatern Insthdr_BuildActorGroundRotation(void *);
CQuatern Simpinst_BuildGroundRotation(void *actor) {
    return Insthdr_BuildActorGroundRotation(actor);
}


extern ScalarFloatView g_simpleObjectScaleTransitionFactor;

extern ScalarFloatView g_simpleObjectScaleTransitionTarget;

extern float g_frameElapsedTime;


void Simpinst_UpdateModelAndScale(void *staticObject) {
    char *o = (char *) staticObject;
    f32 elapsedScaleTime;
    f32 threshold;
    f32 final_value;

    ((StaticObject *)(void *)(o))->model = (s8)Simpinst_SelectModelVariant(staticObject);
    ((StaticObject *)(void *)(o))->material = (s8)(((PropGeometry *)((((StaticObject *)(void *)(o))->type))))->material;
#line 45

    if (g_gameSession.simFrozen == 0) {
        char *state = ((char *)(((StaticObject *)(void *)(o))->type));
#line 48
        if (*(s32 *)(void *)state == 12) {
            ((StaticObject *)(void *)(o))->frameDelta = g_frameElapsedTime * ((PropGeometry *)(void *)(state))->speed;
        } else if ((u32)((StaticObject *)(void *)(o))->flags & 0x10U) {
            elapsedScaleTime = ((StaticObject *)(void *)(o))->scaleTime + g_frameElapsedTime * g_simpleObjectScaleTransitionTiming[0];
            threshold = g_simpleObjectScaleTransitionTiming[1];
            ((StaticObject *)(void *)(o))->scaleTime = elapsedScaleTime;
            if (elapsedScaleTime < threshold) {
                ((StaticObject *)(void *)(o))->scale = elapsedScaleTime * g_simpleObjectScaleTransitionFactor.value;
            } else {
                final_value = g_simpleObjectScaleTransitionTarget.value;
                BITS_CLEAR(((StaticObject *)(void *)(o))->flags, 0x10U);
                ((StaticObject *)(void *)(o))->scale = final_value;
            }
        }

        if (((StaticObject *)(void *)(o))->room != NULL) {
            ((StaticObject *)(void *)(o))->scene = ((Node75 *)(((StaticObject *)(void *)(o))->room))->mask;
        } else {
            ((StaticObject *)(void *)(o))->scene = g_defaultCameraSurfaceType;
        }
    }
}


void Simpinst_UpdateScaleTransition(StaticObject *staticObject) {
    f32 elapsedScaleTime;
    f32 threshold;
    f32 final_value;

    if ((u32)staticObject->flags & 0x10U) {
        elapsedScaleTime = staticObject->scaleTime +
                  g_frameElapsedTime * g_simpleObjectAlternateScaleTransitionTiming[0];
        threshold = g_simpleObjectAlternateScaleTransitionTiming[1];
        staticObject->scaleTime = elapsedScaleTime;
        if (elapsedScaleTime < threshold) {
            staticObject->scale = elapsedScaleTime * g_simpleObjectAlternateScaleTransitionFactor;
            return;
        }
        final_value = g_simpleObjectAlternateScaleTransitionTarget;
        BITS_CLEAR(staticObject->flags, 0x10U);
        staticObject->scale = final_value;
    }
}

/** Stores g_frameElapsedTime times the float at 0x20 of the object at 0x18 in the float at 0x1A4. */

void Simpinst_UpdateAnimationFrameDelta(StaticObject *staticObject) {
    void *p = ((void *)(staticObject->type));
#line 96
    staticObject->frameDelta = (g_frameElapsedTime) * (((PropGeometry *)(p))->speed);
}

#include "PORT/PICKUP_LOOK.H"
#include "WORLD/SPINNING_ITEM.H"

extern int InstHdr_GetActorType(void *prop);

/** The type of a pickup, which turns by the clock of the world. */
enum { PICKUP_TYPE = 8 };

/** Places a simple model of the level. */
void Simpinst_BuildObjectTransform(void *staticObject) {
    StaticObject *object = staticObject;
    const PickupPose pose = *(const s32 *)object->type == PICKUP_TYPE
                                ? Pickup_PoseOf(InstHdr_GetActorType(object), g_world.elapsed)
                                : (PickupPose){.yaw = object->angle, .scale = 1.0f};
    Item_Place(&object->matrices[g_lightingBufferIndex], &object->position, object->height + pose.lift, pose.yaw,
               object->scale * pose.scale);
}

extern s32 GetDirectoryEntry(s32 *, s32, s32);
extern s32 LocatePackSection(void *, s32, s32, s32 *);

#include "RENDER/GEOMETRY_MODEL.H"

void **Simpinst_RequestModelVariant(StaticObject *staticObject, s32 modelVariant) {
    void *modelIndexResource;
    void **resource;
    s32 key;
    void **found;

    if (modelVariant != staticObject->animation) {
        resource = (void **)Cache_RequestResource(0, (u32)staticObject->animationKey,
                                (u32)staticObject->animationKey, 24,
                                0, 0, 0, &g_simpleObjectModelResourceTagData + 4, 1);
        if (resource != 0) {
            key = GetDirectoryEntry(((s32 *)(*(void **)resource)), staticObject->animationKey, 1);
            Cache_ReleaseResource(0, (void *)resource);
            found = Cache_RequestWordCountedResource(0, &modelIndexResource, key, g_simpModelsIndexText, 1);
#line 147
            if (found != 0) {
                const uint32_t variant = (uint32_t)(modelVariant % *(s32 *)modelIndexResource);
                staticObject->resource = LocatePackSection(modelIndexResource, key,
#line 149
                                                    (s32)variant,
                                                    &staticObject->resourceSize);
                Geometry_ModelKeyRegisterIndexedVariant((uint32_t)staticObject->resource,
                                          staticObject->animationKey, variant);
                staticObject->animation = modelVariant;
                Cache_ReleaseResource(0, (void *)found);
#line 153
            }
        }
    }
    if (staticObject->resource != 0) {
        return (void **)Cache_RequestResource(0, (u32)staticObject->resource,
                             (u32)staticObject->resource, (u32)staticObject->resourceSize,
                             0, 0, (void *)&Geometry_ExpandModelWithSentinel, g_simpModelText, 0);
    }
    return 0;
}


extern s32 Scene_GetModelIdAtIndex(void *world, s32 modelIndex);

s32 Simpinst_SelectModelVariant(StaticObject *staticObject) {
    void *obj;
    s32 value;
    s32 index;

    obj = ((void *)(staticObject->type));
#line 174
    if (*(s32 *)obj == 12) {
        return 0;
    }

    value = (s32)((PropGeometry *)(obj))->variant;
    index = Scene_GetModelIdAtIndex(&g_world, staticObject->id);
    if (index < 1707) {
        if (index < 1705) {
            return value;
        }
        if ((u32)g_gameSettings.flags & 0x800U) {
            value = 1;
        }
        if ((u32)g_gameSettings.flags & 0x1000U) {
            value = 2;
        }
    }
    return value;
}

#if !(defined(VERSION_US_REV1))
const float g_simpleObjectScaleTransitionConstants[4] = {
    0.06666667f, 0.75f, 0.46666667f, 0.35f,
};
#endif

#if defined(VERSION_US_REV1)
const float g_simpleObjectScaleTransitionConstantsUsRev1[4] = {
    0.06666667f, 0.75f, 0.46666667f, 0.35f,
};
#endif

#if !(defined(VERSION_US_REV1))
const float g_simpleObjectAlternateScaleTransitionConstants[4] = {
    0.06666667f, 0.75f, 0.46666667f, 0.35f,
};
#endif

#if defined(VERSION_US_REV1)
const float g_simpleObjectAlternateScaleTransitionConstantsUsRev1[4] = {
    0.06666667f, 0.75f, 0.46666667f, 0.35f,
};
#endif
