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
#include "RENDER/GETPACKSECTION.H"
extern void * g_displayListCursor;
extern s32 Geometry_SetupMaterial(void *material, s32 pass);
extern s32 Geometry_ApplyMaterialLighting(void *model, void *lights, void *material);
extern void Geometry_SetupIntensityPass(void);
void Cache_LockResource(void *, void *);
void Cache_UnlockResource(void *, void *);
void **Cache_RequestWordCountedResource(s32, void **, s32, void *, s32);
void Geometry_GroupModelInstances(void);
int GetDirectoryEntry(int *, int, int);
s32 LocatePackSection(void *, s32, s32, s32 *);
 /* extern */
extern void * g_modelBatchResource;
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
 NodeGeometryGroupModelInstances *group=((NodeGeometryGroupModelInstances *)(g_opaqueMaterialGroupList)),*deferred=0;
 GeometryModelInstanceEntry *mesh;u16 scaleS,scaleT;
 if(group)do {
  mesh=((GeometryModelInstanceEntry *)(group->head));
  if(mesh && Geometry_SetupMaterial(((void *)(group->source)),(s8)group->key)) {
   scaleT=0;scaleS=0;
   do {
    Geometry_ApplyMaterialLighting(mesh->matrix,mesh->lights,((void *)(group->source)));
    if(mesh->sourceHalfFirst) {
     if(scaleS!=mesh->sourceHalfFirst || scaleT!=mesh->sourceHalfSecond) {
        R_CaptureMaterialScale(mesh->sourceHalfFirst, mesh->sourceHalfSecond);
     }
     scaleS=mesh->sourceHalfFirst;scaleT=mesh->sourceHalfSecond;
    }
    R_CaptureDrawPart(((const void *)(g_displayListCursor)), ((void *)(mesh->data)), mesh->matrix, mesh->segmented ? 0u : 1u, 0, mesh->vertices);
    mesh=((GeometryModelInstanceEntry *)(mesh->next));
   }while(mesh);
   if(((struct ResourceSource *)(group->source))->flags&0x4000) {
    NodeGeometryGroupModelInstances *next=((NodeGeometryGroupModelInstances *)(group->next));((group->next) = (deferred));deferred=group;group=next;
   } else group=((NodeGeometryGroupModelInstances *)(group->next));
  } else group=((NodeGeometryGroupModelInstances *)(group->next));
 }while(group);
 if(deferred) {
  group=deferred;Geometry_SetupIntensityPass();
  do {
   mesh=((GeometryModelInstanceEntry *)(group->head));
   if(mesh) {
    R_CaptureMaterialPrim(0, 0, 0, ((struct ResourceSource *)(group->source))->environmentAlpha);
    do {
     Geometry_ApplyMaterialLighting(mesh->matrix,mesh->lights,((void *)(group->source)));
     R_CaptureDrawPart(((const void *)(g_displayListCursor)), ((void *)(mesh->data)), mesh->matrix, mesh->segmented ? 0u : 1u, 0, mesh->vertices);
     mesh=((GeometryModelInstanceEntry *)(mesh->next));
    }while(mesh);
   }
   group=((NodeGeometryGroupModelInstances *)(group->next));
  }while(group);
 }
 group=((NodeGeometryGroupModelInstances *)(g_translucentMaterialGroupList));
 if(group)do {
  mesh=((GeometryModelInstanceEntry *)(group->head));
  if(mesh && Geometry_SetupMaterial(((void *)(group->source)),(s8)group->key)) {
   scaleT=0;scaleS=0;
   do {
    Geometry_ApplyMaterialLighting(mesh->matrix,mesh->lights,((void *)(group->source)));
    if(mesh->sourceHalfFirst) {
     if(scaleS!=mesh->sourceHalfFirst || scaleT!=mesh->sourceHalfSecond) {
        R_CaptureMaterialScale(mesh->sourceHalfFirst, mesh->sourceHalfSecond);
     }
     scaleS=mesh->sourceHalfFirst;scaleT=mesh->sourceHalfSecond;
    }
    R_CaptureDrawPart(((const void *)(g_displayListCursor)), ((void *)(mesh->data)), mesh->matrix, mesh->segmented ? 0u : 1u, 0, mesh->vertices);
    mesh=((GeometryModelInstanceEntry *)(mesh->next));
   }while(mesh);
  }
  group=((NodeGeometryGroupModelInstances *)(group->next));
 }while(group);
}
void Geometry_QueueModelById(s32 modelIndex, void *matrix, void *lights, s32 textures, s32 pass, s32 direct) {
        s32 *modelVariantTable;
        s32 modelResourceSize;
        s32 **objectIndexResource;
        s32 **resource;
        s32 modelResourceKey;
        s32 directoryEntryResult;
        void **modelIndexResource;
        s32 modelVariantCount;
        s32 instanceCount;
        s8 *packSectionResult;
        QueuedModelInstance *queuedInstance;
        objectIndexResource = Cache_RequestResource(0, modelIndex, modelIndex, 24, 0, 0, 0, &s_simpObjectIndexText, 1);
        if (objectIndexResource != 0) {
                directoryEntryResult = GetDirectoryEntry(((s32 *)(*(void * *)objectIndexResource)), modelIndex, 1);
                Cache_UnlockResource(0, objectIndexResource);
                modelIndexResource = Cache_RequestWordCountedResource(0, (void **) &modelVariantTable, directoryEntryResult, &s_simpModelsIndexText, 1);
                if (modelIndexResource != 0) {
                        modelVariantCount = *modelVariantTable;
                        modelResourceKey = LocatePackSection(modelVariantTable, directoryEntryResult, textures % modelVariantCount, &modelResourceSize);
                        Cache_UnlockResource(0, modelIndexResource);
                        resource = Cache_RequestResource(0, modelResourceKey, modelResourceKey, modelResourceSize, 0, 0, &Geometry_ExpandModelWithSentinel, &s_simpModelText, direct);
                        if (resource != 0) {
                                packSectionResult = GetPackSection(((void *)(*(void * *)resource)), 0);
                                if (((s32 **)(g_modelBatchResource)) != resource || g_modelBatchPass != pass || g_modelInstanceQueueCount == 32) {
                                        Geometry_GroupModelInstances();
                                        if (g_modelBatchResourceCount != 256) {
                                                Cache_LockResource(0, resource);
                                                g_modelBatchResources[g_modelBatchResourceCount] = resource;
                                                g_modelBatchResourceCount += 1;
                                                goto block_11;
                                        }
                                } else {
                                        block_11:
                                        ((g_modelBatchResource) = (resource));
                                        g_modelBatchPass = pass;
                                        instanceCount = g_modelInstanceQueueCount;
                                        queuedInstance = &g_modelInstanceQueue[instanceCount++];
                                        g_modelInstanceQueueCount = instanceCount;
                                        ((queuedInstance->matrix) = (matrix));
                                        queuedInstance->segmented = 0;
                                        ((queuedInstance->lights) = (lights));
                                        ((queuedInstance->vertices) = (packSectionResult));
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
void Geometry_DrawResourceModel(s32 alpha, void **resource, void *matrix,
                     s32 segment, void *unusedLighting, const void *textureAddress, s32 unusedMode) {
    void *resourceHeader = *resource;
    Cache_MarkResourceInUse(0, resource);
    void *partTable = GetPackSection(resourceHeader, 2);
    R_CaptureMaterialUntextured();
    R_CaptureMaterialPrim(0, 0, 0, alpha & 255);
    R_CaptureMaterialCombine(25);
    R_CaptureMaterialRender(g_geometryTranslucentRenderMode, 0x00104E50);
    for (s32 i = 0; i < *(s32 *)partTable; ++i) {
        void *part = GetPackSection(partTable, i);
        R_CaptureDrawPart(((const void *)(g_displayListCursor)), part, matrix, segment ? 0u : 1u, false, textureAddress);
    }
    Geometry_InvalidateMaterialKeys();
}
