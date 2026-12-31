#include "COMMON/MODEL_RENDER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/MANAGER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/LEVEL_SPAWN.H"
#include "COMMON/PROPGEOMETRY.H"
#include "TYPES.H"
#include "LIGHTING/LIT_MODEL.H"
#include "SCENE/RESOURCE_BINDING_AND_FADE_VIEWS.H"
#include "RENDER/GETPACKSECTION.H"
#include "RENDER/GEOMETRY_MODEL.H"
#include "renderer/r_level_light.h"
#include "ENGINE/INSTANCE/STATINST/STATINST_DRAWGEOMETRYVARIANT.H"
extern s32 g_gameFrameCounter;

/* Returns the matching resource entry index, or minus one when absent. */

extern void *Statinst_AcquireGeometry(PlacedProp *owner,s32 index);


extern void Cache_UnlockResource(void *cache, void *resource);

extern void Statinst_BuildLitGeometryResource(uintptr_t argument, struct ResourceLoadRequest *loadRequest);

void Statinst_DrawDistanceFadedModel(void *);

void Statinst_DrawModel(void *);


extern void Cache_TouchResourceByKey(s32 cache, s32 resourceKey);



extern void Cache_MarkResourceInUse(s32, void *);

extern void Cache_ReplaceResourcePairFirst(s32 unusedCache, void *resourcePair, void *replacementResource);

struct LitModel;

extern void Cache_UnlockResource(void *, void *);

int Statinst_FindPlacedPropIndex(void *wanted, void *key) {
    const LevelNode *header = GetPackSection(key, 0);
    const PlacedProp *props = (const PlacedProp *)(const void *)header->records;

    for (int i = 0; i < header->count; i++) {
        if (&props[i] == wanted) {
            return i;
        }
    }
    return -1;
}

void Statinst_RegisterGeometryResources(void *owner) {
    PlacedProp *o = (PlacedProp *) owner;
    void *geometryResource;

    if (!((u32)o->flags & 0x40U)) {
        geometryResource = Statinst_AcquireGeometry(owner, o->variant);
        if (geometryResource != 0) {
            Cache_UnlockResource(0, geometryResource);
        }
    }
}

/** Return the nested signed byte unless flag 0x40 suppresses it. */
int Statinst_GetPropModelIndex(char *object) {
    if ((u32)((PlacedProp *)(void *)object)->flags & 0x40U) {
        return 0;
    }
    return (((struct GeometryVariantByteView *)(((PlacedProp *)(void *)object)->model)))->propModelIndex;
#line 78
}

/** Read the signed byte at offset 0xE from the object's linked record. */
signed char Statinst_GetPropGeometryIndex(struct PlacedProp *object) {
    void *linked = ((void *)(object->model));
#line 83
    return ((struct ResourceFadeDefinition *)linked)->nearValue;
}

void Statinst_DrawForGameMode(void *owner) {
    if (g_gameSettings.local != 0) {
        Statinst_DrawModel(owner);
        return;
    }
    Statinst_DrawDistanceFadedModel(owner);
}

void Statinst_RefreshResourceUsage(void *resourceBinding) {
    (void)resourceBinding;
}

void **Statinst_CollectPropResources(void *prop, s32 model, s32 geometryVariant, void **nextResource) {
    PlacedProp *o = (PlacedProp *) prop;
    void *geometryResource;
    void **resourceCursor;
    (void)model;

    resourceCursor = nextResource;
    geometryResource = Statinst_AcquireGeometry(prop, geometryVariant);
    if (geometryResource != 0) {
        ((o->loadedResource) = (geometryResource));
        *resourceCursor = geometryResource;
        resourceCursor += 1;
    }
    return resourceCursor;
}

/** Advance the wrapping counter g_staticObjectResourceSerial, resetting to 0x380000 at 0x3FFFFF. */
int Statinst_AdvanceResourceKey(void) {
    int nextResourceKey;

    nextResourceKey = g_staticObjectResourceSerial + 1;
    g_staticObjectResourceSerial = nextResourceKey;
    if (nextResourceKey == 0x3FFFFF) {
        g_staticObjectResourceSerial = 0x380000;
    }
    return g_staticObjectResourceSerial;
}

void Statinst_BuildLitGeometryResource(uintptr_t argument, struct ResourceLoadRequest *loadRequest)
{
    void *wanted = (void *)argument;
    s32 **resourcePair = (s32 **)loadRequest;
  PlacedProp *binding = wanted;
  void *sourceGeometry = **(void ***)resourcePair;
  void *sectorPack = *(void **)binding->resource;
  Cache_ReplaceResourcePairFirst(0, (void *)resourcePair,
                                 Lighting_BuildLitModel(sourceGeometry, sectorPack, &binding->min, binding->transform, 0, wanted));
}

/**
 * Returns the light of a placed prop for this frame, built from the volumes of its sector and its baked colours.
 * @param owner The prop.
 * @param geometry Cache handle of the model it shows.
 * @return The light, or null for a model with no vertex the game lights.
 */
LitModel *Statinst_RequestLight(PlacedProp *owner, void **geometry) {
    return Lighting_RequestLitModel(&owner->key, &owner->litModel, geometry, owner->resource, 8, owner,
                                    Statinst_BuildLitGeometryResource);
}

/**
 * Hands the walls of a placed prop to the light of the level the first time its sector is there.
 * @param owner The prop.
 */
void Statinst_GiveWalls(PlacedProp *owner) {
    if (((u32)owner->flags & 0x40U) != 0 || !R_LevelLightWallsWanted(owner->bake))
        return;
    void **instance = (void **)Statinst_AcquireGeometry(owner, owner->variant);
    if (instance == 0)
        return; /* its model is still on the way, so a later frame asks again */
    Geometry_LevelWallsAdd(Geometry_ModelBlockKey(*instance), owner->transform, owner->bake);
    Cache_UnlockResource(0, (void *)instance);
}

void Statinst_DrawGeometryVariant(PlacedProp *owner, s32 unused, s32 variation, s32 key) {
    void *instance;
    (void)unused;

    instance = Statinst_AcquireGeometry(owner, key);
    if (instance == 0) {
        return;
    }
    LitModel *light = Statinst_RequestLight(owner, (void **)instance);
    if (g_menuModelFillEnabled != 0) {
        Geometry_DrawLevelModel((void **)instance, owner->transform, light, variation, owner->bake);
    } else {
        Geometry_QueueLevelModel((void **)instance, owner->transform, light, variation, owner->bake);
    }
    Cache_UnlockResource(0, instance);
    owner->colorFrame = (u8)g_gameFrameCounter;
}

/** Select one of two signed bytes according to a doubled nested count. */
int Statinst_SelectDistanceVariant(void *object) {
    LevelActor *actor = object;
    struct ResourceFadeDefinition *nested = ((struct ResourceFadeDefinition *)(actor->definition));
#line 183
    if ((u32)actor->resourceState <
        nested->threshold * 2) {
        return nested->nearValue;
    }
    return nested->farValue;
}

s8 Statinst_SelectGameModeVariant(LevelActor *actor) {
    void *definition;

    if (g_gameSettings.local != 0) {
        return (((struct ResourceFadeDefinition *)(actor->definition)))->nearValue;
#line 195
    }
    definition = ((void *)(actor->definition));
#line 197
    if ((u32)actor->resourceState < ((struct ResourceFadeDefinition *)definition)->threshold * 2) {
        return ((struct ResourceFadeDefinition *)definition)->nearValue;
    }
    return ((struct ResourceFadeDefinition *)definition)->farValue;
}
