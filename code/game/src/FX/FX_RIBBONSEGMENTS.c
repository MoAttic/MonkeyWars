/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Ribbon effects: the segment chain a ribbon grows, its lifetime, its node transforms and matrices, the vertex
 * rows of coloured and textured ribbons, and the textured ribbon draw through the native effect layer.
 */
#include <math.h>
#include <stdlib.h>

#include "ANIM/ANIMATION_FRAME.H"
#include "include_asm.h"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "RENDER/LINKED_DRAWTEXTUREDRIBBON.H"
#include "RENDER/LINKED_BUILDCOLOREDRIBBONVERTICES.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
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
extern s32 Fx_AllocateRibbonSegment(struct ParticleActorListView *ribbonWorld, s32 ribbon);
extern void Fx_FreeRibbonSegment(s32, StateSmpUpdateRibbonLifetime *, Nodes *);
extern void Fx_DetachEffectObject(StateSmpUpdateRibbonLifetime *);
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
extern s32 Fx_SelectAnimationFrame(AnimationFrameState *state, AnimationFrameDefinition *definition, s32 *frame_count);
struct GameplayCamera;
extern void Fx_BuildRibbonSegmentMatrix(Node438C *, Node438C *, struct GameplayCamera *, void *);

/**
 * Appends one segment to a ribbon and recomputes the texture phase along it.
 * @param effectSystem Effect system that owns the segment pool.
 * @param ribbon Ribbon that grows.
 * @param local Matrix the new segment is placed by.
 * @return The new segment, or NULL when the pool is empty.
 */
void *Fx_AppendRibbonSegment(void *effectSystem, void *ribbon, void *local) {
    CVector3 segmentDelta;
    f32 segmentDistance;
    f32 previousSegmentDistance;
    f32 accumulatedDistance;
    void *previousSegment;
    char *segment;
    char *ribbonSegmentResult;

    ribbonSegmentResult = ((char *)(Fx_AllocateRibbonSegment(effectSystem, ((s32)(ribbon)))));
    segment = ribbonSegmentResult;
    if (ribbonSegmentResult != 0) {
        ((TexturedRibbonOwnerView *)(ribbon))->clearedWord = 0;
        ((TexturedRibbonStateView *)(segment))->value = (((struct TexturedRibbonResourceView *)(((TexturedRibbonOwnerView *) ribbon)->track)))->total;
        ((TexturedRibbonStateView *)(segment))->clearedWord = 0;
        Graphu64_GetMatrixTranslation(local, &((TexturedRibbonStateView *)(segment))->position.v0);
        if (((TexturedRibbonOwnerView *)(ribbon))->flags & 4) {
            Graphu64_GetMatrixScale(local, &((TexturedRibbonStateView *)(segment))->scale);
        } else {
            Graphu64_ConvertMatrixToFixed(local, &((TexturedRibbonStateView *)(segment))->fixedMatrixFirst);
            Graphu64_ConvertMatrixToFixed(local, &((TexturedRibbonStateView *)(segment))->fixedMatrixSecond);
        }
        previousSegment = ((void *)(*(void **)segment));
        ((TexturedRibbonStateView *)(segment))->segmentLength.v0 = 0;
        ((TexturedRibbonStateView *)(segment))->phase = 0.0f;
        if (previousSegment != 0) {
            Graphu64_SubtractVectors(&segmentDelta, &((TexturedRibbonStateView *)(segment))->position.v1, &((TexturedRibbonSegmentView *)(previousSegment))->position);
            segmentDistance = sqrtf((segmentDelta.x * segmentDelta.x) + (segmentDelta.y * segmentDelta.y) + (segmentDelta.z * segmentDelta.z));
            ((TexturedRibbonSegmentView *)(previousSegment))->segmentLength = segmentDistance;
            ((TexturedRibbonOwnerView *)(ribbon))->length += segmentDistance;
        }
        if ((((struct TexturedRibbonResourceView *)(((TexturedRibbonOwnerView *) ribbon)->track)))->kind == 0) {
            if (((TexturedRibbonOwnerView *)(ribbon))->length > 0.0f) {
                accumulatedDistance = 0.0f;
                segment = ((char *)(((TexturedRibbonOwnerView *)(ribbon))->firstSegment));
                if (segment != 0) {
                    do {
                        ((TexturedRibbonStateView *)(segment))->phase = accumulatedDistance / ((TexturedRibbonOwnerView *)(ribbon))->length;
                        previousSegmentDistance = ((TexturedRibbonStateView *)(segment))->segmentLength.v1;
                        segment = ((char *)(((TexturedRibbonStateView *)(segment))->next));
                        accumulatedDistance += previousSegmentDistance;
                    } while (segment != 0);
                }
            }
        } else {
            if (previousSegment != 0) {
                ((TexturedRibbonOwnerView *)(ribbon))->phase += ((TexturedRibbonSegmentView *)(previousSegment))->segmentLength * g_ribbonDistancePhaseScale;
            }
            ((TexturedRibbonStateView *)(segment))->phase = ((TexturedRibbonOwnerView *)(ribbon))->phase;
        }
    }
    return ribbonSegmentResult;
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
 * @param clock Clock node the row belongs to.
 * @return Weight of the second key frame.
 */
static f32 Fx_RibbonRowWeight(RibbonActor *actor, RibbonClockNode *clock) {
    f32 weight = 0.5f - cosf(clock->time / ((struct CROMSwoosh_t *)(actor->track))->total * 3.1415927f) * 0.5f;
    if (actor->time <= ((struct CROMSwoosh_t *)(actor->track))->span) {
        weight = weight * (0.5f - cosf(actor->time / ((struct CROMSwoosh_t *)(actor->track))->span * 3.1415927f) * 0.5f);
    }
    return weight;
}

/**
 * Builds the vertex row of a coloured ribbon between its two key frames.
 * @param actor Ribbon actor.
 * @param clock Clock node the row belongs to.
 * @param out Receives the row.
 * @param morph Key frame description of the ribbon.
 */
void Fx_BuildColoredRibbonVertices(RibbonActor *actor, RibbonClockNode *clock, Vtx *out, Morph *morph) {
    f32 a[3];
    f32 b[3];
    const f32 t = 1.0f - Fx_RibbonRowWeight(actor, clock);
    Blend *blend = ((Blend *)(morph->blends));
    s32 count = morph->count;

    while (--count != -1) {
        Key *key = &((struct Key *)(morph->second))[blend->second];
        Graphu64_ScaleVector(a, &((struct Key *)(morph->first))[blend->first], morph->firstFrame);
        Graphu64_ScaleVector(b, key, morph->secondFrame);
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
 * @param clock Clock node the row belongs to.
 * @param out Receives the row.
 * @param scale Texture offset of the row along the ribbon.
 * @param morph Key frame description of the ribbon.
 */
static void Fx_BuildTexturedRibbonVertices(RibbonActor *actor, RibbonClockNode *clock, Vtx *out, f32 scale, Morph *morph) {
    f32 a[3];
    f32 b[3];
    const f32 t = 1.0f - Fx_RibbonRowWeight(actor, clock);
    f32 fade = 0.0f;
    Blend *blend = ((Blend *)(morph->blends));
    s32 count = morph->count;

    while (--count != -1) {
        Key *key = &((struct Key *)(morph->second))[blend->second];
        Graphu64_ScaleVector(a, &((struct Key *)(morph->first))[blend->first], morph->firstFrame);
        Graphu64_ScaleVector(b, key, morph->secondFrame);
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
s32 Fx_UpdateRibbonLifetime(void *owner, StateSmpUpdateRibbonLifetime *state) {
    LevelActor *object;
    Nodes *node;
    Nodes *next;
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
    state->timer -= g_frameElapsedTime;
    if (state->timer < 0.0f) {
        state->timer = 0.0f;
    }
    node = ((Nodes *)(state->nodes));
    if (node != 0) {
        zero = 0.0f;
        decay = g_ribbonNodeTransformDecayConstants[1];
        cutoff = g_ribbonNodeTransformCutoffConstants[0];
        do {
            next = ((Nodes *)(node->next));
            if (state->timer <= zero && node->value > zero) {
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
    if (state->active == 0) {
        if (state->timer != 0.0f) {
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
void Fx_BuildRibbonSegmentMatrix(Node438C *firstSegment, Node438C *secondSegment, GameplayCamera *camera, void *matrix) {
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
    Graphu64_ScaleVector(&result, &result, firstSegment->a);
    Graphu64_ScaleVector(&cross, &cross, firstSegment->b);
    Graphu64_ScaleVector(&basis, &basis, firstSegment->c);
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
static int Fx_SegmentsCoincide(const Node438C *a, const Node438C *b) {
    return a->position.x == b->position.x && a->position.y == b->position.y && a->position.z == b->position.z;
}

/**
 * Rebuilds the matrix of every segment of a ribbon so it faces the camera.
 * @param ribbon Ribbon render node.
 * @param camera Camera the ribbon faces.
 */
void Fx_UpdateRibbonMatrices(void *ribbon, void *camera) {
    f32 matrix[16];
    Node438C *first;
    Node438C *next;
    ItemMenuRenderNode *state = ribbon;

    if (state->vertexCount < 2) {
        return;
    }
    first = ((Node438C *)(state->vertices));
    next = ((Node438C *)(first->next));
    Graphu64_BuildScaleMatrix(matrix, first->a, first->b, first->c);
    while (next != 0) {
        /* The first later segment that sits elsewhere gives the direction of the ribbon at this one. */
        Node438C *a = first;
        Node438C *b = next;
        while (b != 0 && Fx_SegmentsCoincide(a, b)) {
            a = b;
            b = ((Node438C *)(b->next));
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
        next = ((Node438C *)(first->next));
    }
    matrix[12] = first->position.x;
    matrix[13] = first->position.y;
    matrix[14] = first->position.z;
    Graphu64_ConvertMatrixToFixed(matrix, first->matrices[g_lightingBufferIndex]);
}

typedef struct LinkNode802A {
    void *parent; void *next;
    f32 value;
    char padC[4];
    CVector3 pos;
    CVector3 scale;
    Matrix matrices[2];
    char pad_A8[4];
    f32 length;
    void *source;
} LinkNode802A;

typedef struct LinkOwner802A {
    char pad0[8];
    void *range;
    char pad0C[0x18];
    f32 unk24;
    char pad28[0x14];
    u32 flags;
    void *head;
    char pad44[8];
    f32 totalLength;
} LinkOwner802A;

/**
 * Takes the transform of the effect a linked node follows.
 * @param owner Linked node chain.
 * @param node Node that follows the source.
 * @param source Effect actor the node follows.
 */
static void Fx_UpdateLinkedSource(LinkOwner802A *owner, LinkNode802A *node, struct EffectActor *source) {
    f32 matrix[16];
    f32 scale;
    Graphu64_ConvertMatrixToFloat(matrix, &source->u60.matrices[g_lightingBufferIndex]);
    scale = g_ribbonPositiveLayerScale;
    if (((struct EffectActorModel *)(source->model))->scaleModeFlag != 0) {
        scale = g_ribbonNegativeLayerScale;
    }
    ScaleMatrixLocal(matrix, scale, scale, scale);
    Graphu64_ClampMatrixToFixedRange(matrix);
    Graphu64_GetMatrixTranslation((char *)matrix, &node->pos.x);
    if (owner->flags & 4) {
        Graphu64_GetMatrixScale(matrix, &node->scale.x);
    } else {
        Graphu64_ConvertMatrixToFixed(matrix, node->matrices[g_lightingBufferIndex].m);
    }
}

/**
 * Updates a chain of linked nodes: nodes following a source take its matrix or copy the other matrix buffer, then each
 * node's distance to its parent is measured and summed into the owner's total.
 * @param owner Linked node chain.
 */
void Fx_UpdateLinkedNodeTransforms(void *ownerChain) {
    LinkOwner802A *owner = ownerChain;
    LinkNode802A *node;
    LinkNode802A *parent;
    void *source;
    s32 changed = 0;
    f32 delta[3];
    owner->totalLength = 0.0f;
    for (node = ((LinkNode802A *)(owner->head)); node != 0; node = ((struct LinkNode802A *)(node->next))) {
        source = ((void *)(node->source));
        if (source != 0) {
            if (source == (void *)-1) {
                node->matrices[g_lightingBufferIndex] = node->matrices[g_lightingBufferIndex ^ 1];
                ((node->source) = (0));
            } else {
                Fx_UpdateLinkedSource(owner, node, source);
            }
            changed = 1;
            node->value = ((f32 *)(owner->range))[2];
        }
        parent = ((struct LinkNode802A *)(node->parent));
        if (parent != 0) {
            f32 length;
            Graphu64_SubtractVectors((CVector3 *)delta, &node->pos, &parent->pos);
            length = sqrtf(delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2]);
            parent->length = length;
            owner->totalLength += length;
        }
    }
    if (changed) {
        owner->unk24 = ((f32 *)(owner->range))[0];
    }
}

/**
 * Draws a textured ribbon: spaces the texture along the tail by length, picks the animation frame, sets the colours
 * (greyscale on a monochrome camera), then emits two vertex rows per clock node and the strip between them.
 * @param pool Vertex arena the rows are allocated from.
 * @param actor Ribbon actor.
 * @param camera Camera the ribbon is drawn for.
 */
void Fx_DrawTexturedRibbon(VertexArena *pool, RibbonActor *actor, GameplayCamera *camera) {
    struct Shared_AnimInfo info;
    Morph storage;
    struct Shared_AnimInfo *anim;
    void *model;
    struct CROMSwoosh_t *track;
    RibbonClockNode *clock, *next, *node;
    Vtx *vertices;
    f32 offset;
    f32 period;
    u32 grey;
    s32 count, used, frame;

    track = ((struct CROMSwoosh_t *)(actor->track));
    used = 0;
    if (track->kind == 2 && 0.0f < actor->length) {
        offset = 0.0f;
        for (node = ((RibbonClockNode *)(actor->tail)); node != 0; node = ((RibbonClockNode *)(node->prev))) {
            node->offset = offset / actor->length;
            offset += node->length;
        }
    }
    model = Textload_RequestTextureVariation(&actor->model, -1);
    if (model == 0) return;
    Textload_ReadTextureAnimationInfo(model, &info);
    anim = &info;
    ((storage.blends) = (((struct CROMSwoosh_t *)(actor->track))->blends));
    storage.count = ((struct CROMSwoosh_t *)(actor->track))->count;
    if (actor->flags & 2) { storage.first = actor->first; storage.second = actor->second; }
    else { storage.first = actor->first; storage.second = actor->first; }
    storage.scaleS = ((struct CROMSwoosh_t *)(actor->track))->scaleS * g_texturedRibbonTextureCoordinateScale;
    storage.scaleT = ((struct CROMSwoosh_t *)(actor->track))->scaleT * g_texturedRibbonTextureCoordinateScale;
    if (anim != 0) {
        storage.textureScaleS = 1 << (((struct Shared_AnimFrame *)(anim->frame))->shiftS + 5);
        storage.textureScaleS = storage.textureScaleS * ((struct CROMSwoosh_t *)(actor->track))->textureScale - g_ribbonTextureCoordinateOffset;
        storage.textureScaleT = 1 << (((struct Shared_AnimFrame *)(anim->frame))->shiftT + 5);
        storage.step = g_ribbonInterpolationUnit / (storage.count - g_ribbonInterpolationUnit);
    }
    period = g_ribbonTexturePeriod;
    while (actor->phase >= period) actor->phase -= period;
    switch (((struct Shared_AnimFrame *)(info.frame))->kind) {
    case 3:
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
        break;
    default:
        abort();
    }
    clock = ((RibbonClockNode *)(actor->clock));
    count = track->count;
    next = ((RibbonClockNode *)(clock->next));
    frame = Fx_SelectAnimationFrame((AnimationFrameState *)actor, (AnimationFrameDefinition *)track, &info.count);
    Textload_BindEffectFrame(model, frame, 0xFFFF, 0xFFFF, 0);
    R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)clock, R_INTERP_RIBBON, 1, (uint64_t)(uintptr_t)actor,
                                    (uintptr_t)&clock->matrix[g_lightingBufferIndex],
                                    &clock->matrix[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
    while (clock != 0 && next != 0 && 0.0f < clock->time && 0.0f < next->time && used + count * 2 < 32) {
        f32 scale;
        vertices = ((Vtx *)(uintptr_t)(Fx_AllocateRibbonVertices(pool, count)));
        if (vertices == 0) break;
        Fx_BuildTexturedRibbonVertices(actor, clock, vertices, clock->offset, &storage);
        const void *first = vertices;
        used += count;
        R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)next, R_INTERP_RIBBON, 1, (uint64_t)(uintptr_t)actor,
                                        (uintptr_t)&next->matrix[g_lightingBufferIndex],
                                        &next->matrix[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
        vertices = ((Vtx *)(uintptr_t)(Fx_AllocateRibbonVertices(pool, count)));
        if (vertices == 0) break;
        scale = next->offset;
        while (clock->offset < scale) scale -= period;
        Fx_BuildTexturedRibbonVertices(actor, next, vertices, scale, &storage);
        used += count;
        Effect_SetOwner((uint64_t)(uintptr_t)clock);
        Effect_Check(Effect_DrawRibbon(first, vertices, &clock->matrix[g_lightingBufferIndex],
                                       &next->matrix[g_lightingBufferIndex], count,
                                       ((struct CROMSwoosh_t *)(actor->track))->closed != 0));
        clock = next;
        next = ((RibbonClockNode *)(clock->next));
    }
    Cache_UnlockResource(0, model);
}
