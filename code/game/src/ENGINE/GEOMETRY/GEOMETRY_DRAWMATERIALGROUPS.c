#include <stdlib.h>

#include "include_asm.h"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "abi.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "TYPES.H"
#include "SCENE/CACHE_REQUESTRESOURCE.H"
#include "RENDER/GETPACKSECTION.H"
#include "RENDER/GEOMETRY_DRAWPARTS.H"
#include "PORT/GAME_FAIL.H"
#include "assets/pack_model.h"
#include "ENGINE/GEOMETRY/GEOMETRY_DRAWMATERIALGROUPS.H"
extern void Cache_MarkResourceInUse(s32 heap, void **resource);
void Cache_UnlockResource(void *, void *);
void **Cache_RequestWordCountedResource(s32, void **, s32, const void *, s32);
int GetDirectoryEntry(int *, int, int);
s32 LocatePackSection(void *, s32, s32, s32 *);
extern s32 Scene_FindIndexedModelObject(const Shared_World *world, s32 resourceKey);

/** One queued model draw: the model key, its placement, its light record, its vertex light and its texture variation. */
typedef struct QueuedDraw {
    uint32_t key;
    const void *matrix;
    int bones;
    const void *lights;
    struct LitModel *lit;
    int8_t variation; /* the game queues it as one signed byte */
    bool level;       /* a placed level prop */
    uint64_t caster;  /* the body the model belongs to, or 0 */
    uint32_t bake;    /* its piece of the baked light, or 0 */
    float step[3];    /* how far it moved since the frame before */
    GeometryPoseName pose; /* whose poses it shows */
} QueuedDraw;

static QueuedDraw *s_queue;
static size_t s_queue_count;
static size_t s_queue_capacity;

/**
 * Empties the model queue.
 */
void Geometry_QueueReset(void) { s_queue_count = 0; }

/**
 * Queues one model draw for the next flush.
 * @param key Cartridge source key of a loaded model.
 * @param matrix Packed matrix record, or the bone records when segment is non zero.
 * @param segment Non zero when matrix is the array of bone records.
 * @param lights Light record or null.
 * @param lit Light of the placed model, which lives to the flush, or null.
 * @param variation Texture variation: from 0 up, or R_VARIATION_CYCLE or GEOMETRY_VARIATION_FLICKER.
 * @param level True for a placed level prop, welded to the level lattice.
 * @param caster The body the model belongs to, which casts one shadow, or 0 to cast none.
 * @param bake Its piece of the level's baked light, counted from 1, or 0 for none.
 */
void Geometry_QueueKey(uint32_t key, const void *matrix, int segment, const void *lights, struct LitModel *lit,
                       int32_t variation, bool level, uint64_t caster, uint32_t bake) {
    /* A draw without a placement draws nothing, as Geometry_DrawModelResource has it. */
    if (matrix == NULL)
        return;
    if (s_queue_count == s_queue_capacity) {
        const size_t grown = s_queue_capacity ? s_queue_capacity * 2u : 64u;
        QueuedDraw *moved = realloc(s_queue, grown * sizeof *moved);
        if (moved == 0)
            G_Fatal("Geometry_QueueKey: out of memory for %zu queued models", grown);
        s_queue = moved;
        s_queue_capacity = grown;
    }
    QueuedDraw *const queued = &s_queue[s_queue_count++];
    *queued = (QueuedDraw){.key = key, .matrix = matrix, .bones = segment, .lights = lights, .lit = lit,
                           .variation = (int8_t)variation, .level = level, .caster = caster, .bake = bake};
    Geometry_StepGet(queued->step);
    Geometry_PoseNameGet(&queued->pose);
}

/**
 * Draws the queued models: every opaque part first, then every intensity part, then every translucent part, and
 * empties the queue.
 */
void Geometry_DrawMaterialGroups(void) {
    GeometryPoseName flushing;
    Geometry_PoseNameGet(&flushing);
    for (int sweep = 0; sweep < 3; ++sweep) {
        for (size_t i = 0; i < s_queue_count; ++i) {
            const QueuedDraw *q = &s_queue[i];
            GeometryDraw draw = {.matrix = q->matrix, .bones = q->bones != 0, .lights = q->lights, .lit = q->lit,
                                 .variation = q->variation, .level = q->level, .caster = q->caster, .bake = q->bake,
                                 .solid = q->pose.solid};
            Geometry_BlendCurrent(&draw);
            Geometry_StepSet(q->step);
            Geometry_PoseNameSet(&q->pose);
            Geometry_DrawKeySweep(q->key, &draw, sweep, 0, 0);
        }
    }
    Geometry_StepSet(NULL);
    Geometry_PoseNameSet(&flushing);
    s_queue_count = 0;
}

bool Geometry_QueuedExtent(float low[3], float high[3]) {
    if (s_queue_count == 0)
        return false;
    const Pack_Model *pack = Geometry_ModelPack(s_queue[s_queue_count - 1].key);
    if (pack->vertex_count == 0)
        return false;
    for (int axis = 0; axis < 3; ++axis) {
        low[axis] = high[axis] = pack->vertices[0].position[axis];
        for (uint32_t i = 1; i < pack->vertex_count; ++i) {
            const float at = pack->vertices[i].position[axis];
            low[axis] = at < low[axis] ? at : low[axis];
            high[axis] = at > high[axis] ? at : high[axis];
        }
    }
    return true;
}

void Geometry_ModelKeyRegisterIndexedVariant(uint32_t key, int32_t resource_key, uint32_t variant_index) {
    const s32 objectIndex = Scene_FindIndexedModelObject(&g_world, resource_key);
    if (objectIndex < 0)
        G_Fatal("Geometry_ModelKeyRegisterIndexedVariant: resource key %d has no world object index", resource_key);
    Geometry_ModelKeyRegisterVariant(key, (uint32_t)objectIndex, variant_index);
}

void Geometry_ModelKeyRegisterIndexedResource(uint32_t key, int32_t resource_key) {
    Geometry_ModelKeyRegisterIndexedVariant(key, resource_key, 0u);
}

/**
 * Finds the model resource of an object index and variant and registers its key.
 * @param modelIndex The object index.
 * @param textures The variant, counted on past the last one from the first.
 * @param direct Non zero to load it at once.
 * @return The resource, locked, or null while it is not there.
 */
static s32 **request_model(s32 modelIndex, s32 textures, s32 direct) {
    s32 *modelVariantTable;
    s32 modelResourceSize;
    s32 **objectIndexResource;
    s32 modelResourceKey;
    s32 directoryEntryResult;
    void **modelIndexResource;
    s32 modelVariantCount;
    objectIndexResource = (s32 **)Cache_RequestResource(0, (u32)modelIndex, (u32)modelIndex, 24, 0, 0, 0, s_simpObjectIndexText, 1);
    if (objectIndexResource == 0)
        return NULL;
    directoryEntryResult = GetDirectoryEntry(((s32 *)(*(void * *)objectIndexResource)), modelIndex, 1);
    Cache_UnlockResource(0, (void *)objectIndexResource);
    modelIndexResource = Cache_RequestWordCountedResource(0, (void **) &modelVariantTable, directoryEntryResult, &s_simpModelsIndexText, 1);
    if (modelIndexResource == 0)
        return NULL;
    modelVariantCount = *modelVariantTable;
    if (modelVariantCount <= 0 || textures < 0)
        G_Fatal("Geometry_QueueModelById: model %d has %d variants, asked for %d", modelIndex, modelVariantCount, textures);
    const uint32_t variantIndex = (uint32_t)(textures % modelVariantCount);
    modelResourceKey = LocatePackSection(modelVariantTable, directoryEntryResult, (s32)variantIndex, &modelResourceSize);
    Cache_UnlockResource(0, (void *)modelIndexResource);
    Geometry_ModelKeyRegisterIndexedVariant((uint32_t)modelResourceKey, modelIndex, variantIndex);
    return (s32 **)Cache_RequestResource(0, (u32)modelResourceKey,(u32)modelResourceKey, (u32)modelResourceSize, 0, 0, (void *)&Geometry_ExpandModelWithSentinel, s_simpModelText, (u32)direct);
}

const Pack_Model *Geometry_DirectModel(s32 modelIndex) {
    s32 **resource = request_model(modelIndex, 0, 1);
    if (resource == NULL)
        return NULL;
    const Pack_Model *model = Geometry_ModelPack(Geometry_ModelBlockKey(*resource));
    Cache_UnlockResource(0, (void *)resource);
    return model;
}

/**
 * Queues a model by object index in the given texture variation.
 */
void Geometry_QueueModelById(s32 modelIndex, void *matrix, void *lights, s32 textures, s32 variation, s32 direct) {
    s32 **resource = request_model(modelIndex, textures, direct);
    if (resource != 0) {
        /* A model that is asked for directly is a sign, a shield or a picture of the menu and no body of the level, so it casts nothing there. */
        Geometry_QueueKey(Geometry_ModelBlockKey(*resource), matrix, 0, lights, NULL, variation, false,
                          direct != 0 ? 0 : (uint64_t)(uintptr_t)matrix, 0);
        Cache_UnlockResource(0, (void *)resource);
    }
}
