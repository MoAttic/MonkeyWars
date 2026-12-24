/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Ribbon effects: the segment chain a ribbon grows, its lifetime, its node transforms and matrices, the vertex
 * rows of coloured and textured ribbons, and the textured ribbon draw through the native effect layer.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ANIM/ANIMATION_FRAME.H"
#include "include_asm.h"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "RENDER/LINKED_DRAWTEXTUREDRIBBON.H"
#include "RENDER/LINKED_BUILDCOLOREDRIBBONVERTICES.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/PROPGEOMETRY.H"
#include "COMMON/OBJRECAT18V6.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "RENDER/NATIVE_EFFECT.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/RESIDENTSTATE.H"
#include "RENDER/RIBBON_DRAW.H"
#include "renderer/r_interp.h"

extern f32 g_roundTimerStep;
extern void *Fx_AllocateRibbonSegment(struct RibbonWorld *ribbonWorld, void *ribbon);
extern void Fx_FreeRibbonSegment(struct RibbonWorld *, ItemMenuRenderNode *, RibbonSegment *);
extern void Fx_DetachEffectObject(ItemMenuRenderNode *);
extern s32 Geometry_GetViewEffect(void);
extern void Graphu64_GetMatrixTranslation(void *, void *);
extern void Graphu64_GetMatrixScale(void *matrix, f32 *scaleOut);
extern void Graphu64_SubtractVectors(CVector3 *difference, CVector3 *leftVector, CVector3 *rightVector);
extern void Graphu64_TransformDirection(void *, void *, void *);
extern void Graphu64_CrossVectors(CVector3 *, CVector3 *, CVector3 *);
extern void Graphu64_IdentityMatrix(void *);
extern void Graphu64_BuildScaleMatrix(void *, f32, f32, f32);
extern void Graphu64_ScaleVector(void *, void *, f32);
extern void Graphu64_ConvertMatrixToFixed(void *, void *);
extern void Graphu64_ConvertMatrixToFloat(void *, void *);
extern void ScaleMatrixLocal(void *, f32, f32, f32);
extern void Graphu64_ClampMatrixToFixedRange(void *);
extern f32 g_ribbonPositiveLayerScale, g_ribbonNegativeLayerScale;
extern float g_texturedRibbonTextureCoordinateScale, g_ribbonTextureCoordinateOffset, g_ribbonInterpolationUnit, g_ribbonTexturePeriod;
extern void *Textload_RequestTextureVariation(s32 *, s32);
extern void Cache_UnlockResource(void *, void *);
extern s32 Fx_SelectAnimationFrame(ItemMenuRenderNode *state, AnimationFrameDefinition *definition, s32 *frame_count);
struct GameplayCamera;
extern void Fx_BuildRibbonSegmentMatrix(RibbonSegment *, RibbonSegment *, struct GameplayCamera *, void *);

/**
 * Appends one segment to a ribbon and recomputes the texture phase along it.
 * @param effectSystem Effect system that owns the segment pool.
 * @param ribbon Ribbon that grows.
 * @param local Matrix the new segment is placed by.
 * @return The new segment, or NULL when the pool is empty.
 */
void *Fx_AppendRibbonSegment(void *effectSystem, void *ribbon, void *local) {
    ItemMenuRenderNode *owner = ribbon;
    CVector3 segmentDelta;
    f32 segmentDistance;
    f32 previousSegmentDistance;
    f32 accumulatedDistance;
    RibbonSegment *previousSegment;
    RibbonSegment *segment;
    RibbonSegment *cursor;

    segment = Fx_AllocateRibbonSegment(effectSystem, ribbon);
    if (segment != 0) {
        owner->clearedWord = 0;
        segment->value = ((struct TexturedRibbonResourceView *)owner->node)->total;
        segment->attachedEntity = 0;
        Graphu64_GetMatrixTranslation(local, &segment->position);
        if (owner->flags & 4) {
            Graphu64_GetMatrixScale(local, &segment->scale);
        } else {
            Graphu64_ConvertMatrixToFixed(local, segment->matrices[0]);
            Graphu64_ConvertMatrixToFixed(local, segment->matrices[1]);
        }
        previousSegment = segment->prev;
        segment->segmentLength = 0;
        segment->phase = 0.0f;
        if (previousSegment != 0) {
            Graphu64_SubtractVectors(&segmentDelta, &segment->position, &previousSegment->position);
            segmentDistance = sqrtf((segmentDelta.x * segmentDelta.x) + (segmentDelta.y * segmentDelta.y) + (segmentDelta.z * segmentDelta.z));
            previousSegment->segmentLength = segmentDistance;
            owner->length += segmentDistance;
        }
        if (((struct TexturedRibbonResourceView *)owner->node)->kind == 0) {
            if (owner->length > 0.0f) {
                accumulatedDistance = 0.0f;
                cursor = owner->vertices;
                if (cursor != 0) {
                    do {
                        cursor->phase = accumulatedDistance / owner->length;
                        previousSegmentDistance = cursor->segmentLength;
                        cursor = cursor->next;
                        accumulatedDistance += previousSegmentDistance;
                    } while (cursor != 0);
                }
            }
        } else {
            if (previousSegment != 0) {
                owner->phase += previousSegment->segmentLength * g_ribbonDistancePhaseScale;
            }
            segment->phase = owner->phase;
        }
    }
    return segment;
}

/**
 * Writes the shade of one ribbon vertex, greyed while the view effect holds.
 * @param out Vertex to write.
 * @param blend Blend record holding both shades.
 * @param t Weight of the second shade.
 */
static void Fx_ShadeRibbonVertex(Vtx *out, const Blend *blend, f32 t) {
    const Shade *from = &blend->from;
    if (Geometry_GetViewEffect() != 0) {
        const s32 blue = blend->from.b;
        const s32 green = blend->from.g;
        const s32 red = blend->from.r;
        const u32 grey = (f32) (blue + green + red)
                       + t * (f32) ((blend->to.b - blue) + (blend->to.g - green) + (blend->to.r - red));
        out->r = 0;
        out->g = 0;
        out->b = grey / 3;
        out->a = (u32) ((f32) from->a + t * (f32) (blend->to.a - from->a));
    } else {
        out->r = (u32) ((f32) blend->from.r + t * (f32) (blend->to.r - blend->from.r));
        out->g = (u32) ((f32) blend->from.g + t * (f32) (blend->to.g - blend->from.g));
        out->b = (u32) ((f32) blend->from.b + t * (f32) (blend->to.b - blend->from.b));
        out->a = (u32) ((f32) from->a + t * (f32) (blend->to.a - from->a));
    }
}

/**
 * Computes the weight of the second key frame of a ribbon row.
 * @param actor Ribbon actor.
 * @param segment Segment the row belongs to.
 * @return Weight of the second key frame.
 */
static f32 Fx_RibbonRowWeight(ItemMenuRenderNode *actor, RibbonSegment *segment) {
    f32 weight = 0.5f - cosf(segment->value / ((struct CROMSwoosh_t *)(actor->node))->total * 3.1415927f) * 0.5f;
    if (actor->value <= ((struct CROMSwoosh_t *)(actor->node))->span) {
        weight = weight * (0.5f - cosf(actor->value / ((struct CROMSwoosh_t *)(actor->node))->span * 3.1415927f) * 0.5f);
    }
    return weight;
}

/**
 * Builds the vertex row of a coloured ribbon between its two key frames.
 * @param actor Ribbon actor.
 * @param segment Segment the row belongs to.
 * @param out Receives the row.
 * @param morph Key frame description of the ribbon.
 */
void Fx_BuildColoredRibbonVertices(ItemMenuRenderNode *actor, RibbonSegment *segment, Vtx *out, Morph *morph) {
    f32 a[3];
    f32 b[3];
    const f32 t = 1.0f - Fx_RibbonRowWeight(actor, segment);
    Blend *blend = ((Blend *)(morph->blends));
    s32 count = morph->count;

    while (--count != -1) {
        CVector3 second = morph->second[blend->second].position;
        CVector3 first = morph->first[blend->first].position;
        Graphu64_ScaleVector(a, &first, morph->firstFrame);
        Graphu64_ScaleVector(b, &second, morph->secondFrame);
        out->x = (s16) (a[0] + t * (b[0] - a[0]));
        out->y = (s16) (a[1] + t * (b[1] - a[1]));
        out->z = (s16) (a[2] + t * (b[2] - a[2]));
        Fx_ShadeRibbonVertex(out, blend, t);
        blend++;
        out++;
    }
}

/**
 * Builds the vertex row of a textured ribbon between its two key frames.
 * @param actor Ribbon actor.
 * @param segment Segment the row belongs to.
 * @param out Receives the row.
 * @param scale Texture offset of the row along the ribbon.
 * @param morph Key frame description of the ribbon.
 */
static void Fx_BuildTexturedRibbonVertices(ItemMenuRenderNode *actor, RibbonSegment *segment, Vtx *out, f32 scale, Morph *morph) {
    f32 a[3];
    f32 b[3];
    const f32 t = 1.0f - Fx_RibbonRowWeight(actor, segment);
    f32 fade = 0.0f;
    Blend *blend = ((Blend *)(morph->blends));
    s32 count = morph->count;

    while (--count != -1) {
        CVector3 second = morph->second[blend->second].position;
        CVector3 first = morph->first[blend->first].position;
        Graphu64_ScaleVector(a, &first, morph->firstFrame);
        Graphu64_ScaleVector(b, &second, morph->secondFrame);
        out->x = (s16) (a[0] + t * (b[0] - a[0]));
        out->y = (s16) (a[1] + t * (b[1] - a[1]));
        out->z = (s16) (a[2] + t * (b[2] - a[2]));
        out->s = (s16) (morph->textureScaleS * scale);
        out->t = (s16) (morph->textureScaleT * fade);
        Fx_ShadeRibbonVertex(out, blend, t);
        blend++;
        out++;
        fade = fade + morph->step;
    }
}

/**
 * Ages the segments of one attached ribbon effect.
 * @param owner Effect system that owns the segments.
 * @param state Ribbon effect state.
 * @return Zero when the effect is finished, one while it lives.
 */
s32 Fx_UpdateRibbonLifetime(void *owner, ItemMenuRenderNode *state) {
    LevelActor *object;
    RibbonSegment *node;
    RibbonSegment *next;
    f32 saved_step;
    f32 zero;
    f32 decay;
    f32 cutoff;
    f32 value;
    f32 updated;

    saved_step = g_frameElapsedTime;
    if (state->flags & 2) {
        g_frameElapsedTime = saved_step * g_particleSimulationTimeScale;
    }
    if (state->flags & 1) {
        g_frameElapsedTime *= g_roundTimerStep;
    }
    if (state->flags & 8) {
        state->retries++;
        if (state->retries >= 3) {
            ((state->object) = (void *)(0));
        }
    }
    if (state->count_up >= 0.0f) {
        state->total += g_frameElapsedTime;
    }
    state->value -= g_frameElapsedTime;
    if (state->value < 0.0f) {
        state->value = 0.0f;
    }
    node = state->vertices;
    if (node != 0) {
        zero = 0.0f;
        decay = g_ribbonNodeTransformDecayConstants[1];
        cutoff = g_ribbonNodeTransformCutoffConstants[0];
        do {
            next = node->next;
            if (state->value <= zero && node->value > zero) {
                node->value = zero;
            }
            value = node->value;
            if (value <= zero) {
                updated = value - decay;
                node->value = updated;
                if (updated < cutoff) {
                    Fx_FreeRibbonSegment(owner, state, node);
                }
            } else {
                updated = value - g_frameElapsedTime;
                node->value = updated;
                if (updated < zero) {
                    node->value = zero;
                }
            }
            node = next;
        } while (node != 0);
    }
    object = ((LevelActor *)(state->object));
    if (((uintptr_t)(state->object)) != 0 && (state->flags & 1) && !(object->flags & 0x200)) {
        Fx_DetachEffectObject(state);
    }
    g_frameElapsedTime = saved_step;
    if (state->vertexCount == 0) {
        if (state->value != 0.0f) {
            if (((uintptr_t)(state->object)) == 0) {
                return 0;
            }
        } else {
            return 0;
        }
    }
    return 1;
}

/**
 * Builds the matrix of one ribbon segment that faces the camera along the ribbon.
 * @param firstSegment Segment the matrix belongs to.
 * @param secondSegment Next segment of the ribbon.
 * @param camera Camera the ribbon faces.
 * @param matrix Receives the matrix.
 */
void Fx_BuildRibbonSegmentMatrix(RibbonSegment *firstSegment, RibbonSegment *secondSegment, GameplayCamera *camera, void *matrix) {
    f32 setup[4];
    CVector3 first;
    CVector3 basis;
    CVector3 cross;
    CVector3 result;
    f32 neg_y;
    f32 neg_z;

    Graphu64_SubtractVectors(&first, &firstSegment->position, &secondSegment->position);
    Graphu64_NormalizeVec3(&first);
    setup[0] = 0;
    setup[1] = 0;
    setup[2] = g_ribbonNodeTransformCutoffConstants[1];
    Graphu64_TransformDirection(camera->inverseViewOrient, setup, &basis);
    neg_y = -basis.y;
    neg_z = -basis.z;
    basis.y = neg_y;
    basis.z = neg_z;
    Graphu64_ScaleVector(&cross, &basis, basis.x * first.x + neg_y * first.y + neg_z * first.z);
    Graphu64_SubtractVectors(&cross, &first, &cross);
    Graphu64_NormalizeVec3(&cross);
    Graphu64_CrossVectors(&result, &basis, &cross);
    Graphu64_NormalizeVec3(&result);
    Graphu64_ScaleVector(&result, &result, firstSegment->scale);
    Graphu64_ScaleVector(&cross, &cross, firstSegment->scaleB);
    Graphu64_ScaleVector(&basis, &basis, firstSegment->scaleC);
    Graphu64_IdentityMatrix(matrix);
    ((Matrix *)matrix)->m[0] = result.x;
    ((Matrix *)matrix)->m[1] = result.y;
    ((Matrix *)matrix)->m[2] = result.z;
    ((Matrix *)matrix)->m[4] = cross.x;
    ((Matrix *)matrix)->m[5] = cross.y;
    ((Matrix *)matrix)->m[6] = cross.z;
    ((Matrix *)matrix)->m[8] = basis.x;
    ((Matrix *)matrix)->m[9] = basis.y;
    ((Matrix *)matrix)->m[10] = basis.z;
    ((Matrix *)matrix)->m[12] = firstSegment->position.x;
    ((Matrix *)matrix)->m[13] = firstSegment->position.y;
    ((Matrix *)matrix)->m[14] = firstSegment->position.z;
}

/**
 * Tells whether two segments sit at the same point.
 * @param a First segment.
 * @param b Second segment.
 * @return Nonzero when their positions are equal.
 */
static int Fx_SegmentsCoincide(const RibbonSegment *a, const RibbonSegment *b) {
    return a->position.x == b->position.x && a->position.y == b->position.y && a->position.z == b->position.z;
}

/**
 * Rebuilds the matrix of every segment of a ribbon so it faces the camera.
 * @param ribbon Ribbon render node.
 * @param camera Camera the ribbon faces.
 */
void Fx_UpdateRibbonMatrices(void *ribbon, void *camera) {
    f32 matrix[16];
    RibbonSegment *first;
    RibbonSegment *next;
    ItemMenuRenderNode *state = ribbon;

    if (state->vertexCount < 2) {
        return;
    }
    first = state->vertices;
    next = first->next;
    Graphu64_BuildScaleMatrix(matrix, first->scale, first->scaleB, first->scaleC);
    while (next != 0) {
        /* The first later segment that sits elsewhere gives the direction of the ribbon at this one. */
        RibbonSegment *a = first;
        RibbonSegment *b = next;
        while (b != 0 && Fx_SegmentsCoincide(a, b)) {
            a = b;
            b = b->next;
        }
        if (b != 0) {
            Fx_BuildRibbonSegmentMatrix(a, b, camera, matrix);
        } else {
            matrix[12] = first->position.x;
            matrix[13] = first->position.y;
            matrix[14] = first->position.z;
        }
        Graphu64_ConvertMatrixToFixed(matrix, first->matrices[g_lightingBufferIndex]);
        first = next;
        next = first->next;
    }
    matrix[12] = first->position.x;
    matrix[13] = first->position.y;
    matrix[14] = first->position.z;
    Graphu64_ConvertMatrixToFixed(matrix, first->matrices[g_lightingBufferIndex]);
}

/**
 * Takes the transform of the effect a linked node follows.
 * @param owner Linked node chain.
 * @param node Node that follows the source.
 * @param source Effect the node follows.
 */
static void Fx_UpdateLinkedSource(ItemMenuRenderNode *owner, RibbonSegment *node, Shared_Particle *source) {
    f32 matrix[16];
    f32 scale;
    Graphu64_ConvertMatrixToFloat(matrix, &source->mtx[g_lightingBufferIndex]);
    scale = g_ribbonPositiveLayerScale;
    if (source->desc->rangeModeFlag != 0) {
        scale = g_ribbonNegativeLayerScale;
    }
    ScaleMatrixLocal(matrix, scale, scale, scale);
    Graphu64_ClampMatrixToFixedRange(matrix);
    Graphu64_GetMatrixTranslation((char *)matrix, &node->position);
    if (owner->flags & 4) {
        Graphu64_GetMatrixScale(matrix, &node->scale);
    } else {
        Graphu64_ConvertMatrixToFixed(matrix, node->matrices[g_lightingBufferIndex]);
    }
}

/**
 * Updates a chain of linked nodes: nodes following a source take its matrix or copy the other matrix buffer, then each
 * node's distance to its parent is measured and summed into the owner's total.
 * @param owner Linked node chain.
 */
void Fx_UpdateLinkedNodeTransforms(void *ownerChain) {
    ItemMenuRenderNode *owner = ownerChain;
    RibbonSegment *node;
    RibbonSegment *parent;
    Shared_Particle *source;
    s32 changed = 0;
    CVector3 delta;
    owner->length = 0.0f;
    for (node = owner->vertices; node != 0; node = node->next) {
        source = node->attachedEntity;
        if (source != 0) {
            if (source == (void *)-1) {
                memcpy(node->matrices[g_lightingBufferIndex], node->matrices[g_lightingBufferIndex ^ 1], sizeof node->matrices[0]);
                node->attachedEntity = 0;
            } else {
                Fx_UpdateLinkedSource(owner, node, source);
            }
            changed = 1;
            node->value = ((DefC *)owner->node)->segmentLifetime;
        }
        parent = node->prev;
        if (parent != 0) {
            f32 length;
            Graphu64_SubtractVectors(&delta, &node->position, &parent->position);
            length = sqrtf(delta.x * delta.x + delta.y * delta.y + delta.z * delta.z);
            parent->segmentLength = length;
            owner->length += length;
        }
    }
    if (changed) {
        owner->value = ((DefC *)owner->node)->initialLifetime;
    }
}

/**
 * Draws a textured ribbon: spaces the texture along the tail by length, picks the animation frame, sets the colours
 * (greyscale on a monochrome camera), then emits two vertex rows per segment and the strip between them.
 * @param pool Vertex arena the rows are allocated from.
 * @param actor Ribbon actor.
 * @param camera Camera the ribbon is drawn for.
 */
void Fx_DrawTexturedRibbon(RibbonWorld *pool, ItemMenuRenderNode *actor, GameplayCamera *camera) {
    struct Shared_AnimInfo info;
    Morph storage;
    struct Shared_AnimInfo *anim;
    void *model;
    struct CROMSwoosh_t *track;
    RibbonSegment *segment, *next, *node;
    Vtx *vertices;
    f32 offset;
    f32 period;
    u32 grey;
    s32 count, used, frame;

    track = ((struct CROMSwoosh_t *)(actor->node));
    used = 0;
    if (track->kind == 2 && 0.0f < actor->length) {
        offset = 0.0f;
        for (node = actor->vertices; node != 0; node = node->next) {
            node->phase = offset / actor->length;
            offset += node->segmentLength;
        }
    }
    model = Textload_RequestTextureVariation(&actor->model, -1);
    if (model == 0) return;
    Textload_ReadTextureAnimationInfo(model, &info);
    anim = &info;
    ((storage.blends) = track->blends);
    storage.count = track->count;
    if (actor->flags & 2) { storage.first = actor->first; storage.second = actor->second; }
    else { storage.first = actor->first; storage.second = actor->first; }
    storage.scaleS = track->scaleS * g_texturedRibbonTextureCoordinateScale;
    storage.scaleT = track->scaleT * g_texturedRibbonTextureCoordinateScale;
    if (anim != 0) {
        storage.textureScaleS = 1 << (((struct Shared_AnimFrame *)(anim->frame))->shiftS + 5);
        storage.textureScaleS = storage.textureScaleS * track->textureScale - g_ribbonTextureCoordinateOffset;
        storage.textureScaleT = 1 << (((struct Shared_AnimFrame *)(anim->frame))->shiftT + 5);
        storage.step = g_ribbonInterpolationUnit / (storage.count - g_ribbonInterpolationUnit);
    }
    period = g_ribbonTexturePeriod;
    while (actor->phase >= period) actor->phase -= period;
    switch (((struct Shared_AnimFrame *)(info.frame))->kind) {
    case 3:
        Effect_SetMix(R_MIX_DUOTONE_FADED);
        if (camera->monochrome) {
            grey = track->env[0] + track->env[1] + track->env[2];
            Effect_SetEnv(0, 0, grey / 3, 255);
            grey = track->prim[0] + track->prim[1] + track->prim[2];
            Effect_SetPrim(0, 0, grey / 3, 255);
        } else {
            Effect_SetEnv(track->env[0], track->env[1], track->env[2], 255);
            Effect_SetPrim(track->prim[0], track->prim[1], track->prim[2], 255);
        }
        break;
    case 0:
    case 1:
        Effect_SetMix(R_MIX_MODULATE);
        Effect_SetPrim(255, 255, 255, 255);
        break;
    default:
        abort();
    }
    segment = actor->tail;
    count = track->count;
    next = segment->prev;
    frame = Fx_SelectAnimationFrame(actor, (AnimationFrameDefinition *)track, &info.count);
    Textload_BindEffectFrame(model, frame, 0xFFFF, 0xFFFF, 0);
    R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)segment, R_INTERP_RIBBON, 1, (uint64_t)(uintptr_t)actor,
                                    (uintptr_t)&segment->matrices[g_lightingBufferIndex],
                                    &segment->matrices[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
    while (segment != 0 && next != 0 && 0.0f < segment->value && 0.0f < next->value && used + count * 2 < 32) {
        f32 scale;
        vertices = ((Vtx *)(uintptr_t)(Fx_AllocateRibbonVertices(pool, count)));
        if (vertices == 0) break;
        Fx_BuildTexturedRibbonVertices(actor, segment, vertices, segment->phase, &storage);
        const void *first = vertices;
        used += count;
        R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)next, R_INTERP_RIBBON, 1, (uint64_t)(uintptr_t)actor,
                                        (uintptr_t)&next->matrices[g_lightingBufferIndex],
                                        &next->matrices[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
        vertices = ((Vtx *)(uintptr_t)(Fx_AllocateRibbonVertices(pool, count)));
        if (vertices == 0) break;
        scale = next->phase;
        while (segment->phase < scale) scale -= period;
        Fx_BuildTexturedRibbonVertices(actor, next, vertices, scale, &storage);
        used += count;
        Effect_SetOwner((uint64_t)(uintptr_t)segment);
        Effect_Check(Effect_DrawRibbon(first, vertices, &segment->matrices[g_lightingBufferIndex],
                                       &next->matrices[g_lightingBufferIndex], count,
                                       track->closed != 0));
        segment = next;
        next = segment->prev;
    }
    Cache_UnlockResource(0, model);
}
