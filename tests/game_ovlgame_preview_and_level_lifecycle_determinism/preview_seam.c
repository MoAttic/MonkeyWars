/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The engine under the two preview units: matrices, the cache, the actor and the draw queue. No
 * game header is read here, so a vector is three floats and a record is a pointer. What the units
 * hand to the engine goes into the test's digest. */
#include "preview_seam.h"
#include "RENDER/GEOMETRY_DRAWPARTS.H"

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int32_t g_hudReferenceViewportWidth, g_hudReferenceViewportHeight;
int32_t g_geometryFogEffectEnabled, g_gameLoopFrameCount, g_lightingBufferIndex;
float g_frameElapsedTime;
uint32_t g_gameFrameCounter;
int g_defaultCameraSurfaceType = 3;
float g_menuModelPreviewPitchSpeedScale = 0.5f;
float g_menuModelPreviewYawSpeedScale = 0.25f;
float g_menuModelPreviewRollAndRotationScales[4] = {0.125f, 0.5f, 0.25f, 0.0625f};

_Noreturn void G_Fatal(const char *format, ...) {
    va_list args;

    va_start(args, format);
    (void)vfprintf(stderr, format, args);
    va_end(args);
    abort();
}

int R_ViewSet(int player, const float *projection, const float *modelview) {
    Seam_NoteInt(player);
    Seam_NoteBytes(projection, 16 * sizeof(float));
    Seam_NoteBytes(modelview, 16 * sizeof(float));
    return 0;
}

void Graphu64_TransformPoint(const float *matrix, const Vector *in, Vector *out) {
    out->x = in->x * matrix[0] + matrix[12];
    out->y = in->y * matrix[5] + matrix[13];
    out->z = in->z * matrix[10] + matrix[14];
}

void Graphu64_BuildTranslationMatrix(float *matrix, float x, float y, float z) {
    memset(matrix, 0, 16 * sizeof(float));
    matrix[0] = matrix[5] = matrix[10] = matrix[15] = 1.0f;
    matrix[12] = x;
    matrix[13] = y;
    matrix[14] = z;
}

void PitchMatrixLocal(float *matrix, float angle) {
    Seam_NoteFloat(angle);
    matrix[1] = angle;
}

void YawMatrixLocal(float *matrix, float angle) {
    Seam_NoteFloat(angle);
    matrix[2] = angle;
}

void RollMatrixLocal(float *matrix, float angle) {
    Seam_NoteFloat(angle);
    matrix[3] = angle;
}

void ScaleMatrixLocal(float *matrix, float x, float y, float z) {
    matrix[0] *= x;
    matrix[5] *= y;
    matrix[10] *= z;
}

void SwapMatrixUpForward(float *matrix) {
    const float up = matrix[5];

    matrix[5] = matrix[10];
    matrix[10] = up;
}

void Graphu64_ConvertMatrixToFixed(const float *matrix, void *out) {
    memcpy(out, matrix, 16 * sizeof(float));
}

int32_t Scene_GetIndexedModelResource(void *world, int32_t model) {
    (void)world;
    return model * 7 + 1;
}

/** No case here draws a pack model. */
void Geometry_QueueKey(uint32_t key, const void *matrix, int segment, const void *lights, struct LitModel *lit,
                       int32_t variation, bool level, uint64_t caster, uint32_t bake) {
    (void)key;
    (void)matrix;
    (void)segment;
    (void)lights;
    (void)lit;
    (void)variation;
    (void)level;
    (void)caster;
    (void)bake;
}

void Geometry_QueueDirectModel(int32_t resource, void *matrix, void *lighting, int32_t frame,
                               int32_t flags) {
    (void)lighting;
    Seam_NoteInt(resource);
    Seam_NoteBytes(matrix, 16 * sizeof(float));
    Seam_NoteInt(frame);
    Seam_NoteInt(flags);
}

int32_t Model_SetPreviewModel(void *record, int32_t model) {
    Test_SetItemModel(record, model);
    return model;
}

void Model_SetPreviewRenderFlags(void *record, int32_t flags) {
    Test_SetItemFlags(record, flags);
}

void Combine_ConfigurePrimitiveRenderFlags(int32_t flags) {
    Seam_NoteInt(flags);
}

void Geometry_InitializeModelRenderState(void) {}

void Geometry_BeginModelBatch(void) {}

void Geometry_PreviewOwner(const void *owner);
void Geometry_PreviewOwner(const void *owner) {
    (void)owner;
}

void Geometry_FlushModelBatch(void) {}

static int32_t s_cache_active;

int32_t Cache_GetResourceActivityState(void) {
    return s_cache_active;
}

void Cache_SetResourceActivityState(int32_t state) {
    s_cache_active = state;
}

void Gobjinst_RotatePoseMatrixBuffers(void *actor) {
    (void)actor;
}

int32_t Gobjinst_UpdateActorRootDisplacement(void *actor, float frameStep) {
    (void)actor;
    Test_NotePoseStep(frameStep);
    return 0;
}

int32_t Gobjinst_DrawVisibleCachedActor(void *actor, void *view) {
    (void)view;
    Test_NoteDrawnActor(actor);
    return 0;
}

void Gobjinst_InitializeActor(void *actor, int32_t a, int32_t model, int32_t surface,
                              void *definition, int32_t b, void *c, float yaw, Vector world,
                              int32_t d, Vector position, Vector extra) {
    (void)definition;
    (void)c;
    Seam_NoteInt(a);
    Seam_NoteInt(model);
    Seam_NoteInt(surface);
    Seam_NoteInt(b);
    Seam_NoteFloat(yaw);
    Seam_NoteBytes(&world, sizeof world);
    Seam_NoteInt(d);
    Seam_NoteBytes(&position, sizeof position);
    Seam_NoteBytes(&extra, sizeof extra);
    Test_InitActor(actor);
}

void Gobjinst_DispatchActorTypeUpdate(char *actor) {
    (void)actor;
}

void Gobjinst_LoadModel(void *actor, void *directory, int32_t bank, int32_t extra) {
    (void)actor;
    (void)directory;
    Seam_NoteInt(bank);
    Seam_NoteInt(extra);
}

void *Scene_FindActorDefinition(void *world, int32_t id, int32_t kind) {
    (void)world;
    return Test_FindActorDefinition(id, kind);
}

void *Scene_GetActorDefinition(void *world, int index) {
    (void)world;
    return Test_GetModelDefinition(index);
}

/* A locked resource is a handle: a pointer to the pointer to its data. */
static unsigned char s_resource[64];
static void *s_handle = (void *)s_resource;
static int s_locks;

int32_t GetDirectoryEntry(void *directory, int32_t bank, int32_t index) {
    (void)directory;
    return bank * 100 + index;
}

void *Cache_RequestResource(int32_t, uint32_t key, uint32_t, uint32_t, uint32_t, uintptr_t, void *,
                            const char *, uint32_t) {
    /* The second request of a model is for its info, which names the definition of its table row.
     */
    s_resource[28] = (unsigned char)((key - 1u) % 100u);
    s_resource[29] = 0;
    s_locks++;
    return (void *)&s_handle;
}

void Cache_UnlockResource(void *cache, void *resource) {
    (void)cache;
    (void)resource;
    s_locks--;
}

int Seam_Locks(void) {
    return s_locks;
}

int32_t LocatePackSection(void *data, int32_t offset, int32_t section, int32_t *size) {
    (void)data;
    *size = 32;
    return offset + section + 1;
}

void *GetPackSection(void *table, int32_t section) {
    (void)section;
    return table;
}
