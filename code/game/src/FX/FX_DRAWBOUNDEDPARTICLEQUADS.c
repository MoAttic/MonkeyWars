/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Particle quads of impact marks, the per frame upkeep of the effect lists, and the ribbon vertex and segment
 * pools with the samples that feed them.
 */
#include "ENGINE/GRAPHU64_MATH.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/GAME_SESSION.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "abi.h"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
extern Box g_cameraVolumeBounds;
#include "RENDER/NATIVE_EFFECT.H"
#include "COMMON/S1.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/FRUSTUM.H"
#include "COMMON/OBJRECAT18V6.H"
#include "TYPES.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "SYSTEM/TEXTLOAD_RESETTEXTURECACHE.H"
#include "LISTS/LISTS.H"
#include "SYSTEM/LIST.H"
#include "renderer/r_interp.h"
#include "COMMON/RUNTIME_GLOBALS.H"

/* The number of particle quads, the number of surfaces that keep their own marks, and the vertices of one frame buffer. */
enum { FX_MARK_RECORDS = 100, FX_MARK_SURFACES = 10, FX_RIBBON_VERTICES = 300 };

void Fx_UpdateAttachedEffects(void *);
extern void Fx_UpdateTimedCallbacks(void *owner);
extern s32 g_particleQuadDisplayListState;
extern u32 g_lightingBufferIndex;
extern void CopyMatrix(void *, void *);
extern void ScaleMatrixLocal(void *matrix, f32 sx, f32 sy, f32 sz);
extern void Graphu64_ClampMatrixToFixedRange(f32 *matrixComponents);
extern void Fx_AppendRibbonSegment(void *effectSystem, void *ribbon, f32 *local);
extern void Graphu64_ConvertMatrixToFloat(f32 *, PackedMatrixWords *);

/* A colour with its alpha, for the prim of the mark quads. */
typedef struct FxQuadColour {
    u8 red, green, blue, alpha;
} FxQuadColour;

static void BeginParticleQuads(FxQuadColour colour) {
    Effect_Begin();
    Effect_SetIntensity((const uint8_t *)&g_materialIntensityMaskTexture, 16, 16);
    Effect_SetBlend(R_BLEND_ALPHA);
    Effect_SetMix(R_MIX_MASK);
    Effect_SetUvScale(0x8000u, 0x8000u);
    Effect_SetPrim(colour.red, colour.green, colour.blue, colour.alpha);
}

static void DrawParticleQuad(const void *matrix) {
    Effect_SetModelview(matrix);
    Effect_Check(Effect_DrawQuad(g_particleQuadVertices));
}

/* Draws every mark inside the camera volume and frees the marks that left it. */
void Fx_DrawBoundedParticleQuads(RibbonWorld *scene) {
    Particle *particle;
    Particle *next;
    IntrusiveList *list;
    f32 pos[3];
    s32 i;

    if (scene == 0 || scene->recordList.count == FX_MARK_RECORDS) {
        return;
    }
    BeginParticleQuads((FxQuadColour){255, 255, 255, 200});
    for (i = 0; i < FX_MARK_SURFACES; i++) {
        list = &scene->cells[i];
        for (particle = list->head; particle != 0; particle = next) {
            PackedMatrixWords *transform = &particle->transform;
            f32 matrix[16];

            next = particle->next;
            Graphu64_ConvertMatrixToFloat(matrix, transform);
            pos[0] = matrix[12];
            pos[1] = matrix[13];
            pos[2] = matrix[14];
            if (!(pos[0] < g_cameraVolumeBounds.max.x && pos[1] < g_cameraVolumeBounds.max.y && pos[2] < g_cameraVolumeBounds.max.z && g_cameraVolumeBounds.min.x <= pos[0] &&
                  g_cameraVolumeBounds.min.y <= pos[1] && g_cameraVolumeBounds.min.z <= pos[2])) {
                List_RemoveIntrusive(list, particle);
                List_AppendIntrusive(&scene->recordList, particle);
            } else {
                R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)particle, R_INTERP_FX_QUAD, (uint32_t)i, 0,
                                                (uintptr_t)transform, transform, R_INTERP_FLAG_NONE);
                DrawParticleQuad(transform);
            }
        }
    }
    Geometry_InvalidateMaterialKeys();
    TextLoad_ResetTextureCache();
}

void Fx_DrawRedParticleQuad(const void *matrixAddress) {
    if (matrixAddress == 0) {
        return;
    }
    BeginParticleQuads((FxQuadColour){200, 0, 0, 150});
    DrawParticleQuad(matrixAddress);
    Geometry_InvalidateMaterialKeys();
    TextLoad_ResetTextureCache();
}

void Fx_UpdateEffectLists(void *owner) {
    g_particleQuadDisplayListState = 0;
    if (g_gameSession.clockPaused == 0) {
        Fx_UpdateAttachedEffects(owner);
        Fx_UpdateTimedCallbacks(owner);
    }
}

/* Takes a row of vertices from this frame's buffer, or NULL when the buffer cannot hold it. */
void *Fx_AllocateRibbonVertices(void *vertexPool, s32 vertexCount) {
    struct RibbonVertexPool *pool = vertexPool;
    s32 avail;
    void *head;

    if (pool == 0 || vertexCount < 0) {
        return 0;
    }
    avail = pool->remaining;
    if (avail < vertexCount) {
        return 0;
    }
    head = pool->next;
    pool->remaining = avail - vertexCount;
    pool->next = (Vtx *)pool->next + vertexCount;
    return head;
}

/** Reset the object and compute its trailing-data end pointer. */
void Fx_ResetRibbonVertexPool(void *object) {
    struct RibbonVertexPool *pool = object;
    u32 index = g_lightingBufferIndex;
    if (pool == 0) {
        return;
    }
    pool->state = 0;
    pool->remaining = FX_RIBBON_VERTICES;
    pool->next = pool->vertices[index];
}

void *Fx_AllocateRibbonSegment(RibbonWorld *ribbonWorld, void *ribbon) {
    ItemMenuRenderNode *node = ribbon;
    void *actors;

    if (ribbonWorld == 0 || node == 0) {
        return 0;
    }
    actors = ribbonWorld->actorList.head;
    if (actors != 0) {
        Lists_Remove((struct ListLinkHeader *)&ribbonWorld->actorList, (ListLink *)actors);
        Lists_Append((void *)&node->vertices, actors);
    }
    return actors;
}

void Fx_FreeRibbonSegment(RibbonWorld *ribbonWorld, ItemMenuRenderNode *ribbon, RibbonSegment *segment) {
    if (ribbonWorld == 0 || ribbon == 0 || segment == 0) {
        return;
    }
    ribbon->length = ribbon->length - segment->segmentLength;
    Lists_Remove((struct ListLinkHeader *)&ribbon->vertices, (ListLink *)segment);
    Lists_Append(&ribbonWorld->actorList, segment);
}

void Fx_RibbonNoop(void) {
}

/* Grows every live ribbon of an actor from the bone its record names. */
void Fx_AddActorRibbonSamples(RibbonWorld *ribbonWorld, void *actor, char *boneMatrices) {
    f32 quadMatrix[16];
    ItemMenuRenderNode *node;

    /* A missing actor would match every ribbon that already let go. */
    if (ribbonWorld == 0 || actor == 0 || boneMatrices == 0) {
        return;
    }
    for (node = ribbonWorld->lists.inactive.head; node != 0; node = node->next) {
        if (node->object == actor && node->value > 0.0f && node->node != 0) {
            const s32 bone = ((struct EffectBoneNode *)node->node)->matrixIndex;
            if (bone < 0) {
                continue;
            }
            CopyMatrix(quadMatrix, boneMatrices + (size_t)bone * sizeof quadMatrix);
            ScaleMatrixLocal(quadMatrix, g_particleQuadMatrixScale, g_particleQuadMatrixScale, g_particleQuadMatrixScale);
            Graphu64_ClampMatrixToFixedRange(quadMatrix);
            Fx_AppendRibbonSegment(ribbonWorld, node, quadMatrix);
        }
    }
}

void Fx_AddParticleRibbonSamples(RibbonWorld *ribbonWorld, Shared_Particle *particle, PackedMatrixWords *packedMatrixWords) {
    f32 local[16];
    f32 scale;
    ItemMenuRenderNode *node;

    if (ribbonWorld == 0 || particle == 0 || packedMatrixWords == 0) {
        return;
    }
    for (node = ribbonWorld->lists.inactive.head; node != 0; node = node->next) {
        if (node->object == particle && node->value > 0.0f) {
            Graphu64_ConvertMatrixToFloat(local, packedMatrixWords);
            scale = g_particleRibbonActorScale;
            if (((EffectEntry *)particle->desc)->rangeModeFlag != 0) {
                scale = g_particleRibbonSpecialActorScale;
            }
            ScaleMatrixLocal(local, scale, scale, scale);
            Graphu64_ClampMatrixToFixedRange(local);
            Fx_AppendRibbonSegment(ribbonWorld, node, local);
        }
    }
}

void Fx_ResetEffectContribution(EffectContribution *contribution, s32 effectId) {
    if (contribution == 0) {
        return;
    }
    contribution->scale = g_effectContributionInitialScale[0];
    contribution->id = effectId;
    contribution->state = 0;
    contribution->stateC = 0;
    contribution->state10 = 0;
    contribution->weight = 0;
    contribution->x = 0;
    contribution->y = 0;
    contribution->z = 0;
}
