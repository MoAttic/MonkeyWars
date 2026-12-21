#include "PORT/STORAGE_VIEW.H"
#include "COMMON/MODEL_RENDER.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "TYPES.H"
#include "RENDER/GEOMETRY_ALTERNATENOOPERATION.H"
#include "RENDER/GETPACKSECTION.H"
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
#include "RSP/GEOMETRY_DRAWBLENDPARTS.H"
/* 8026AC38_5.CPP */
#include "RENDER/NATIVE_MODEL.H"
extern void * g_displayListCursor;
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
    if (Geometry_SetupMaterial(shared, pass) != 0) {
        R_CaptureMaterialRender(0x0C184DD8, 0);
        Geometry_SetCombineMode(1);
        header = ((void *)(*(void * *)resource));
        Cache_MarkResourceInUse(0, resource);
        base = textures;
        if (base == 0) {
            base = GetPackSection(header, 0);
        }
        parts = GetPackSection(header, 2);
        count = *(s32 *)parts;
        for (i = 0; i < count; i++) {
            part = GetPackSection(parts, i);
            material = GetPackSection(part, 0);
            if (i == 0) {
                Geometry_ApplyMaterialLighting(matrix, lights, material);
            }
            if ((((unsigned char *)material)[6] & 0x38) == 0x38 && Geometry_SetupMaterial(material, pass) != 0) {
                R_CaptureDrawPart(((const void *)(g_displayListCursor)), part, matrix, segment ? 0u : 1u, lights != 0, base);
            }
        }
    }
    g_menuModelFillEnabled = 0;
}
extern void Geometry_ExpandModelCommands(uintptr_t unused, struct CacheResourceBlockView **res, s32 extra, s32 sentinel);
void Geometry_ExpandBasicModel(uintptr_t unused, void *modelResource) {
    Geometry_ExpandModelCommands(unused, ((struct CacheResourceBlockView **)(uintptr_t)(modelResource)), 0, 0);
}
void Geometry_ExpandModelWithSentinel(uintptr_t unused, void *modelResource) {
    Geometry_ExpandModelCommands(unused, ((struct CacheResourceBlockView **)(uintptr_t)(modelResource)), 0, 1);
}
void Geometry_ExpandExtendedModel(uintptr_t unused, void *modelResource) {
    Geometry_ExpandModelCommands(unused, ((struct CacheResourceBlockView **)(uintptr_t)(modelResource)), 1, 0);
}
void Geometry_AlternateNoOperation(void) {
}
/* An empty function. */
void Geometry_NoOperation(void) {
}
/* Geometry_InitializeModelRenderState_GeometryDrawblendparts.CPP */
extern void Graphu64_BuildScaleMatrix(void *, float, float, float);
extern void GraphU64_PackFixedMatrix(void *, void *);
extern void * g_modelBatchResource;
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
void Geometry_BeginModelBatch(void) {
    g_modelBatchResource = 0;
    g_modelInstanceQueueCount = 0;
    g_materialGroupCount = 0;
    g_materialInstanceCount = 0;
    g_modelBatchResourceCount = 0;
    ((g_opaqueMaterialGroupList) = (0));
    ((g_opaqueMaterialGroupTree) = (0));
    ((g_translucentMaterialGroupList) = (0));
    ((g_translucentMaterialGroupTree) = (0));
}
void Geometry_FlushModelBatch(void) {
    void *resourceHandle;
    s32 i;
    Geometry_GroupModelInstances();
    i = 0;
    Geometry_DrawMaterialGroups();
    if (g_modelBatchResourceCount > 0) {
        do {
            resourceHandle = g_modelBatchResources[i];
            Cache_MarkResourceInUse(0, ((struct CacheResourceNode *)(uintptr_t)(resourceHandle)));
            Cache_UnlockResource(0, ((struct CacheResourceNode *)(uintptr_t)(resourceHandle)));
            i += 1;
        } while (i < g_modelBatchResourceCount);
    }
}
void Geometry_DrawModelResource(void **resource, void *matrix, s32 segment, void *lights, void *textures, s32 pass) {
    void *header;
    void *base;
    void **parts;
    void *part;
    void *material;
    s32 count;
    s32 i;

    header = ((void *)(*(void * *)resource));
    Cache_MarkResourceInUse(0, resource);
    base = textures;
    if (base == 0) {
        base = GetPackSection(header, 0);
    }
    parts = GetPackSection(header, 2);
    count = *(s32 *)parts;
    for (i = 0; i < count; i++) {
        part = GetPackSection(parts, i);
        material = GetPackSection(part, 0);
        if (i == 0) {
            Geometry_ApplyMaterialLighting(matrix, lights, material);
        }
        if (Geometry_SetupMaterial(material, pass) != 0) {
            R_CaptureDrawPart(((const void *)(g_displayListCursor)), part, matrix, segment ? 0u : 1u, lights != 0, textures);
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
    modelHeader = ((void *)(*(void * *)a));
    vertexBase = e;
    if (vertexBase == 0) {
        vertexBase = GetPackSection(modelHeader, 0);
    }
    if ((((uintptr_t)(g_modelBatchResource)) != ((uintptr_t)(a))) || (g_modelBatchPass != f) || (g_modelInstanceQueueCount == 32)) {
        Geometry_GroupModelInstances();
        if (g_modelBatchResourceCount != 256) {
            Cache_LockResource(0, ((CacheResourceNode *)(((uintptr_t)(a)))));
            countp = &g_modelBatchResourceCount;
            count = *countp;
            g_modelBatchResources[count] = a;
            *countp = count + 1;
            goto block_7;
        }
    } else {
block_7:
        g_modelBatchResource = ((void *)(a));
        g_modelBatchPass = f;
        queue_countp = &g_modelInstanceQueueCount;
        instanceCount = *queue_countp;
        queuedInstance = &g_modelInstanceQueue[instanceCount];
        instanceCount += 1;
        *queue_countp = instanceCount;
        ((queuedInstance->matrix) = (b));
        queuedInstance->segmented = c;
        ((queuedInstance->lights) = (d));
        ((queuedInstance->vertices) = (vertexBase));
    }
}
void Geometry_DrawBlendParts(void **resource, s32 unused, void *matrix, s32 segment, void *lights, void *textures, s32 pass) {
    void *header;
    void *base;
    void **parts;
    void *part;
    void *material;
    s32 count;
    s32 i;

    header = ((void *)(*(void * *)resource));
    Cache_MarkResourceInUse(0, resource);
    base = textures;
    if (base == 0) {
        base = GetPackSection(header, 0);
    }
    parts = GetPackSection(header, 2);
    count = *(s32 *)parts;
    for (i = 0; i < count; i++) {
        part = GetPackSection(parts, i);
        material = GetPackSection(part, 0);
        if (i == 0) {
            Geometry_ApplyMaterialLighting(matrix, lights, material);
        }
        if ((((unsigned char *)material)[6] & 0x38) == 0x38 && Geometry_SetupMaterial(material, pass) != 0) {
            R_CaptureDrawPart(((const void *)(g_displayListCursor)), part, matrix, segment ? 0u : 1u, lights != 0, base);
        }
    }
}
void Geometry_QueueDirectModel(s32 model, void *matrix, void *lights, s32 textures, s32 pass) {
    Geometry_QueueModelById(model, matrix, lights, textures, pass, 1);
}
void Geometry_QueueDeferredModel(s32 modelIndex, void *matrix, void *lights, s32 textures, s32 pass) {
    Geometry_QueueModelById(modelIndex, matrix, lights, textures, pass, 0);
}
void Geometry_DrawWithMaterialOverride(void *shared, s32 mode, void **resource, void *matrix, s32 segment, void *lights, void *textures, s32 pass) {
    void *header;
    void *base;
    void **parts;
    void *part;
    void *material;
    s32 count;
    s32 i;

    if (Geometry_SetupMaterial(shared, pass) == 0) {
        return;
    }
    if (mode != -1) {
        Geometry_SetModePreset(mode);
    }
    Cache_MarkResourceInUse(0, resource);
    header = ((void *)(*(void * *)resource));
    base = textures;
    if (base == 0) {
        base = GetPackSection(header, 0);
    }
    parts = GetPackSection(header, 2);
    count = *(s32 *)parts;
    for (i = 0; i < count; i++) {
        part = GetPackSection(parts, i);
        material = GetPackSection(part, 0);
        if (i == 0) {
            Geometry_ApplyMaterialLighting(matrix, lights, material);
        }
        {
            R_CaptureDrawPart(((const void *)(g_displayListCursor)), part, matrix, segment ? 0u : 1u, lights != 0, base);
        }
    }
}
void Geometry_UnlockMaterialResources(void **modelResource) {
    void *packSectionResult;
    s32 count;
    s32 i;
    void *rec;
    s32 result;
    packSectionResult = GetPackSection(((void *)(*(void * *)modelResource)), 2);
    count = *(s32 *)packSectionResult;
    for (i = 0; i < count; i++) {
        rec = GetPackSection(GetPackSection(packSectionResult, i), 0);
        if (((ResourceSectionReference *)rec)->resource == 0) {
            continue;
        }
        result = ((uintptr_t)(Textload_RequestTextureVariationSync(&((ResourceSectionReference *)rec)->resource, -1)));
        if (result == 0) {
            continue;
        }
        Cache_UnlockResource(0, ((struct CacheResourceNode *)(uintptr_t)(result)));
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
    packSectionResult = GetPackSection(((void *)(*(void * *)resource)), 2);
    count = *(s32 *)packSectionResult;
    for (i = 0; i < count; i++) {
        rec = GetPackSection(GetPackSection(packSectionResult, i), 0);
        if (((struct ResourceSectionReference *)(rec))->resource == 0) {
            continue;
        }
        Cache_TouchResourceByKey(0, ((struct ResourceSectionReference *)(rec))->resource);
    }
}
void **Geometry_CollectMaterialResources(void **modelResource, s32 variation, void **resourcesOut) {
    void *packSectionResult;
    s32 count;
    s32 i;
    void **out;
    void *rec;
    void *result;
    out = resourcesOut;
    packSectionResult = GetPackSection(((void *)(*(void * *)modelResource)), 2);
    count = *(s32 *)packSectionResult;
    for (i = 0; i < count; i++) {
        rec = GetPackSection(GetPackSection(packSectionResult, i), 0);
        if (((struct ResourceSectionReference *)(rec))->resource == 0) {
            continue;
        }
        result = ((void *)(Textload_RequestTextureVariationSync(&((struct ResourceSectionReference *)(rec))->resource, variation)));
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
/** Initialize the two-word state to minus one and zero. */
void Geometry_ResetDisplayListState(int *state) {
    state[0] = -1;
    state[1] = 0;
}
/** Clear four related global state words. */
void Geometry_ClearMaterialGroups(void) {
    ((g_opaqueMaterialGroupList) = (0));
    ((g_opaqueMaterialGroupTree) = (0));
    ((g_translucentMaterialGroupList) = (0));
    ((g_translucentMaterialGroupTree) = (0));
}
void *Geometry_FindMaterialNodeOrParent(MaterialTreeNode **root, u32 materialKey)
{
  u32 nodeKey;
  MaterialTreeNode *parent;
  MaterialTreeNode *node;
  node = ((MaterialTreeNode *)(*(void * *)root));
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
        node = ((MaterialTreeNode *)(parent->left));
      }
      else
      {
        node = ((MaterialTreeNode *)(parent->right));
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
            ((current->link18) = (node));
            ((node->link1c) = (void *)(uintptr_t)(0));
            ((node->link18) = (void *)(uintptr_t)(0));
            ((node->link14) = (current));
            node->link10 = current->link10;
            if (((uintptr_t)(current->link10))!= 0)
                ((((struct TreeNode *)(current->link10))->link14) = (node));
            ((current->link10) = (node));
            if (((TreeNode *)(*(void * *)root)) == current)
                ((*(void * *)root) = (node));
        } else {
            ((current->link1c) = (node));
            ((node->link1c) = (void *)(uintptr_t)(0));
            ((node->link18) = (void *)(uintptr_t)(0));
            node->link14 = current->link14;
            if (((uintptr_t)(current->link14))!= 0)
                ((((struct TreeNode *)(current->link14))->link10) = (node));
            ((node->link10) = (current));
            ((current->link14) = (node));
        }
    } else {
        ((*(void * *)empty_root) = (node));
        ((*(void * *)root) = (node));
        ((node->link1c) = (void *)(uintptr_t)(0));
        ((node->link18) = (void *)(uintptr_t)(0));
        ((node->link14) = (void *)(uintptr_t)(0));
        ((node->link10) = (void *)(uintptr_t)(0));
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
