#include "PORT/STORAGE_VIEW.H"
#include "COMMON/WORLD.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "WORLD/STATIC_MODEL_INSTANCE_VIEWS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/PROPGEOMETRY.H"
#include "TYPES.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "ACTORS/LIGHTING_BUILDLITMODEL.H"
#include "GAME/BUILDDIRECTIONMATRIX.H"
#include "WORLD/BARREL_SPAWNACTOREFFECT_DATA.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "include_asm.h"

extern void Cache_ReleaseResource(void *cache, void *resource);

/** Clear the word at object offset 0x1C4. */
void Simpinst_ClearCachedResource(void *staticObject) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(((StaticObject *)(staticObject))->cached, 0);
#else
#line 19
    ((StaticObject *)(staticObject))->cached = 0;
#endif
#line 20
}

CQuatern Insthdr_BuildActorGroundRotation(void *);
CQuatern Simpinst_BuildGroundRotation(void *actor) {
    return Insthdr_BuildActorGroundRotation(actor);
}


extern ScalarFloatView g_simpleObjectScaleTransitionFactor;

extern ScalarFloatView g_simpleObjectScaleTransitionTarget;

extern float g_frameElapsedTime;

extern unsigned char g_defaultCameraSurfaceType[];
#define g_defaultCameraSurfaceType STORAGE_VIEW(g_defaultCameraSurfaceType, struct MemoryUsageStats)
extern unsigned char g_simpleObjectPauseState[];
#define g_simpleObjectPauseState STORAGE_VIEW(g_simpleObjectPauseState, ModelEffectSpawnState)

void Simpinst_UpdateModelAndScale(void *staticObject) {
    char *o = (char *) staticObject;
    f32 elapsedScaleTime;
    f32 threshold;
    f32 final_value;

    ((StaticObject *)(o))->model = Simpinst_SelectModelVariant(staticObject);
#if __SIZEOF_POINTER__ > 4
    ((StaticObject *)(o))->material = (GUEST_GET((((StaticObject *)(o))->type), PropGeometry *))->material;
#else
#line 44
    ((StaticObject *)(o))->material = ((PropGeometry *)(((StaticObject *)(o))->type))->material;
#endif
#line 45

    if (g_simpleObjectPauseState.paused == 0) {
#if __SIZEOF_POINTER__ > 4
        char *state = GUEST_GET(((StaticObject *)(o))->type, char *);
#else
#line 47
        char *state = ((StaticObject *)(o))->type;
#endif
#line 48
        if (*(s32 *)state == 12) {
            ((StaticObject *)(o))->frameDelta = g_frameElapsedTime * ((PropGeometry *)(state))->speed;
        } else if (((StaticObject *)(o))->flags & 0x10) {
            elapsedScaleTime = ((StaticObject *)(o))->scaleTime + g_frameElapsedTime * g_simpleObjectScaleTransitionTiming[0];
            threshold = g_simpleObjectScaleTransitionTiming[1];
            ((StaticObject *)(o))->scaleTime = elapsedScaleTime;
            if (elapsedScaleTime < threshold) {
                ((StaticObject *)(o))->scale = elapsedScaleTime * g_simpleObjectScaleTransitionFactor.value;
            } else {
                final_value = g_simpleObjectScaleTransitionTarget.value;
                ((StaticObject *)(o))->flags &= 0xFFEF;
                ((StaticObject *)(o))->scale = final_value;
            }
        }

#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(((StaticObject *)(o))->room)!= 0) {
#else
#line 63
        if (((StaticObject *)(o))->room != 0) {
#endif
#line 64
#if __SIZEOF_POINTER__ > 4
            ((StaticObject *)(o))->scene = (GUEST_GET((((StaticObject *)(o))->room), MenuRules *))->locked;
#else
#line 64
            ((StaticObject *)(o))->scene = ((MenuRules *)(((StaticObject *)(o))->room))->locked;
#endif
#line 65
        } else {
            ((StaticObject *)(o))->scene = g_defaultCameraSurfaceType.value;
        }
    }
}


void Simpinst_UpdateScaleTransition(StaticObject *staticObject) {
    f32 elapsedScaleTime;
    f32 threshold;
    f32 final_value;

    if (staticObject->flags & 0x10) {
        elapsedScaleTime = staticObject->scaleTime +
                  g_frameElapsedTime * g_simpleObjectAlternateScaleTransitionTiming[0];
        threshold = g_simpleObjectAlternateScaleTransitionTiming[1];
        staticObject->scaleTime = elapsedScaleTime;
        if (elapsedScaleTime < threshold) {
            staticObject->scale = elapsedScaleTime * g_simpleObjectAlternateScaleTransitionFactor;
            return;
        }
        final_value = g_simpleObjectAlternateScaleTransitionTarget;
        staticObject->flags &= 0xFFEF;
        staticObject->scale = final_value;
    }
}

/** Stores g_frameElapsedTime times the float at 0x20 of the object at 0x18 in the float at 0x1A4. */

void Simpinst_UpdateAnimationFrameDelta(StaticObject *staticObject) {
#if __SIZEOF_POINTER__ > 4
    void *p = GUEST_GET(staticObject->type, void *);
#else
#line 95
    void *p = staticObject->type;
#endif
#line 96
    staticObject->frameDelta = (g_frameElapsedTime) * (((PropGeometry *)(p))->speed);
}

extern void ScaleMatrixLocal(void *matrix, f32 sx, f32 sy, f32 sz);
extern s32 Graphu64_LimitVectorLength(f32 *vectorComponents, f32 maximumLength);
extern void TranslateMatrix(void *, f32, f32, f32);
extern void SwapMatrixUpForward(void *object);
extern void Graphu64_ConvertMatrixToFixed(void *, void *);


void Simpinst_BuildObjectTransform(void *staticObject) {
    char *o = (char *) staticObject;
    f32 matrix[16];

#if __SIZEOF_POINTER__ > 4
    if (*GUEST_GET(((StaticObject *)o)->type, s32 *) == 8) {
#else
#line 110
    if (*(s32 *)((StaticObject *)o)->type == 8) {
#endif
#line 111
        BuildYawMatrix(matrix, g_world.elapsed);
    } else {
        BuildYawMatrix(matrix, ((StaticObject *)o)->angle);
    }

    ScaleMatrixLocal(matrix, ((StaticObject *)(o))->scale, ((StaticObject *)(o))->scale, ((StaticObject *)(o))->scale);

    Graphu64_LimitVectorLength(&((StaticObject *)(o))->position.x, 20000.0f);

    TranslateMatrix((char *) matrix, ((StaticObject *)(o))->position.x, ((StaticObject *)(o))->position.y + ((StaticObject *)(o))->height, ((StaticObject *)(o))->position.z);

    SwapMatrixUpForward(matrix);

    Graphu64_ConvertMatrixToFixed(matrix, &((StaticObject *)o)->matrices[g_lightingBufferIndex]);
}

extern void *Cache_RequestWordCountedResource(s32, void **, s32, void *, s32);
extern s32 SetN64_GetDirectoryEntry(s32 *, s32, s32);
extern s32 SetN64_LocatePackSection(void *, s32, s32, s32 *);

extern char g_simpleModelResourceCallbackAddress;

void **Simpinst_RequestModelVariant(void *staticObject, s32 modelVariant) {
    void *modelIndexResource;
    void **resource;
    s32 key;
    s32 found;

    if (modelVariant != ((SliderStepRecord *)(staticObject))->activeState) {
        resource = Cache_RequestResource(0, ((Access_s32_50 *)(staticObject))->field,
                                ((Access_s32_50 *)(staticObject))->field, 24,
                                0, 0, 0, &g_simpleObjectModelResourceTagData + 4, 1);
        if (resource != 0) {
#if __SIZEOF_POINTER__ > 4
            key = SetN64_GetDirectoryEntry(GUEST_GET(*(N64cGuestPtr *)resource, s32 *), ((Access_s32_50 *)(staticObject))->field, 1);
            Cache_ReleaseResource(0, resource);
            found = GUEST_WORD(s32, Cache_RequestWordCountedResource(0, &modelIndexResource, key, g_simpModelsIndexText, 1));
#else
#line 144
            key = SetN64_GetDirectoryEntry(*resource, ((Access_s32_50 *)(staticObject))->field, 1);
            Cache_ReleaseResource(0, resource);
            found = GUEST_WORD(int, Cache_RequestWordCountedResource(0, &modelIndexResource, key, g_simpModelsIndexText, 1));
#endif
#line 147
            if (found != 0) {
#if __SIZEOF_POINTER__ > 4
                ((StaticObject *)(staticObject))->resource = SetN64_LocatePackSection(modelIndexResource, key,
#else
#line 148
                ((StaticObject *)(staticObject))->resource = SetN64_LocatePackSection(GUEST_PTR(modelIndexResource, void *), key,
#endif
#line 149
                                                    modelVariant % *(s32 *)modelIndexResource,
                                                    &((Access_s32_5C *)(staticObject))->field);
                ((SliderStepRecord *)(staticObject))->activeState = modelVariant;
#if __SIZEOF_POINTER__ > 4
                Cache_ReleaseResource(0, GUEST_PTR(found, void *));
#else
#line 152
                Cache_ReleaseResource(0, (void *)found);
#endif
#line 153
            }
        }
    }
    if (((StaticObject *)(staticObject))->resource != 0) {
        return Cache_RequestResource(0, ((StaticObject *)(staticObject))->resource,
                             ((StaticObject *)(staticObject))->resource, ((Access_s32_5C *)(staticObject))->field,
                             0, 0, &g_simpleModelResourceCallbackAddress, g_simpModelText, 0);
    }
    return 0;
}


extern struct Shared_Game g_gameSettings;
#define g_gameSettings STORAGE_VIEW(g_gameSettings, s32)
extern s32 Scene_GetModelIdAtIndex(void *world, s32 modelIndex);

s32 Simpinst_SelectModelVariant(StaticObject *staticObject) {
    void *obj;
    s32 value;
    s32 index;

#if __SIZEOF_POINTER__ > 4
    obj = GUEST_GET(staticObject->type, void *);
#else
#line 173
    obj = staticObject->type;
#endif
#line 174
    if (*(s32 *)obj == 12) {
        return 0;
    }

    value = ((PropGeometry *)(obj))->variant;
    index = Scene_GetModelIdAtIndex(&g_world, staticObject->id);
    if (index < 1707) {
        if (index < 1705) {
            return value;
        }
        if (g_gameSettings & 0x800) {
            value = 1;
        }
        if (g_gameSettings & 0x1000) {
            value = 2;
        }
    }
    return value;
}

#if __SIZEOF_POINTER__ > 4
extern void Cache_ReplaceResourcePairFirst(s32 a, void *b, void *c);
#else
#line 196
extern void Cache_ReplaceResourcePairFirst(s32 a, s32 **b, void *c);
#endif
#line 197

void Simpinst_BuildLitGeometryResource(void *wanted, s32 **resourcePair) {
    s32 sourceGeometryResource;
#if __SIZEOF_POINTER__ > 4
    sourceGeometryResource = GUEST_GET_WORD(*GUEST_GET(*(N64cGuestPtr *)resourcePair, N64cGuestPtr *));
    Cache_ReplaceResourcePairFirst(0, resourcePair, GUEST_PTR(Lighting_BuildLitModel(sourceGeometryResource, GUEST_PTR(*GUEST_GET(((StaticObject *)(wanted))->renderResource, s32 *), void *), &((StaticObject *)(wanted))->effect[0], &((StaticObject *)wanted)->matrices[g_lightingBufferIndex], 0, wanted), void *));
#else
#line 198
    sourceGeometryResource = **resourcePair;
    Cache_ReplaceResourcePairFirst(0, resourcePair, GUEST_PTR(Lighting_BuildLitModel(sourceGeometryResource, GUEST_PTR(*((StaticObject *)(wanted))->renderResource, void *), &((StaticObject *)(wanted))->effect[0], GUEST_PTR(((char *)&((StaticObject *)wanted)->matrices[g_lightingBufferIndex]), void *), 0, wanted), void *));
#endif
#line 200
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
