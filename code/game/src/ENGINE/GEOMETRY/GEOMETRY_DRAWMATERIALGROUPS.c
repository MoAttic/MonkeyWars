#include "PORT/STORAGE_VIEW.H"
#include "include_asm.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "abi.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "gbi.h"
#include "TYPES.H"
#include "RENDER/GEOMETRY_GROUPMODELINSTANCES.H"
#include "RENDER/GEOMETRY_DRAWMATERIALGROUPS.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/SETN64_GETPACKSECTION.H"

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 14
extern Gfx *g_displayListCursor;
#endif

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

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_modelBatchResource;
#else
#line 38
extern s32 **g_modelBatchResource;
#endif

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

#if __SIZEOF_POINTER__ > 4
/* The batched meshes as native part draws (render/native_model.h, render/native_queue.h). */
extern unsigned long long native_model_submit_list(const void *list, const void *bones, unsigned int bone_count,
                                                   _Bool lit, const void *vertex_base);
extern void native_queue_draw(const void *at, unsigned long long id);
#endif
/* Draws the opaque material groups (deferring the intensity-pass ones), the deferred groups, then the translucent groups.
 * A group's pass is its key's low byte (lb 0x3 of the key word): -1 animates the textures by the frame count. */
void Geometry_DrawMaterialGroups(void) {
#if __SIZEOF_POINTER__ > 4
 NodeGeometryGroupModelInstances *group=GUEST_GET(g_opaqueMaterialGroupList, NodeGeometryGroupModelInstances *),*deferred=0;
#else
#line 53
 NodeGeometryGroupModelInstances *group=g_opaqueMaterialGroupList,*deferred=0;
#endif
 GeometryModelInstanceEntry *mesh;u16 scaleS,scaleT;u32 cmd;
 if(group)do {
#if __SIZEOF_POINTER__ > 4
  mesh=GUEST_GET(group->head, GeometryModelInstanceEntry *);
#else
#line 56
  mesh=group->head;
#endif
#line 57
#if __SIZEOF_POINTER__ > 4
  if(mesh && Geometry_SetupMaterial(GUEST_GET(group->source, void *),(s8)group->key)) {
#else
#line 57
  if(mesh && Geometry_SetupMaterial(group->source,(s8)group->key)) {
#endif
#line 58
   scaleT=0;scaleS=0;
   do {
#if __SIZEOF_POINTER__ > 4
    Geometry_ApplyMaterialLighting(GUEST_PTR(mesh->modelParamFirst, void *),GUEST_PTR(mesh->modelParamSecond, void *),GUEST_GET(group->source, void *));
#else
#line 60
    Geometry_ApplyMaterialLighting((void *)mesh->modelParamFirst,(void *)mesh->modelParamSecond,group->source);
#endif
#line 61
#if __SIZEOF_POINTER__ > 4
    if(mesh->modelParamFourth){gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, ((mesh->modelParamFirst)));}else{gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((mesh->modelParamFirst)), G_MTX_LOAD);}
#else
#line 61
    if(mesh->modelParamFourth){gSPSegment(g_displayListCursor++, 1, ((mesh->modelParamFirst)));}else{gSPMatrix(g_displayListCursor++, ((mesh->modelParamFirst)), G_MTX_LOAD);}
#endif
#if __SIZEOF_POINTER__ > 4
    gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, ((mesh->modelParamThird)));
#else
#line 62
    gSPSegment(g_displayListCursor++, 2, ((mesh->modelParamThird)));
#endif
    if(mesh->sourceHalfFirst) {
     if(scaleS!=mesh->sourceHalfFirst || scaleT!=mesh->sourceHalfSecond) {
#if __SIZEOF_POINTER__ > 4
      if(GUEST_GET(group->source, struct ResourceSource *)->flags&0x2000){gSPTexture(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), mesh->sourceHalfFirst, mesh->sourceHalfSecond, 5, 0, 1);}else{gSPTexture(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), mesh->sourceHalfFirst, mesh->sourceHalfSecond, 0, 0, 1);}
#else
#line 65
      if(group->source->flags&0x2000){gSPTexture(g_displayListCursor++, mesh->sourceHalfFirst, mesh->sourceHalfSecond, 5, 0, 1);}else{gSPTexture(g_displayListCursor++, mesh->sourceHalfFirst, mesh->sourceHalfSecond, 0, 0, 1);}
#endif
#line 66
     }
     scaleS=mesh->sourceHalfFirst;scaleT=mesh->sourceHalfSecond;
    }
#if __SIZEOF_POINTER__ > 4
    { unsigned long long nativeId = native_model_submit_list(GUEST_GET(mesh->data, void *), GUEST_PTR(mesh->modelParamFirst, void *), mesh->modelParamFourth ? 0u : 1u, 0, GUEST_PTR(mesh->modelParamThird, void *)); if (nativeId != 0) { native_queue_draw(GUEST_GET(g_displayListCursor, Gfx *), nativeId); } else { gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), GUEST_GET_WORD(mesh->data)); } }
#else
#line 69
    gSPDisplayList(g_displayListCursor++, ((mesh->data)));
#endif
#line 70
#if __SIZEOF_POINTER__ > 4
    mesh=GUEST_GET(mesh->next, GeometryModelInstanceEntry *);
#else
#line 70
    mesh=mesh->next;
#endif
#line 71
   }while(mesh);
#if __SIZEOF_POINTER__ > 4
   if(GUEST_GET(group->source, struct ResourceSource *)->flags&0x2000) {gDPSetTextureLOD(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TL_TILE);}
#else
#line 72
   if(group->source->flags&0x2000) {gDPSetTextureLOD(g_displayListCursor++, G_TL_TILE);}
#endif
#line 73
#if __SIZEOF_POINTER__ > 4
   if(GUEST_GET(group->source, struct ResourceSource *)->flags&0x4000) {
#else
#line 73
   if(group->source->flags&0x4000) {
#endif
#line 74
#if __SIZEOF_POINTER__ > 4
    NodeGeometryGroupModelInstances *next=GUEST_GET(group->next, NodeGeometryGroupModelInstances *);GUEST_SET(group->next, deferred);deferred=group;group=next;
#else
#line 74
    NodeGeometryGroupModelInstances *next=group->next;group->next=deferred;deferred=group;group=next;
#endif
#line 75
#if __SIZEOF_POINTER__ > 4
   } else group=GUEST_GET(group->next, NodeGeometryGroupModelInstances *);
#else
#line 75
   } else group=group->next;
#endif
#line 76
#if __SIZEOF_POINTER__ > 4
  } else group=GUEST_GET(group->next, NodeGeometryGroupModelInstances *);
#else
#line 76
  } else group=group->next;
#endif
#line 77
 }while(group);
 if(deferred) {
  group=deferred;Geometry_SetupIntensityPass();
  do {
#if __SIZEOF_POINTER__ > 4
   mesh=GUEST_GET(group->head, GeometryModelInstanceEntry *);
#else
#line 81
   mesh=group->head;
#endif
#line 82
   if(mesh) {
#if __SIZEOF_POINTER__ > 4
    gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, 0, 0, GUEST_GET(group->source, struct ResourceSource *)->environmentAlpha);
#else
#line 83
    gDPSetPrimColor(g_displayListCursor++, 0, 0, 0, 0, 0, group->source->environmentAlpha);
#endif
#line 84
    do {
#if __SIZEOF_POINTER__ > 4
     Geometry_ApplyMaterialLighting(GUEST_PTR(mesh->modelParamFirst, void *),GUEST_PTR(mesh->modelParamSecond, void *),GUEST_GET(group->source, void *));
#else
#line 85
     Geometry_ApplyMaterialLighting((void *)mesh->modelParamFirst,(void *)mesh->modelParamSecond,group->source);
#endif
#line 86
#if __SIZEOF_POINTER__ > 4
     if(mesh->modelParamFourth){gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, ((mesh->modelParamFirst)));}else{gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((mesh->modelParamFirst)), G_MTX_LOAD);}
#else
#line 86
     if(mesh->modelParamFourth){gSPSegment(g_displayListCursor++, 1, ((mesh->modelParamFirst)));}else{gSPMatrix(g_displayListCursor++, ((mesh->modelParamFirst)), G_MTX_LOAD);}
#endif
#if __SIZEOF_POINTER__ > 4
     gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, ((mesh->modelParamThird)));
#else
#line 87
     gSPSegment(g_displayListCursor++, 2, ((mesh->modelParamThird)));
#endif
#if __SIZEOF_POINTER__ > 4
     { unsigned long long nativeId = native_model_submit_list(GUEST_GET(mesh->data, void *), GUEST_PTR(mesh->modelParamFirst, void *), mesh->modelParamFourth ? 0u : 1u, 0, GUEST_PTR(mesh->modelParamThird, void *)); if (nativeId != 0) { native_queue_draw(GUEST_GET(g_displayListCursor, Gfx *), nativeId); } else { gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), GUEST_GET_WORD(mesh->data)); } }
#else
#line 88
     gSPDisplayList(g_displayListCursor++, ((mesh->data)));
#endif
#line 89
#if __SIZEOF_POINTER__ > 4
     mesh=GUEST_GET(mesh->next, GeometryModelInstanceEntry *);
#else
#line 89
     mesh=mesh->next;
#endif
#line 90
    }while(mesh);
   }
#if __SIZEOF_POINTER__ > 4
   group=GUEST_GET(group->next, NodeGeometryGroupModelInstances *);
#else
#line 92
   group=group->next;
#endif
#line 93
  }while(group);
 }
#if __SIZEOF_POINTER__ > 4
 group=GUEST_GET(g_translucentMaterialGroupList, NodeGeometryGroupModelInstances *);
#else
#line 95
 group=g_translucentMaterialGroupList;
#endif
 if(group)do {
#if __SIZEOF_POINTER__ > 4
  mesh=GUEST_GET(group->head, GeometryModelInstanceEntry *);
#else
#line 97
  mesh=group->head;
#endif
#line 98
#if __SIZEOF_POINTER__ > 4
  if(mesh && Geometry_SetupMaterial(GUEST_GET(group->source, void *),(s8)group->key)) {
#else
#line 98
  if(mesh && Geometry_SetupMaterial(group->source,(s8)group->key)) {
#endif
#line 99
   scaleT=0;scaleS=0;
   do {
#if __SIZEOF_POINTER__ > 4
    Geometry_ApplyMaterialLighting(GUEST_PTR(mesh->modelParamFirst, void *),GUEST_PTR(mesh->modelParamSecond, void *),GUEST_GET(group->source, void *));
#else
#line 101
    Geometry_ApplyMaterialLighting((void *)mesh->modelParamFirst,(void *)mesh->modelParamSecond,group->source);
#endif
#line 102
#if __SIZEOF_POINTER__ > 4
    if(mesh->modelParamFourth){gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, ((mesh->modelParamFirst)));}else{gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ((mesh->modelParamFirst)), G_MTX_LOAD);}
#else
#line 102
    if(mesh->modelParamFourth){gSPSegment(g_displayListCursor++, 1, ((mesh->modelParamFirst)));}else{gSPMatrix(g_displayListCursor++, ((mesh->modelParamFirst)), G_MTX_LOAD);}
#endif
#if __SIZEOF_POINTER__ > 4
    gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, ((mesh->modelParamThird)));
#else
#line 103
    gSPSegment(g_displayListCursor++, 2, ((mesh->modelParamThird)));
#endif
    if(mesh->sourceHalfFirst) {
     if(scaleS!=mesh->sourceHalfFirst || scaleT!=mesh->sourceHalfSecond) {
#if __SIZEOF_POINTER__ > 4
      if(GUEST_GET(group->source, struct ResourceSource *)->flags&0x2000){gSPTexture(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), mesh->sourceHalfFirst, mesh->sourceHalfSecond, 5, 0, 1);}else{gSPTexture(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), mesh->sourceHalfFirst, mesh->sourceHalfSecond, 0, 0, 1);}
#else
#line 106
      if(group->source->flags&0x2000){gSPTexture(g_displayListCursor++, mesh->sourceHalfFirst, mesh->sourceHalfSecond, 5, 0, 1);}else{gSPTexture(g_displayListCursor++, mesh->sourceHalfFirst, mesh->sourceHalfSecond, 0, 0, 1);}
#endif
#line 107
     }
     scaleS=mesh->sourceHalfFirst;scaleT=mesh->sourceHalfSecond;
    }
#if __SIZEOF_POINTER__ > 4
    { unsigned long long nativeId = native_model_submit_list(GUEST_GET(mesh->data, void *), GUEST_PTR(mesh->modelParamFirst, void *), mesh->modelParamFourth ? 0u : 1u, 0, GUEST_PTR(mesh->modelParamThird, void *)); if (nativeId != 0) { native_queue_draw(GUEST_GET(g_displayListCursor, Gfx *), nativeId); } else { gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), GUEST_GET_WORD(mesh->data)); } }
#else
#line 110
    gSPDisplayList(g_displayListCursor++, ((mesh->data)));
#endif
#line 111
#if __SIZEOF_POINTER__ > 4
    mesh=GUEST_GET(mesh->next, GeometryModelInstanceEntry *);
#else
#line 111
    mesh=mesh->next;
#endif
#line 112
   }while(mesh);
#if __SIZEOF_POINTER__ > 4
   if(GUEST_GET(group->source, struct ResourceSource *)->flags&0x2000){gDPSetTextureLOD(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TL_TILE);}
#else
#line 113
   if(group->source->flags&0x2000){gDPSetTextureLOD(g_displayListCursor++, G_TL_TILE);}
#endif
#line 114
  }
#if __SIZEOF_POINTER__ > 4
  group=GUEST_GET(group->next, NodeGeometryGroupModelInstances *);
#else
#line 115
  group=group->next;
#endif
#line 116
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
#if __SIZEOF_POINTER__ > 4
                directoryEntryResult = SetN64_GetDirectoryEntry(GUEST_GET(*(N64cGuestPtr *)objectIndexResource, s32 *), modelIndex, 1);
#else
#line 134
                directoryEntryResult = SetN64_GetDirectoryEntry(*objectIndexResource, modelIndex, 1);
#endif
#line 135
                Cache_UnlockResource(0, objectIndexResource);
#if __SIZEOF_POINTER__ > 4
                modelIndexResource = GUEST_WORD(s32, Cache_RequestWordCountedResource(0, (void **) &modelVariantTable, directoryEntryResult, &s_simpModelsIndexText, 1));
#else
#line 136
                modelIndexResource = GUEST_WORD(int, Cache_RequestWordCountedResource(0, (void **) &modelVariantTable, directoryEntryResult, &s_simpModelsIndexText, 1));
#endif
#line 137
                if (modelIndexResource != 0) {
                        modelVariantCount = *modelVariantTable;
#if __SIZEOF_POINTER__ > 4
                        modelResourceKey = SetN64_LocatePackSection(modelVariantTable, directoryEntryResult, textures % modelVariantCount, &modelResourceSize);
                        Cache_UnlockResource(0, GUEST_PTR(modelIndexResource, void *));
#else
#line 139
                        modelResourceKey = SetN64_LocatePackSection(GUEST_PTR(modelVariantTable, void *), directoryEntryResult, textures % modelVariantCount, &modelResourceSize);
                        Cache_UnlockResource(0, (void *) modelIndexResource);
#endif
#line 141
                        resource = Cache_RequestResource(0, modelResourceKey, modelResourceKey, modelResourceSize, 0, 0, &g_simpleModelResourceCallbackAddress, &s_simpModelText, direct);
                        if (resource != 0) {
#if __SIZEOF_POINTER__ > 4
                                packSectionResult = SetN64_GetPackSection(GUEST_GET(*(N64cGuestPtr *)resource, void *), 0);
#else
#line 143
                                packSectionResult = SetN64_GetPackSection(*resource, 0);
#endif
#line 144
#if __SIZEOF_POINTER__ > 4
                                if (GUEST_GET(g_modelBatchResource, s32 **) != resource || g_modelBatchPass != pass || g_modelInstanceQueueCount == 32) {
#else
#line 144
                                if (g_modelBatchResource != resource || g_modelBatchPass != pass || g_modelInstanceQueueCount == 32) {
#endif
                                        Geometry_GroupModelInstances();
                                        if (g_modelBatchResourceCount != 256) {
                                                Cache_LockResource(0, resource);
#if __SIZEOF_POINTER__ > 4
                                                g_modelBatchResources[g_modelBatchResourceCount] = GUEST_WORD(s32, resource);
#else
#line 148
                                                g_modelBatchResources[g_modelBatchResourceCount] = GUEST_WORD(int, resource);
#endif
#line 149
                                                g_modelBatchResourceCount += 1;
                                                goto block_11;
                                        }
                                } else {
                                        block_11:
#if __SIZEOF_POINTER__ > 4
                                        GUEST_SET(g_modelBatchResource, resource);
#else
#line 154
                                        g_modelBatchResource = resource;
#endif

                                        g_modelBatchPass = pass;
                                        instanceCount = g_modelInstanceQueueCount;
                                        queuedInstance = &g_modelInstanceQueue[instanceCount++];
                                        g_modelInstanceQueueCount = instanceCount;
#if __SIZEOF_POINTER__ > 4
                                        GUEST_SET(queuedInstance->matrix, matrix);
#else
#line 160
                                        queuedInstance->matrix = matrix;
#endif
#line 161
                                        queuedInstance->segmented = 0;
#if __SIZEOF_POINTER__ > 4
                                        GUEST_SET(queuedInstance->lights, lights);
#else
#line 162
                                        queuedInstance->lights = lights;
#endif
#line 163
#if __SIZEOF_POINTER__ > 4
                                        GUEST_SET(queuedInstance->vertices, packSectionResult);
#else
#line 163
                                        queuedInstance->vertices = packSectionResult;
#endif
#line 164
                                }
                                Cache_UnlockResource(0, resource);
                        }
                }
        }
}

#include "COMMON/GFX.H"

#include "COMMON/DISPLAY.H"

#include "COMMON/LONE/GEOMETRY_EFFECT_GEOMETRY_MODE.H"
extern void Cache_MarkResourceInUse(s32, void **);

/* Draws a pack resource model as a translucent decal: skips when fewer than 3000 display-list commands are
 * left, loads the matrix (or segment 1), points segment 2 at the textures (the sixth argument overrides the
 * texture section of the pack), sets a primitive-alpha combine with the fog render mode bits and the global
 * geometry mode, then emits the display list of each part; the cached texture and combine states are
 * invalidated before and after. The fifth and seventh arguments are unused. */
void Geometry_DrawResourceModel(s32 alpha, s32 resource, void *matrix,
                     s32 segment, void *unusedLighting, s32 textureAddress, s32 unusedMode) {
    void *resourceHeader;
    void *textures;
    void *partTable;
    void *partHeader;
    void *displayList;
    Gfx *syncCommand;
    u32 geometryMode;
    s32 partCount;
    s32 partIndex;
    s32 opacity = alpha;

#if __SIZEOF_POINTER__ > 4
    if (g_displayListCapacityUsRev1 - ((GUEST_WORD(u32, GUEST_GET(g_displayListCursor, Gfx *)) - (u32)GUEST_GET(g_gameSession.ring.current, Frame *)->commands) >> 3) < 3000U) {
        return;
    }
    resourceHeader = GUEST_GET(*GUEST_PTR(resource, N64cGuestPtr *), void *);
    Cache_MarkResourceInUse(0, GUEST_PTR(resource, void **));
#else
#line 196
    if (g_displayListCapacityUsRev1 - (((u32)g_displayListCursor - (u32)g_gameSession.ring.current->commands) >> 3) < 3000U) {
        return;
    }
    resourceHeader = *(void **)resource;
    Cache_MarkResourceInUse(0, (void **)resource);
#endif
#line 201
    if (segment != 0) {
#if __SIZEOF_POINTER__ > 4
        gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, matrix);
#else
#line 202
        gSPSegment(g_displayListCursor++, 1, matrix);
#endif
    } else {
#if __SIZEOF_POINTER__ > 4
        gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), matrix, G_MTX_LOAD);
#else
#line 204
        gSPMatrix(g_displayListCursor++, matrix, G_MTX_LOAD);
#endif
    }
#if __SIZEOF_POINTER__ > 4
    textures = GUEST_PTR(textureAddress, void *);
#else
#line 206
    textures = (void *)textureAddress;
#endif
#line 207
    if (textures == 0) {
        textures = SetN64_GetPackSection(resourceHeader, 0);
    }
#if __SIZEOF_POINTER__ > 4
    gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, GUEST_WORD(u32, textures));
#else
#line 210
    gSPSegment(g_displayListCursor++, 2, (u32)textures);
#endif
#line 211
    partTable = SetN64_GetPackSection(resourceHeader, 2);
    g_geometryPreviousModePreset = -1;
    g_geometryPreviousCombineMode = -1;
#if __SIZEOF_POINTER__ > 4
    syncCommand = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 214
    syncCommand = g_displayListCursor++;
#endif
    geometryMode = g_geometryEffectGeometryMode;
    partCount = *(s32 *)partTable;
    gDPPipeSync(syncCommand);
#if __SIZEOF_POINTER__ > 4
    gDPSetTextureLUT(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_TT_NONE);
#else
#line 218
    gDPSetTextureLUT(g_displayListCursor++, G_TT_NONE);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPTextureL(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x8000, 0x8000, 0, 0xFF, G_TX_RENDERTILE, G_ON);
#else
#line 219
    gSPTextureL(g_displayListCursor++, 0x8000, 0x8000, 0, 0xFF, G_TX_RENDERTILE, G_ON);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, 0, 0, opacity & 0xFF);
#else
#line 220
    gDPSetPrimColor(g_displayListCursor++, 0, 0, 0, 0, 0, opacity & 0xFF);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetCombineLERP(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE,
                     0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE);
#else
#line 221
    gDPSetCombineLERP(g_displayListCursor++, 0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE,
                     0, 0, 0, PRIMITIVE, 0, 0, 0, PRIMITIVE);
#endif
#if __SIZEOF_POINTER__ > 4
    gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), g_geometryTranslucentRenderMode, G_RM_ZB_XLU_DECAL2);
#else
#line 223
    gDPSetRenderMode(g_displayListCursor++, g_geometryTranslucentRenderMode, G_RM_ZB_XLU_DECAL2);
#endif
#if __SIZEOF_POINTER__ > 4
    gSPGeometryMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_SHADE | G_CULL_BACK | G_FOG |
                    G_LIGHTING | G_TEXTURE_GEN | G_SHADING_SMOOTH, 0);
#else
#line 224
    gSPGeometryMode(g_displayListCursor++, G_SHADE | G_CULL_BACK | G_FOG |
                    G_LIGHTING | G_TEXTURE_GEN | G_SHADING_SMOOTH, 0);
#endif
    geometryMode |= G_CULL_BACK;
#if __SIZEOF_POINTER__ > 4
    gSPGeometryMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, geometryMode);
#else
#line 227
    gSPGeometryMode(g_displayListCursor++, 0, geometryMode);
#endif
    for (partIndex = 0; partIndex < partCount; partIndex++) {
        partHeader = SetN64_GetPackSection(partTable, partIndex);
        SetN64_GetPackSection(partHeader, 0);
        displayList = SetN64_GetPackSection(partHeader, 1);
#if __SIZEOF_POINTER__ > 4
        gSPDisplayList(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), GUEST_WORD(u32, displayList));
#else
#line 232
        gSPDisplayList(g_displayListCursor++, (u32)displayList);
#endif
#line 233
    }
    g_geometryPreviousCombineMode = -1;
    g_geometryPreviousModePreset = -1;
}
