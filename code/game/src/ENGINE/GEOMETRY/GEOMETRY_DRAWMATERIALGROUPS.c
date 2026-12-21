#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "abi.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "TYPES.H"
#include "RENDER/GEOMETRY_GROUPMODELINSTANCES.H"
#include "RENDER/GEOMETRY_DRAWMATERIALGROUPS.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/SETN64_GETPACKSECTION.H"
extern N64cGuestPtr g_displayListCursor;
extern s32 Geometry_SetupMaterial(void *material, s32 pass);
extern s32 Geometry_ApplyMaterialLighting(void *model, void *lights, void *material);
extern void Geometry_SetupIntensityPass(void);
void Cache_LockResource(void *, void *);
void Cache_UnlockResource(void *, void *);
void **Cache_RequestWordCountedResource(s32, void **, s32, void *, s32);
void Geometry_GroupModelInstances(void);
int SetN64_GetDirectoryEntry(int *, int, int);
s32 SetN64_LocatePackSection(void *, s32, s32, s32 *);
 /* extern */
extern N64cGuestPtr g_modelBatchResource;
extern unsigned char g_modelInstanceQueue[];
#define g_modelInstanceQueue STORAGE_VIEW(g_modelInstanceQueue, QueuedModelInstance [])
extern const char s_simpObjectIndexText[18];
#define s_simpObjectIndexText STORAGE_VIEW(s_simpObjectIndexText, s32)
                          /* unable to generate initializer: unknown type */
extern const char s_simpModelsIndexText[18];
#define s_simpModelsIndexText STORAGE_VIEW(s_simpModelsIndexText, s32)
                          /* unable to generate initializer: unknown type */
extern const char s_simpModelText[11];
#define s_simpModelText STORAGE_VIEW(s_simpModelText, s32)
#include "RENDER/NATIVE_MODEL.H"
/* Draws the opaque material groups (deferring the intensity-pass ones), the deferred groups, then the translucent groups.
 * A group's pass is its key's low byte (lb 0x3 of the key word): -1 animates the textures by the frame count. */
void Geometry_DrawMaterialGroups(void) {
 NodeGeometryGroupModelInstances *group=GUEST_GET(g_opaqueMaterialGroupList, NodeGeometryGroupModelInstances *),*deferred=0;
 GeometryModelInstanceEntry *mesh;u16 scaleS,scaleT;
 if(group)do {
  mesh=GUEST_GET(group->head, GeometryModelInstanceEntry *);
  if(mesh && Geometry_SetupMaterial(GUEST_GET(group->source, void *),(s8)group->key)) {
   scaleT=0;scaleS=0;
   do {
    Geometry_ApplyMaterialLighting(GUEST_PTR(mesh->modelParamFirst, void *),GUEST_PTR(mesh->modelParamSecond, void *),GUEST_GET(group->source, void *));
    if(mesh->sourceHalfFirst) {
     if(scaleS!=mesh->sourceHalfFirst || scaleT!=mesh->sourceHalfSecond) {
        R_CaptureMaterialScale(mesh->sourceHalfFirst, mesh->sourceHalfSecond);
     }
     scaleS=mesh->sourceHalfFirst;scaleT=mesh->sourceHalfSecond;
    }
    R_CaptureDrawPart(GUEST_GET(g_displayListCursor, const void *), GUEST_GET(mesh->data, void *), GUEST_PTR(mesh->modelParamFirst, void *), mesh->modelParamFourth ? 0u : 1u, 0, GUEST_PTR(mesh->modelParamThird, void *));
    mesh=GUEST_GET(mesh->next, GeometryModelInstanceEntry *);
   }while(mesh);
   if(GUEST_GET(group->source, struct ResourceSource *)->flags&0x4000) {
    NodeGeometryGroupModelInstances *next=GUEST_GET(group->next, NodeGeometryGroupModelInstances *);GUEST_SET(group->next, deferred);deferred=group;group=next;
   } else group=GUEST_GET(group->next, NodeGeometryGroupModelInstances *);
  } else group=GUEST_GET(group->next, NodeGeometryGroupModelInstances *);
 }while(group);
 if(deferred) {
  group=deferred;Geometry_SetupIntensityPass();
  do {
   mesh=GUEST_GET(group->head, GeometryModelInstanceEntry *);
   if(mesh) {
    R_CaptureMaterialPrim(0, 0, 0, GUEST_GET(group->source, struct ResourceSource *)->environmentAlpha);
    do {
     Geometry_ApplyMaterialLighting(GUEST_PTR(mesh->modelParamFirst, void *),GUEST_PTR(mesh->modelParamSecond, void *),GUEST_GET(group->source, void *));
     R_CaptureDrawPart(GUEST_GET(g_displayListCursor, const void *), GUEST_GET(mesh->data, void *), GUEST_PTR(mesh->modelParamFirst, void *), mesh->modelParamFourth ? 0u : 1u, 0, GUEST_PTR(mesh->modelParamThird, void *));
     mesh=GUEST_GET(mesh->next, GeometryModelInstanceEntry *);
    }while(mesh);
   }
   group=GUEST_GET(group->next, NodeGeometryGroupModelInstances *);
  }while(group);
 }
 group=GUEST_GET(g_translucentMaterialGroupList, NodeGeometryGroupModelInstances *);
 if(group)do {
  mesh=GUEST_GET(group->head, GeometryModelInstanceEntry *);
  if(mesh && Geometry_SetupMaterial(GUEST_GET(group->source, void *),(s8)group->key)) {
   scaleT=0;scaleS=0;
   do {
    Geometry_ApplyMaterialLighting(GUEST_PTR(mesh->modelParamFirst, void *),GUEST_PTR(mesh->modelParamSecond, void *),GUEST_GET(group->source, void *));
    if(mesh->sourceHalfFirst) {
     if(scaleS!=mesh->sourceHalfFirst || scaleT!=mesh->sourceHalfSecond) {
        R_CaptureMaterialScale(mesh->sourceHalfFirst, mesh->sourceHalfSecond);
     }
     scaleS=mesh->sourceHalfFirst;scaleT=mesh->sourceHalfSecond;
    }
    R_CaptureDrawPart(GUEST_GET(g_displayListCursor, const void *), GUEST_GET(mesh->data, void *), GUEST_PTR(mesh->modelParamFirst, void *), mesh->modelParamFourth ? 0u : 1u, 0, GUEST_PTR(mesh->modelParamThird, void *));
    mesh=GUEST_GET(mesh->next, GeometryModelInstanceEntry *);
   }while(mesh);
  }
  group=GUEST_GET(group->next, NodeGeometryGroupModelInstances *);
 }while(group);
}
void Geometry_QueueModelById(s32 modelIndex, void *matrix, void *lights, s32 textures, s32 pass, s32 direct) {
        s32 *modelVariantTable;
        s32 modelResourceSize;
        s32 **objectIndexResource;
        s32 **resource;
        s32 modelResourceKey;
        s32 directoryEntryResult;
        s32 modelIndexResource;
        s32 modelVariantCount;
        s32 instanceCount;
        s8 *packSectionResult;
        QueuedModelInstance *queuedInstance;
        objectIndexResource = Cache_RequestResource(0, modelIndex, modelIndex, 24, 0, 0, 0, &s_simpObjectIndexText, 1);
        if (objectIndexResource != 0) {
                directoryEntryResult = SetN64_GetDirectoryEntry(GUEST_GET(*(N64cGuestPtr *)objectIndexResource, s32 *), modelIndex, 1);
                Cache_UnlockResource(0, objectIndexResource);
                modelIndexResource = GUEST_WORD(s32, Cache_RequestWordCountedResource(0, (void **) &modelVariantTable, directoryEntryResult, &s_simpModelsIndexText, 1));
                if (modelIndexResource != 0) {
                        modelVariantCount = *modelVariantTable;
                        modelResourceKey = SetN64_LocatePackSection(modelVariantTable, directoryEntryResult, textures % modelVariantCount, &modelResourceSize);
                        Cache_UnlockResource(0, GUEST_PTR(modelIndexResource, void *));
                        resource = Cache_RequestResource(0, modelResourceKey, modelResourceKey, modelResourceSize, 0, 0, &g_simpleModelResourceCallbackAddress, &s_simpModelText, direct);
                        if (resource != 0) {
                                packSectionResult = SetN64_GetPackSection(GUEST_GET(*(N64cGuestPtr *)resource, void *), 0);
                                if (GUEST_GET(g_modelBatchResource, s32 **) != resource || g_modelBatchPass != pass || g_modelInstanceQueueCount == 32) {
                                        Geometry_GroupModelInstances();
                                        if (g_modelBatchResourceCount != 256) {
                                                Cache_LockResource(0, resource);
                                                g_modelBatchResources[g_modelBatchResourceCount] = GUEST_WORD(s32, resource);
                                                g_modelBatchResourceCount += 1;
                                                goto block_11;
                                        }
                                } else {
                                        block_11:
                                        GUEST_SET(g_modelBatchResource, resource);
                                        g_modelBatchPass = pass;
                                        instanceCount = g_modelInstanceQueueCount;
                                        queuedInstance = &g_modelInstanceQueue[instanceCount++];
                                        g_modelInstanceQueueCount = instanceCount;
                                        GUEST_SET(queuedInstance->matrix, matrix);
                                        queuedInstance->segmented = 0;
                                        GUEST_SET(queuedInstance->lights, lights);
                                        GUEST_SET(queuedInstance->vertices, packSectionResult);
                                }
                                Cache_UnlockResource(0, resource);
                        }
                }
        }
}
#include "COMMON/DISPLAY.H"
#include "COMMON/LONE/GEOMETRY_EFFECT_GEOMETRY_MODE.H"
extern void Cache_MarkResourceInUse(s32, void **);
/* Submit each part as a translucent decal. */
extern void Geometry_InvalidateMaterialKeys(void);
extern int g_geometryTranslucentRenderMode;
void Geometry_DrawResourceModel(s32 alpha, s32 resource, void *matrix,
                     s32 segment, void *unusedLighting, s32 textureAddress, s32 unusedMode) {
    void *resourceHeader = GUEST_GET(*GUEST_PTR(resource, N64cGuestPtr *), void *);
    Cache_MarkResourceInUse(0, GUEST_PTR(resource, void **));
    void *partTable = SetN64_GetPackSection(resourceHeader, 2);
    R_CaptureMaterialUntextured();
    R_CaptureMaterialPrim(0, 0, 0, alpha & 255);
    R_CaptureMaterialCombine(25);
    R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00104E50);
    for (s32 i = 0; i < *(s32 *)partTable; ++i) {
        void *part = SetN64_GetPackSection(partTable, i);
        R_CaptureDrawPart(GUEST_GET(g_displayListCursor, const void *), part, matrix, segment ? 0u : 1u, false, GUEST_PTR(textureAddress, void *));
    }
    Geometry_InvalidateMaterialKeys();
}
