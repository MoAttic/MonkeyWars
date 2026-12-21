#include "PORT/STORAGE_VIEW.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "gbi.h"
#include "TYPES.H"
#include "RENDER/GEOMETRY_ALTERNATENOOPERATION.H"
#include "RENDER/SETN64_GETPACKSECTION.H"
#include "COMMON/DISPLAY.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/LONE/GEOMETRY_EFFECT_GEOMETRY_MODE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "abi.h"
#include "COMMON/MEASUREDRECAT0V1.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJRECAT4V7.H"
#include "RENDER/GEOMETRY_GROUPMODELINSTANCES.H"
#include "RENDER/GEOMETRY_DRAWMATERIALGROUPS.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "include_asm.h"
#include "COMMON/GFX.H"
#include "RSP/GEOMETRY_DRAWBLENDPARTS.H"

/* 8026AC38_5.CPP */
/* Draws the parts of a model resource tinted by an RGBA colour through the shared material g_tintedModelSharedMaterial: sets the tint mode g_menuModelFillEnabled to 3, clears the material's fog colour and sets its flags, records the colour as floats and its alpha on the material, advances the pass modulo 18, and when the frame's command buffer still has 3000 commands free and Geometry_SetupMaterial accepts the material sets the render mode, selects blend 1, registers the resource, loads the matrix (or sets it as segment 1), sets segment 2 to the given texture base or the model's own, sets the lighting on the first part and emits each part whose material blend bits are all set and accepted for the pass, clearing the tint mode afterwards. Adapted from Geometry_DrawBlendParts with the tint setup, the render mode and blend commands and the trailing clear added. */

#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_displayListCursor;
#else
#line 27
extern Gfx *g_displayListCursor;
#endif
#if defined(VERSION_DE)
extern u32 g_displayListCapacityDe;
#elif defined(VERSION_EU)
extern u32 g_displayListCapacityEu;
#elif defined(VERSION_EU_X)
extern u32 g_displayListCapacityEuX;
#elif defined(VERSION_US)
extern u32 g_displayListCapacityUs;
#elif defined(VERSION_US_REV1)
extern u32 g_displayListCapacityUsRev1;
#endif
extern unsigned char g_tintedModelSharedMaterial[];
#define g_tintedModelSharedMaterial STORAGE_VIEW(g_tintedModelSharedMaterial, SharedModelTintMaterial)

extern s32 Geometry_ApplyMaterialLighting(void *matrix, void *lights, void *material);
extern s32 Geometry_SetupMaterial(void *material, s32 pass);
extern void Geometry_SetCombineMode(u32 mode);

void Geometry_DrawTintedModelParts(void **resource, void *unused, void *matrix, s32 segment, void *lights, void *textures, s32 pass, u8 r, u8 g, u8 b, u8 a) {
    void *header;
    void *base;
    void **parts;
    void *part;
    void *material;
    s32 count;
    s32 i;
    SharedModelTintMaterial *shared;
    f32 *tint;

    shared = &g_tintedModelSharedMaterial;
    g_menuModelFillEnabled = 3;
    shared->fog[0] = 0;
    shared->fog[1] = 0;
    shared->fog[2] = 0;
    shared->flags |= 0x1402;
    tint = g_menuModelFillColor;
    tint[0] = r;
    tint[1] = g;
    tint[2] = b;
    tint[3] = a;
    shared->fog[3] = a;
    pass = (pass + 1) % 18;
#if defined(VERSION_DE)
#if __SIZEOF_POINTER__ > 4
    if (g_displayListCapacityDe - ((u32)GUEST_GET(g_displayListCursor, Gfx *) - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#else
#line 70
    if (g_displayListCapacityDe - ((u32)g_displayListCursor - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#endif
#elif defined(VERSION_EU)
#if __SIZEOF_POINTER__ > 4
    if (g_displayListCapacityEu - ((u32)GUEST_GET(g_displayListCursor, Gfx *) - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#else
#line 72
    if (g_displayListCapacityEu - ((u32)g_displayListCursor - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#endif
#elif defined(VERSION_EU_X)
#if __SIZEOF_POINTER__ > 4
    if (g_displayListCapacityEuX - ((u32)GUEST_GET(g_displayListCursor, Gfx *) - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#else
#line 74
    if (g_displayListCapacityEuX - ((u32)g_displayListCursor - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#endif
#elif defined(VERSION_US)
#if __SIZEOF_POINTER__ > 4
    if (g_displayListCapacityUs - ((u32)GUEST_GET(g_displayListCursor, Gfx *) - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#else
#line 76
    if (g_displayListCapacityUs - ((u32)g_displayListCursor - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#endif
#elif defined(VERSION_US_REV1)
#if __SIZEOF_POINTER__ > 4
    if (g_displayListCapacityUsRev1 - (GUEST_WORD(u32, GUEST_GET(g_displayListCursor, Gfx *)) - GUEST_GET(g_gameSession.ring.current, Frame *)->commands) / sizeof(Gfx) < 3000) {
#else
#line 78
    if (g_displayListCapacityUsRev1 - ((u32)g_displayListCursor - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#endif
#line 79
#endif
        return;
    }
    if (Geometry_SetupMaterial(shared, pass) != 0) {
#if __SIZEOF_POINTER__ > 4
        gDPSetRenderMode(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0x0C184DD8, 0);
#else
#line 83
        gDPSetRenderMode(g_displayListCursor++, 0x0C184DD8, 0);
#endif
        Geometry_SetCombineMode(1);
#if __SIZEOF_POINTER__ > 4
        header = GUEST_GET(*(N64cGuestPtr *)resource, void *);
#else
#line 86
        header = *resource;
#endif
        Cache_MarkResourceInUse(0, resource);
#if __SIZEOF_POINTER__ > 4
        if (segment != 0) gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, matrix) else gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), matrix, G_MTX_LOAD);
#else
#line 87
        if (segment != 0) gSPSegment(g_displayListCursor++, 1, matrix) else gSPMatrix(g_displayListCursor++, matrix, G_MTX_LOAD);
#endif
        base = textures;
        if (base == 0) {
            base = SetN64_GetPackSection(header, 0);
        }
#if __SIZEOF_POINTER__ > 4
        gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, GUEST_WORD(unsigned int, base));
#else
#line 92
        gSPSegment(g_displayListCursor++, 2, (unsigned int)base);
#endif
#line 93
        parts = SetN64_GetPackSection(header, 2);
        count = *(s32 *)parts;
        for (i = 0; i < count; i++) {
            part = SetN64_GetPackSection(parts, i);
            material = SetN64_GetPackSection(part, 0);
            if (i == 0) {
                Geometry_ApplyMaterialLighting(matrix, lights, material);
            }
            if ((((unsigned char *)material)[6] & 0x38) == 0x38 && Geometry_SetupMaterial(material, pass) != 0) {
                Gfx *cmd;
                void *list = SetN64_GetPackSection(part, 1);

#if __SIZEOF_POINTER__ > 4
                cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 105
                cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
                gSPDisplayList(cmd, GUEST_WORD(unsigned int, list));
#else
#line 106
                gSPDisplayList(cmd, (unsigned int)list);
#endif
#line 107
            }
        }
    }
    g_menuModelFillEnabled = 0;
}

extern void Geometry_ExpandModelCommands(s32 unused, struct CacheResourceBlockView **res, s32 extra, s32 sentinel);

void Geometry_ExpandBasicModel(s32 unused, s32 modelResource) {
#if __SIZEOF_POINTER__ > 4
    Geometry_ExpandModelCommands(unused, GUEST_PTR(modelResource, struct CacheResourceBlockView **), 0, 0);
#else
#line 116
    Geometry_ExpandModelCommands(unused, GUEST_PTR(modelResource, void *), 0, 0);
#endif
#line 117
}

void Geometry_ExpandModelWithSentinel(s32 unused, s32 modelResource) {
#if __SIZEOF_POINTER__ > 4
    Geometry_ExpandModelCommands(unused, GUEST_PTR(modelResource, struct CacheResourceBlockView **), 0, 1);
#else
#line 120
    Geometry_ExpandModelCommands(unused, GUEST_PTR(modelResource, void *), 0, 1);
#endif
#line 121
}

void Geometry_ExpandExtendedModel(s32 unused, s32 modelResource) {
#if __SIZEOF_POINTER__ > 4
    Geometry_ExpandModelCommands(unused, GUEST_PTR(modelResource, struct CacheResourceBlockView **), 1, 0);
#else
#line 124
    Geometry_ExpandModelCommands(unused, GUEST_PTR(modelResource, void *), 1, 0);
#endif
#line 125
}

void Geometry_AlternateNoOperation(void) {
}
/* An empty function. */
void Geometry_NoOperation(void) {
}

/* Geometry_InitializeModelRenderState_GeometryDrawblendparts.CPP */
extern void Graphu64_BuildScaleMatrix(void *, float, float, float);

extern void GraphU64_PackFixedMatrix(void *, void *);

extern GUEST_FIELD(void *) g_modelBatchResource;

extern unsigned char g_modelInstanceQueue[];
#define g_modelInstanceQueue STORAGE_VIEW(g_modelInstanceQueue, QueuedModelInstance [])

extern void Cache_LockResource(void *cacheContext, CacheResourceNode *resource);

extern void Geometry_QueueModelById(s32 modelIndex, void *matrix, void *lights, s32 textures, s32 pass, s32 direct);

extern s32 Geometry_SetModePreset(s32 mode);

extern void **Textload_RequestTextureVariationSync(void *resource, s32 variation);

void Geometry_InitializeModelRenderState(void) {
    char local[64];

    Geometry_InvalidateMaterialKeys();
    Graphu64_BuildScaleMatrix(local, g_geometryInitialScale, g_geometryInitialScale, g_geometryInitialScale);
    GraphU64_PackFixedMatrix(local, &g_geometryInitialScaleMatrix);
}

void Geometry_SelectEffectModes(void) {
    if (g_geometryFogEffectEnabled != 0 || g_geometryViewEffect != 0) {
        g_geometryEffectGeometryMode = 0x10000;
        g_geometryOpaqueRenderMode = 0xC4000000;
        g_geometryTranslucentRenderMode = 0xC8000000;
        return;
    }
    g_geometryEffectGeometryMode = 0;
    g_geometryOpaqueRenderMode = 0x0C080000;
    g_geometryTranslucentRenderMode = 0x0C080000;
}

/** Reset two global indices to minus one. */
void Geometry_InvalidateMaterialKeys(void) {
    g_geometryPreviousCombineMode = -1;
    g_geometryPreviousModePreset = -1;
}

void Geometry_SetColorDither(s32 ditherMode) {
#if __SIZEOF_POINTER__ > 4
    if (g_geometryViewEffect == 0) gDPSetColorDither(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), ditherMode) else gDPSetColorDither(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), G_CD_NOISE);
#else
#line 177
    if (g_geometryViewEffect == 0) gDPSetColorDither(g_displayListCursor++, ditherMode) else gDPSetColorDither(g_displayListCursor++, G_CD_NOISE);
#endif
}

void Geometry_BeginModelBatch(void) {
    g_modelBatchResource = 0;
    g_modelInstanceQueueCount = 0;
    g_materialGroupCount = 0;
    g_materialInstanceCount = 0;
    g_modelBatchResourceCount = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_opaqueMaterialGroupList, 0);
#else
#line 186
    g_opaqueMaterialGroupList = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_opaqueMaterialGroupTree, 0);
#else
#line 187
    g_opaqueMaterialGroupTree = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_translucentMaterialGroupList, 0);
#else
#line 188
    g_translucentMaterialGroupList = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_translucentMaterialGroupTree, 0);
#else
#line 189
    g_translucentMaterialGroupTree = 0;
#endif
}

void Geometry_FlushModelBatch(void) {
    s32 resourceHandle;
    s32 i;

    Geometry_GroupModelInstances();
    i = 0;
    Geometry_DrawMaterialGroups();
    if (g_modelBatchResourceCount > 0) {
        do {
            resourceHandle = g_modelBatchResources[i];
#if __SIZEOF_POINTER__ > 4
            Cache_MarkResourceInUse(0, GUEST_PTR(resourceHandle, struct CacheResourceNode *));
            Cache_UnlockResource(0, GUEST_PTR(resourceHandle, struct CacheResourceNode *));
#else
#line 202
            Cache_MarkResourceInUse(0, GUEST_PTR(resourceHandle, void *));
            Cache_UnlockResource(0, GUEST_PTR(resourceHandle, void *));
#endif
#line 204
            i += 1;
        } while (i < g_modelBatchResourceCount);
    }
}

#if __SIZEOF_POINTER__ > 4
extern unsigned long long n64c_native_model_submit_part(const void *expanded, unsigned int part, const void *bones,
                                                        unsigned int bone_count, _Bool lit, const void *vertex_base);
extern void n64c_native_queue_draw(const void *at, unsigned long long id); /* render/native_queue.h */
#endif
void Geometry_DrawModelResource(void **resource, void *matrix, s32 segment, void *lights, void *textures, s32 pass) {
    void *header;
    void *base;
    void **parts;
    void *part;
    void *material;
    s32 count;
    s32 i;

#if __SIZEOF_POINTER__ > 4
    if (g_displayListCapacityUsRev1 - (GUEST_WORD(u32, GUEST_GET(g_displayListCursor, Gfx *)) - (u32)GUEST_GET(g_gameSession.ring.current, Frame *)->commands) / sizeof(Gfx) < 3000) {
#else
#line 218
    if (g_displayListCapacityUsRev1 - ((u32)g_displayListCursor - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#endif
#line 219
        return;
    }
#if __SIZEOF_POINTER__ > 4
    header = GUEST_GET(*(N64cGuestPtr *)resource, void *);
#else
#line 221
    header = *resource;
#endif
    Cache_MarkResourceInUse(0, resource);
#if __SIZEOF_POINTER__ > 4
    if (segment != 0) { gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, matrix); } else { gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), matrix, G_MTX_LOAD); }
#else
#line 223
    if (segment != 0) { gSPSegment(g_displayListCursor++, 1, matrix); } else { gSPMatrix(g_displayListCursor++, matrix, G_MTX_LOAD); }
#endif
    base = textures;
    if (base == 0) {
        base = SetN64_GetPackSection(header, 0);
    }
#if __SIZEOF_POINTER__ > 4
    gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, GUEST_WORD(unsigned int, base));
#else
#line 228
    gSPSegment(g_displayListCursor++, 2, (unsigned int)base);
#endif
#line 229
    parts = SetN64_GetPackSection(header, 2);
    count = *(s32 *)parts;
    for (i = 0; i < count; i++) {
        part = SetN64_GetPackSection(parts, i);
        material = SetN64_GetPackSection(part, 0);
        if (i == 0) {
            Geometry_ApplyMaterialLighting(matrix, lights, material);
        }
        if (Geometry_SetupMaterial(material, pass) != 0) {
            Gfx *cmd;
            void *list = SetN64_GetPackSection(part, 1);

#if __SIZEOF_POINTER__ > 4
            /* the part natively at its list place (render/native_model.h), or its display list call */
            {
                unsigned long long nativeId = n64c_native_model_submit_part(header, (unsigned int)i, matrix,
                                                                            segment != 0 ? 0u : 1u, lights != 0,
                                                                            textures);
                if (nativeId != 0) {
                    n64c_native_queue_draw(GUEST_GET(g_displayListCursor, Gfx *), nativeId);
                    continue;
                }
            }
            cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 241
            cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
            gSPDisplayList(cmd, GUEST_WORD(unsigned int, list));
#else
#line 242
            gSPDisplayList(cmd, (unsigned int)list);
#endif
#line 243
        }
    }
}

void Geometry_QueueModelInstance(void **a, void *b, s32 c, void *d, void *e, s32 f) {
    s32 instanceCount;
    void *vertexBase;
    QueuedModelInstance *queuedInstance;
    void *modelHeader;
    s32 *countp;
    s32 count;
    s32 *queue_countp;

#if __SIZEOF_POINTER__ > 4
    modelHeader = GUEST_GET(*(N64cGuestPtr *)a, void *);
#else
#line 256
    modelHeader = *a;
#endif
    vertexBase = e;
    if (vertexBase == 0) {
        vertexBase = SetN64_GetPackSection(modelHeader, 0);
    }
#if __SIZEOF_POINTER__ > 4
    if ((g_modelBatchResource != GUEST_WORD(s32, a)) || (g_modelBatchPass != f) || (g_modelInstanceQueueCount == 32)) {
        Geometry_GroupModelInstances();
        if (g_modelBatchResourceCount != 256) {
            Cache_LockResource(0, GUEST_PTR(GUEST_WORD(s32, a), CacheResourceNode *));
            countp = &g_modelBatchResourceCount;
            count = *countp;
            g_modelBatchResources[count] = GUEST_WORD(s32, a);
#else
#line 261
    if ((g_modelBatchResource != a) || (g_modelBatchPass != f) || (g_modelInstanceQueueCount == 32)) {
        Geometry_GroupModelInstances();
        if (g_modelBatchResourceCount != 256) {
            Cache_LockResource(0, GUEST_PTR(a, void *));
            countp = &g_modelBatchResourceCount;
            count = *countp;
            g_modelBatchResources[count] = (s32)a;
#endif
#line 268
            *countp = count + 1;
            goto block_7;
        }
    } else {
block_7:
#if __SIZEOF_POINTER__ > 4
        g_modelBatchResource = GUEST_WORD(s32, a);
#else
#line 273
        g_modelBatchResource = a;
#endif
#line 274
        g_modelBatchPass = f;
        queue_countp = &g_modelInstanceQueueCount;
        instanceCount = *queue_countp;
        queuedInstance = &g_modelInstanceQueue[instanceCount];
        instanceCount += 1;
        *queue_countp = instanceCount;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(queuedInstance->matrix, b);
#else
#line 280
        queuedInstance->matrix = b;
#endif
#line 281
        queuedInstance->segmented = c;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(queuedInstance->lights, d);
#else
#line 282
        queuedInstance->lights = d;
#endif
#line 283
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(queuedInstance->vertices, vertexBase);
#else
#line 283
        queuedInstance->vertices = vertexBase;
#endif
#line 284
    }
}

void Geometry_DrawBlendParts(void **resource, s32 unused, s32 matrix, s32 segment, s32 lights, void *textures, s32 pass) {
    void *header;
    void *base;
    void **parts;
    void *part;
    void *material;
    s32 count;
    s32 i;

#if __SIZEOF_POINTER__ > 4
    if (g_displayListCapacityUsRev1 - (GUEST_WORD(u32, GUEST_GET(g_displayListCursor, Gfx *)) - (u32)GUEST_GET(g_gameSession.ring.current, Frame *)->commands) / sizeof(Gfx) < 3000) {
#else
#line 296
    if (g_displayListCapacityUsRev1 - ((u32)g_displayListCursor - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#endif
#line 297
        return;
    }
#if __SIZEOF_POINTER__ > 4
    header = GUEST_GET(*(N64cGuestPtr *)resource, void *);
#else
#line 299
    header = *resource;
#endif
    Cache_MarkResourceInUse(0, resource);
#if __SIZEOF_POINTER__ > 4
    if (segment != 0) { gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, matrix); } else { gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), matrix, G_MTX_LOAD); }
#else
#line 301
    if (segment != 0) { gSPSegment(g_displayListCursor++, 1, matrix); } else { gSPMatrix(g_displayListCursor++, matrix, G_MTX_LOAD); }
#endif
    base = textures;
    if (base == 0) {
        base = SetN64_GetPackSection(header, 0);
    }
#if __SIZEOF_POINTER__ > 4
    gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, GUEST_WORD(unsigned int, base));
#else
#line 306
    gSPSegment(g_displayListCursor++, 2, (unsigned int)base);
#endif
#line 307
    parts = SetN64_GetPackSection(header, 2);
    count = *(s32 *)parts;
    for (i = 0; i < count; i++) {
        part = SetN64_GetPackSection(parts, i);
        material = SetN64_GetPackSection(part, 0);
        if (i == 0) {
            Geometry_ApplyMaterialLighting(GUEST_PTR(matrix, void *), GUEST_PTR(lights, void *), material);
#line 314
        }
        if ((((unsigned char *)material)[6] & 0x38) == 0x38 && Geometry_SetupMaterial(material, pass) != 0) {
            Gfx *cmd;
            void *list = SetN64_GetPackSection(part, 1);

#if __SIZEOF_POINTER__ > 4
            cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 319
            cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
            gSPDisplayList(cmd, GUEST_WORD(unsigned int, list));
#else
#line 320
            gSPDisplayList(cmd, (unsigned int)list);
#endif
#line 321
        }
    }
}

void Geometry_QueueDirectModel(s32 model, void *matrix, void *lights, s32 textures, s32 pass) {
    Geometry_QueueModelById(model, matrix, lights, textures, pass, 1);
}

void Geometry_QueueDeferredModel(s32 modelIndex, void *matrix, void *lights, s32 textures, s32 pass) {
    Geometry_QueueModelById(modelIndex, matrix, lights, textures, pass, 0);
}

void Geometry_DrawWithMaterialOverride(void *shared, s32 mode, void **resource, s32 matrix, s32 segment, s32 lights, void *textures, s32 pass) {
    void *header;
    void *base;
    void **parts;
    void *part;
    void *material;
    s32 count;
    s32 i;

#if __SIZEOF_POINTER__ > 4
    if (g_displayListCapacityUsRev1 - (GUEST_WORD(u32, GUEST_GET(g_displayListCursor, Gfx *)) - (u32)GUEST_GET(g_gameSession.ring.current, Frame *)->commands) / sizeof(Gfx) < 3000) {
#else
#line 342
    if (g_displayListCapacityUsRev1 - ((u32)g_displayListCursor - (u32)g_gameSession.ring.current->commands) / sizeof(Gfx) < 3000) {
#endif
#line 343
        return;
    }
    if (Geometry_SetupMaterial(shared, pass) == 0) {
        return;
    }
#if __SIZEOF_POINTER__ > 4
    if (segment != 0) { gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 1, matrix); } else { gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), matrix, G_MTX_LOAD); }
#else
#line 348
    if (segment != 0) { gSPSegment(g_displayListCursor++, 1, matrix); } else { gSPMatrix(g_displayListCursor++, matrix, G_MTX_LOAD); }
#endif
    if (mode != -1) {
        Geometry_SetModePreset(mode);
    }
    Cache_MarkResourceInUse(0, resource);
#if __SIZEOF_POINTER__ > 4
    header = GUEST_GET(*(N64cGuestPtr *)resource, void *);
#else
#line 354
    header = *resource;
#endif
    base = textures;
    if (base == 0) {
        base = SetN64_GetPackSection(header, 0);
    }
#if __SIZEOF_POINTER__ > 4
    gSPSegment(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 2, GUEST_WORD(unsigned int, base));
#else
#line 358
    gSPSegment(g_displayListCursor++, 2, (unsigned int)base);
#endif
#line 359
    parts = SetN64_GetPackSection(header, 2);
    count = *(s32 *)parts;
    for (i = 0; i < count; i++) {
        part = SetN64_GetPackSection(parts, i);
        material = SetN64_GetPackSection(part, 0);
        if (i == 0) {
            Geometry_ApplyMaterialLighting(GUEST_PTR(matrix, void *), GUEST_PTR(lights, void *), material);
#line 366
        }
        {
            Gfx *cmd;
            void *list = SetN64_GetPackSection(part, 1);

#if __SIZEOF_POINTER__ > 4
            cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 371
            cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
            gSPDisplayList(cmd, GUEST_WORD(unsigned int, list));
#else
#line 372
            gSPDisplayList(cmd, (unsigned int)list);
#endif
#line 373
        }
    }
}

void Geometry_UnlockMaterialResources(void **modelResource) {
    void *packSectionResult;
    s32 count;
    s32 i;
    void *rec;
    s32 result;

#if __SIZEOF_POINTER__ > 4
    packSectionResult = SetN64_GetPackSection(GUEST_GET(*(N64cGuestPtr *)modelResource, void *), 2);
#else
#line 384
    packSectionResult = SetN64_GetPackSection(*modelResource, 2);
#endif
    count = *(s32 *)packSectionResult;
    for (i = 0; i < count; i++) {
        rec = SetN64_GetPackSection(SetN64_GetPackSection(packSectionResult, i), 0);
        if (((ResourceSectionReference *)rec)->resource == 0) {
            continue;
        }
#if __SIZEOF_POINTER__ > 4
        result = GUEST_WORD(s32, Textload_RequestTextureVariationSync(&((ResourceSectionReference *)rec)->resource, -1));
#else
#line 391
        result = GUEST_WORD(int, Textload_RequestTextureVariationSync(&((ResourceSectionReference *)rec)->resource, -1));
#endif
#line 392
        if (result == 0) {
            continue;
        }
#if __SIZEOF_POINTER__ > 4
        Cache_UnlockResource(0, GUEST_PTR(result, struct CacheResourceNode *));
#else
#line 395
        Cache_UnlockResource(0, GUEST_PTR(result, void *));
#endif
#line 396
    }
}

/* 8026AC38_6.CPP */


/* 8026E1F8.CPP */
extern void Cache_TouchResourceByKey(s32 cache, s32 resourceKey);

void Geometry_RefreshMaterialResources(void **resource) {
    void *packSectionResult;
    s32 count;
    s32 i;
    void *rec;

#if __SIZEOF_POINTER__ > 4
    packSectionResult = SetN64_GetPackSection(GUEST_GET(*(N64cGuestPtr *)resource, void *), 2);
#else
#line 411
    packSectionResult = SetN64_GetPackSection(*resource, 2);
#endif
    count = *(s32 *)packSectionResult;
    for (i = 0; i < count; i++) {
        rec = SetN64_GetPackSection(SetN64_GetPackSection(packSectionResult, i), 0);
        if (((struct ResourceSectionReference *)(rec))->resource == 0) {
            continue;
        }
        Cache_TouchResourceByKey(0, ((struct ResourceSectionReference *)(rec))->resource);
    }
}

s32 *Geometry_CollectMaterialResources(void **modelResource, s32 variation, s32 *resourcesOut) {
    void *packSectionResult;
    s32 count;
    s32 i;
    s32 *out;
    void *rec;
    s32 result;

    out = resourcesOut;
#if __SIZEOF_POINTER__ > 4
    packSectionResult = SetN64_GetPackSection(GUEST_GET(*(N64cGuestPtr *)modelResource, void *), 2);
#else
#line 431
    packSectionResult = SetN64_GetPackSection(*modelResource, 2);
#endif
    count = *(s32 *)packSectionResult;
    for (i = 0; i < count; i++) {
        rec = SetN64_GetPackSection(SetN64_GetPackSection(packSectionResult, i), 0);
        if (((struct ResourceSectionReference *)(rec))->resource == 0) {
            continue;
        }
#if __SIZEOF_POINTER__ > 4
        result = GUEST_WORD(s32, Textload_RequestTextureVariationSync(&((struct ResourceSectionReference *)(rec))->resource, variation));
#else
#line 438
        result = GUEST_WORD(int, Textload_RequestTextureVariationSync(&((struct ResourceSectionReference *)(rec))->resource, variation));
#endif
#line 439
        if (result != 0) {
            *out = result;
            out += 1;
        }
    }
    return out;
}

void Geometry_SetViewEffect(int viewEffect) {
    g_geometryViewEffect = viewEffect;
}

/** Return the global word at g_geometryViewEffect. */

int Geometry_GetViewEffect(void) {
    return g_geometryViewEffect;
}

/** Store four bytes in the global color-like value. */

void Geometry_SetPrimitiveColorOverride(unsigned char first, unsigned char second,
                   unsigned char third, unsigned char fourth) {
    g_primitiveColorOverrideEnabled = first;
    g_primitiveColorOverrideRed = second;
    g_primitiveColorOverrideGreen = fourth;
    g_primitiveColorOverrideBlue = third;
}

void Geometry_SetPrimitiveAlphaOverride(int enabled, int alpha) {
    g_primitiveAlphaOverrideEnabled = (unsigned char)enabled;
    g_primitiveAlphaOverride = (unsigned char)alpha;
}

void Geometry_LoadRenderMicrocode(void) {
    Gfx *cmd;

#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 475
    cmd = g_displayListCursor++;
#endif
    gDPFullSync(cmd);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 477
    cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
    gDPHalf1(cmd, GUEST_SYMBOL_VALUE(g_primaryRenderMicrocodeData));
#else
#line 478
    gDPHalf1(cmd, (u32) &g_primaryRenderMicrocodeData);
#endif
#line 479
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 479
    cmd = g_displayListCursor++;
#endif
    gLoadUcode(cmd, GUEST_SYMBOL_VALUE(g_primaryRenderMicrocodeText), 0x800);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 481
    cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
    gSPDisplayList(cmd, GUEST_WORD(u32, &g_cameraViewDisplayListFirst));
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
    gSPDisplayList(cmd, GUEST_WORD(u32, &g_cameraViewDisplayListSecond_de));
#else
#line 482
    gSPDisplayList(cmd, (u32) &g_cameraViewDisplayListFirst);
    cmd = g_displayListCursor++;
    gSPDisplayList(cmd, (u32) &g_cameraViewDisplayListSecond_de);
#endif
#line 485
}

void Geometry_SwitchRenderMicrocode(void) {
    Gfx *cmd;

#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 490
    cmd = g_displayListCursor++;
#endif
    gDPFullSync(cmd);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 492
    cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
    gDPHalf1(cmd, GUEST_SYMBOL_VALUE(g_alternateRenderMicrocodeData));
#else
#line 493
    gDPHalf1(cmd, (u32) &g_alternateRenderMicrocodeData);
#endif
#line 494
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 494
    cmd = g_displayListCursor++;
#endif
    gLoadUcode(cmd, GUEST_SYMBOL_VALUE(g_alternateRenderMicrocodeText), 0x800);
#if __SIZEOF_POINTER__ > 4
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 496
    cmd = g_displayListCursor++;
#endif
#if __SIZEOF_POINTER__ > 4
    gSPDisplayList(cmd, GUEST_WORD(u32, &g_cameraViewDisplayListFirst));
    cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
    gSPDisplayList(cmd, GUEST_WORD(u32, &g_cameraViewDisplayListSecond_de));
#else
#line 497
    gSPDisplayList(cmd, (u32) &g_cameraViewDisplayListFirst);
    cmd = g_displayListCursor++;
    gSPDisplayList(cmd, (u32) &g_cameraViewDisplayListSecond_de);
#endif
#line 500
}

/** Initialize the two-word state to minus one and zero. */
void Geometry_ResetDisplayListState(int *state) {
    state[0] = -1;
    state[1] = 0;
}






/** Clear four related global state words. */
void Geometry_ClearMaterialGroups(void) {
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_opaqueMaterialGroupList, 0);
#else
#line 515
    g_opaqueMaterialGroupList = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_opaqueMaterialGroupTree, 0);
#else
#line 516
    g_opaqueMaterialGroupTree = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_translucentMaterialGroupList, 0);
#else
#line 517
    g_translucentMaterialGroupList = 0;
#endif
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(g_translucentMaterialGroupTree, 0);
#else
#line 518
    g_translucentMaterialGroupTree = 0;
#endif
}

void *Geometry_FindMaterialNodeOrParent(MaterialTreeNode **root, u32 materialKey)
{
  u32 nodeKey;
  MaterialTreeNode *parent;
  MaterialTreeNode *node;
#if __SIZEOF_POINTER__ > 4
  node = GUEST_GET(*(N64cGuestPtr *)root, MaterialTreeNode *);
#else
  node = *root;
#endif
  parent = 0;
  if (node != 0)
  {
    loop_1:
    nodeKey = node->key;

    if (node->key)
    {
      parent = node;
    }
    else
    {
      parent = node;
    }
    if (nodeKey != materialKey)
    {
      if (materialKey < nodeKey)
      {
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(parent->left, MaterialTreeNode *);
#else
#line 545
        node = parent->left;
#endif
#line 546
      }
      else
      {
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(parent->right, MaterialTreeNode *);
#else
#line 549
        node = parent->right;
#endif
#line 550
      }
      if (node == 0)
      {
        goto block_6;
      }
      goto loop_1;
    }
  }
  else
  {
    block_6:
    node = parent;

  }
  return node;
}

/** Insert a node adjacent to the supplied node in an intrusive ordered tree. */
void Geometry_InsertMaterialNode(TreeNode **root, TreeNode **empty_root, TreeNode *node, TreeNode *current) {
    if (current != 0) {
        if (node->key < current->key) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(current->link18, node);
#else
#line 571
            current->link18 = node;
#endif
#line 572
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(node->link1c, 0);
#else
#line 572
            node->link1c = 0;
#endif
#line 573
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(node->link18, 0);
#else
#line 573
            node->link18 = 0;
#endif
#line 574
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(node->link14, current);
#else
#line 574
            node->link14 = current;
#endif
#line 575
            node->link10 = current->link10;
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(current->link10)!= 0)
#else
#line 576
            if (current->link10 != 0)
#endif
#line 577
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(GUEST_GET(current->link10, struct TreeNode *)->link14, node);
#else
#line 577
                current->link10->link14 = node;
#endif
#line 578
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(current->link10, node);
#else
#line 578
            current->link10 = node;
#endif
#line 579
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(*(N64cGuestPtr *)root, TreeNode *) == current)
                GUEST_SET(*(N64cGuestPtr *)root, node);
#else
            if (*root == current)
                *root = node;
#endif
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(current->link1c, node);
#else
#line 582
            current->link1c = node;
#endif
#line 583
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(node->link1c, 0);
#else
#line 583
            node->link1c = 0;
#endif
#line 584
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(node->link18, 0);
#else
#line 584
            node->link18 = 0;
#endif
#line 585
            node->link14 = current->link14;
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(current->link14)!= 0)
#else
#line 586
            if (current->link14 != 0)
#endif
#line 587
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(GUEST_GET(current->link14, struct TreeNode *)->link10, node);
#else
#line 587
                current->link14->link10 = node;
#endif
#line 588
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(node->link10, current);
#else
#line 588
            node->link10 = current;
#endif
#line 589
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(current->link14, node);
#else
#line 589
            current->link14 = node;
#endif
#line 590
        }
    } else {
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(*(N64cGuestPtr *)empty_root, node);
        GUEST_SET(*(N64cGuestPtr *)root, node);
#else
        *empty_root = node;
        *root = node;
#endif
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(node->link1c, 0);
#else
#line 594
        node->link1c = 0;
#endif
#line 595
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(node->link18, 0);
#else
#line 595
        node->link18 = 0;
#endif
#line 596
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(node->link14, 0);
#else
#line 596
        node->link14 = 0;
#endif
#line 597
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(node->link10, 0);
#else
#line 597
        node->link10 = 0;
#endif
#line 598
    }
}

#if defined(VERSION_US)
unsigned int k_GeometryDrawblendpartsEncodedWords[1] = {
    0x41594552,
};
#endif

/* 800C979C.CPP */
#if !(defined(VERSION_US_REV1))
const unsigned int g_geometryInitialModelScale[1] = {
    0x40000000,
};
#endif

#if defined(VERSION_DE)
const float g_geometryMaterialSetupConstantsDe[3] = {
    15.0f, 5.0f, 256.0f,
};
#endif

#if defined(VERSION_DE)
unsigned int k_GeometryDrawblendpartsZeroWords[1] = {
    0x00000000,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/g_geometryInitialModelScaleUsRev1_GeometryDrawblendparts.c */
const float g_geometryInitialModelScaleUsRev1[1] = {
    2.0f,
};
#endif
