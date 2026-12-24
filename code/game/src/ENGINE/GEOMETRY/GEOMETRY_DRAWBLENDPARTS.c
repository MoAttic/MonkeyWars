#include "COMMON/MODEL_RENDER.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "TYPES.H"
#include "RENDER/GEOMETRY_ALTERNATENOOPERATION.H"
#include "RENDER/GETPACKSECTION.H"
#include "COMMON/DISPLAY.H"
#include "COMMON/INTEGERSTATEB0.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "abi.h"
#include "COMMON/MEASUREDRECAT0V1.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJRECAT4V7.H"
#include "SCENE/CACHE_ALLOCATERESOURCEAT.H"
#include "include_asm.h"
#include "RENDER/NATIVE_EFFECT.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"

/** Part filter of the tint and blend draws: only the parts whose mode bits are all set. */
static bool blend_parts(uint32_t mode, uint32_t part, void *context) {
    (void)part;
    (void)context;
    return (mode & GEOMETRY_PART_MODE_MASK) == GEOMETRY_PART_MODE_MASK;
}

/**
 * Draws the blend parts of a model resource in one tint colour with the fill set to the third mode.
 */
void Geometry_DrawTintedModelParts(void **resource, void *unused, void *matrix, s32 segment, void *lights, void *textures, s32 variation, u8 r, u8 g, u8 b, u8 a) {
    const uint8_t prim[4] = {0, 0, 0, a};
    f32 *tint;
    g_menuModelFillEnabled = 3;
    tint = g_menuModelFillColor;
    tint[0] = r;
    tint[1] = g;
    tint[2] = b;
    tint[3] = a;
    Cache_MarkResourceInUse(0, (struct CacheResourceNode *)resource);
    Geometry_DrawResourceParts(resource, matrix, segment, lights, variation, prim, 0, blend_parts, 0);
    g_menuModelFillEnabled = 0;
}
extern void Geometry_ExpandModelCommands(uintptr_t unused, struct CacheResourceBlockView **res, s32 extra, s32 sentinel);

/**
 * Cache decoder of a basic model.
 */
void Geometry_ExpandBasicModel(uintptr_t unused, struct ResourceLoadRequest *loadRequest) {
    void *modelResource = (void *)loadRequest;
    Geometry_ExpandModelCommands(unused, ((struct CacheResourceBlockView **)(uintptr_t)(modelResource)), 0, 0);
}

/**
 * Cache decoder of a model with a sentinel section.
 */
void Geometry_ExpandModelWithSentinel(uintptr_t unused, struct ResourceLoadRequest *loadRequest) {
    void *modelResource = (void *)loadRequest;
    Geometry_ExpandModelCommands(unused, ((struct CacheResourceBlockView **)(uintptr_t)(modelResource)), 0, 1);
}

/**
 * Cache decoder of an extended model.
 */
void Geometry_ExpandExtendedModel(uintptr_t unused, struct ResourceLoadRequest *loadRequest) {
    void *modelResource = (void *)loadRequest;
    Geometry_ExpandModelCommands(unused, ((struct CacheResourceBlockView **)(uintptr_t)(modelResource)), 1, 0);
}

/**
 * An empty function.
 */
void Geometry_AlternateNoOperation(void) {
}

/**
 * An empty function.
 */
void Geometry_NoOperation(void) {
}
extern void Graphu64_BuildScaleMatrix(void *, float, float, float);
extern void GraphU64_PackFixedMatrix(void *, void *);

/**
 * Builds the packed matrix of the initial model scale and resets the effect state.
 */
void Geometry_InitializeModelRenderState(void) {
    char local[64];
    Geometry_InvalidateMaterialKeys();
    Graphu64_BuildScaleMatrix(local, g_geometryInitialScale, g_geometryInitialScale, g_geometryInitialScale);
    GraphU64_PackFixedMatrix(local, &g_geometryInitialScaleMatrix);
}

/**
 * Resets the effect state so the next draw starts from the defaults.
 */
void Geometry_InvalidateMaterialKeys(void) {
    Effect_Begin();
}

/**
 * Starts a model batch by emptying the model queue.
 */
void Geometry_BeginModelBatch(void) {
    Geometry_QueueReset();
}

extern void Geometry_DrawMaterialGroups(void);

/**
 * Draws the model batch and empties the queue.
 */
void Geometry_FlushModelBatch(void) {
    Geometry_DrawMaterialGroups();
}

/**
 * Draws every part of a model resource at once.
 */
void Geometry_DrawModelResource(void **resource, void *matrix, s32 segment, void *lights, struct LitModel *lit, s32 variation) {
    Cache_MarkResourceInUse(0, (struct CacheResourceNode *)resource);
    if (matrix == NULL)
        return;
    GeometryDraw draw = {.matrix = matrix, .bones = segment != 0, .lights = lights, .lit = lit,
                         .variation = variation, .owner = 0};
    Geometry_LookCurrent(&draw, 0, 0);
    for (int sweep = 0; sweep < 3; ++sweep)
        Geometry_DrawKeySweep(Geometry_ModelBlockKey(*resource), &draw, sweep, 0, 0);
}

/**
 * Queues a model resource for the next flush.
 */
void Geometry_QueueModelInstance(void **resource, void *matrix, s32 segment, void *lights, struct LitModel *lit, s32 variation) {
    Geometry_QueueKey(Geometry_ModelBlockKey(*resource), matrix, segment, lights, lit, variation);
}

/**
 * Draws the blend parts of a model resource, the parts whose mode bits are all set.
 */
void Geometry_DrawBlendParts(void **resource, s32 unused, void *matrix, s32 segment, void *lights, void *textures, s32 variation) {
    Cache_MarkResourceInUse(0, (struct CacheResourceNode *)resource);
    Geometry_DrawResourceParts(resource, matrix, segment, lights, variation, 0, 0, blend_parts, 0);
}
extern void Geometry_QueueModelById(s32 modelIndex, void *matrix, void *lights, s32 textures, s32 variation, s32 direct);

/**
 * Queues a model by index and loads it at once.
 */
void Geometry_QueueDirectModel(s32 model, void *matrix, void *lights, s32 textures, s32 variation) {
    Geometry_QueueModelById(model, matrix, lights, textures, variation, 1);
}

/**
 * Queues a model by index and lets the cache load it.
 */
void Geometry_QueueDeferredModel(s32 modelIndex, void *matrix, void *lights, s32 textures, s32 variation) {
    Geometry_QueueModelById(modelIndex, matrix, lights, textures, variation, 0);
}

/**
 * Sets the view effect word.
 */
void Geometry_SetViewEffect(int viewEffect) {
    g_geometryViewEffect = viewEffect;
}

/**
 * Returns the view effect word.
 */
int Geometry_GetViewEffect(void) {
    return g_geometryViewEffect;
}

/**
 * Stores the primitive colour override: the enable byte, red, blue and green as the callers pass them.
 */
void Geometry_SetPrimitiveColorOverride(unsigned char first, unsigned char second,
                   unsigned char third, unsigned char fourth) {
    g_primitiveColorOverrideEnabled = first;
    g_primitiveColorOverrideRed = second;
    g_primitiveColorOverrideGreen = fourth;
    g_primitiveColorOverrideBlue = third;
}

/**
 * Stores the primitive alpha override.
 */
void Geometry_SetPrimitiveAlphaOverride(int enabled, int alpha) {
    g_primitiveAlphaOverrideEnabled = (unsigned char)enabled;
    g_primitiveAlphaOverride = (unsigned char)alpha;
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
