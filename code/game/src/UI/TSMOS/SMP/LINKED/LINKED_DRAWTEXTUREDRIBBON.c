#include "ANIM/ANIMATION_FRAME.H"
#include "include_asm.h"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "RENDER/LINKED_DRAWTEXTUREDRIBBON.H"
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
extern f32 g_roundTimerStep; /* the simulation-time scale after g_frameElapsedTime (COMMON/OBJRECAT26DD8.H) */

extern s32 Fx_AllocateRibbonSegment(struct ParticleActorListView *ribbonWorld, s32 ribbon);

extern void Graphu64_GetMatrixTranslation(void *, void *);

extern void Graphu64_GetMatrixScale(void *matrix, f32 *scaleOut);

extern void Graphu64_SubtractVectors(CVector3 *difference, CVector3 *leftVector, CVector3 *rightVector);

extern f32 R_Sqrtf(f32);

/* Interpolates morph vertex positions and shades between two key frames. */

/* Rebuilds one morphing mesh's vertices from its two key frames. The blend weight eases in and out
   of the clock's position in the actor's track, and again of the actor's own position in it while
   that is still inside the track; every vertex is then the first frame's position carried that far
   toward the second's, its two texture coordinates are the mesh's own scales times the caller's
   scale and times a fade that steps once a vertex, and its shade is the blend of the vertex's two
   shades. While Geometry_GetViewEffect holds, the shade is instead greyed: red and green are cleared and
   blue carries the blended sum of the three channels over three, as an unsigned divide. Written
   from the assembly: the second frame's key is taken before the first frame's sample is read so
   that it lives across that call, and the first shade is reached through its own pointer, which is
   what keeps the blend cursor itself in a register rather than the whole record being addressed
   four bytes on. */

extern void Fx_FreeRibbonSegment(s32, StateSmpUpdateRibbonLifetime *, Nodes *);

extern void Fx_DetachEffectObject(StateSmpUpdateRibbonLifetime *);

extern void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);


extern void Graphu64_TransformDirection(void *, void *, void *);

extern void Graphu64_CrossVectors(CVector3 *, CVector3 *, CVector3 *);

extern void Graphu64_IdentityMatrix(void *);

extern void Graphu64_BuildScaleMatrix(void *, f32, f32, f32);

extern void Linked_BuildRibbonSegmentMatrix(Node438C *, Node438C *, struct GameplayCamera *, void *);
extern void Graphu64_ScaleVector(void *, void *, f32);
extern void Graphu64_ConvertMatrixToFixed(void *, void *);

void *Linked_AppendRibbonSegment(void *effectSystem, void *ribbon, void *local) {
    CVector3 segmentDelta;
    f32 segmentDistance;
    f32 previousSegmentDistance;
    f32 accumulatedDistance;
    void *previousSegment;
    char *segment;
    char *ribbonSegmentResult;

    ribbonSegmentResult = ((char *)(Fx_AllocateRibbonSegment(effectSystem, ((s32)(ribbon)))));
#line 113
    segment = ribbonSegmentResult;
    if (ribbonSegmentResult != 0) {
        ((TexturedRibbonOwnerView *)(ribbon))->clearedWord = 0;
        ((TexturedRibbonStateView *)(segment))->value = (((struct TexturedRibbonResourceView *)(((TexturedRibbonOwnerView *) ribbon)->track)))->total;
#line 117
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
            segmentDistance = R_Sqrtf((segmentDelta.x * segmentDelta.x) + (segmentDelta.y * segmentDelta.y) + (segmentDelta.z * segmentDelta.z));
            ((TexturedRibbonSegmentView *)(previousSegment))->segmentLength = segmentDistance;
            ((TexturedRibbonOwnerView *)(ribbon))->length += segmentDistance;
        }
        if ((((struct TexturedRibbonResourceView *)(((TexturedRibbonOwnerView *) ribbon)->track)))->kind == 0) {
#line 135
            if (((TexturedRibbonOwnerView *)(ribbon))->length > 0.0f) {
                accumulatedDistance = 0.0f;
                segment = ((char *)(((TexturedRibbonOwnerView *)(ribbon))->firstSegment));
#line 138
                if (segment != 0) {
                    do {
                        ((TexturedRibbonStateView *)(segment))->phase = accumulatedDistance / ((TexturedRibbonOwnerView *)(ribbon))->length;
                        previousSegmentDistance = ((TexturedRibbonStateView *)(segment))->segmentLength.v1;
                        segment = ((char *)(((TexturedRibbonStateView *)(segment))->next));
#line 143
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

void Linked_BuildColoredRibbonVertices(RibbonActor *actor, RibbonClockNode *clock, Vtx *out, Morph *morph) {
    f32 a[3];
    f32 b[3];
    f32 weight;
    f32 t;
    Blend *blend;
    Shade *from;
    Key *key;
    s32 count;
    u32 grey;
    s32 red;
    s32 green;
    s32 blue;

    weight = 0.5f - R_Cosf(clock->time / ((struct CROMSwoosh_t *)(actor->track))->total * 3.1415927f) * 0.5f;
#line 172
    if (actor->time <= ((struct CROMSwoosh_t *)(actor->track))->span) {
#line 173
        weight = weight * (0.5f - R_Cosf(actor->time / ((struct CROMSwoosh_t *)(actor->track))->span * 3.1415927f) * 0.5f);
#line 174
    }
    count = morph->count;
    blend = ((Blend *)(morph->blends));
#line 177
    t = 1.0f - weight;
    while (--count != -1) {
        key = &((struct Key *)(morph->second))[blend->second];
#line 180
        Graphu64_ScaleVector(a, &((struct Key *)(morph->first))[blend->first], morph->firstFrame);
#line 181
        Graphu64_ScaleVector(b, key, morph->secondFrame);
        out->x = (s16) (a[0] + t * (b[0] - a[0]));
        out->y = (s16) (a[1] + t * (b[1] - a[1]));
        out->z = (s16) (a[2] + t * (b[2] - a[2]));
        from = &blend->from;
        if (Geometry_GetViewEffect() != 0) {
            blue = blend->from.b;
            green = blend->from.g;
            red = blend->from.r;
            grey = (f32) (blue + green + red)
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
        blend++;
        out++;
    }
}

void Linked_BuildTexturedRibbonVertices(RibbonActor *actor, RibbonClockNode *clock, Vtx *out, f32 scale, Morph *morph) {
    f32 a[3];
    f32 b[3];
    f32 weight;
    f32 t;
    f32 fade;
    Blend *blend;
    Shade *from;
    Key *key;
    s32 count;
    u32 grey;
    s32 red;
    s32 green;
    s32 blue;

    weight = 0.5f - R_Cosf(clock->time / ((struct CROMSwoosh_t *)(actor->track))->total * 3.1415927f) * 0.5f;
#line 223
    if (actor->time <= ((struct CROMSwoosh_t *)(actor->track))->span) {
#line 224
        weight = weight * (0.5f - R_Cosf(actor->time / ((struct CROMSwoosh_t *)(actor->track))->span * 3.1415927f) * 0.5f);
#line 225
    }
    fade = 0.0f;
    count = morph->count;
    blend = ((Blend *)(morph->blends));
#line 229
    t = 1.0f - weight;
    while (--count != -1) {
        key = &((struct Key *)(morph->second))[blend->second];
#line 232
        Graphu64_ScaleVector(a, &((struct Key *)(morph->first))[blend->first], morph->firstFrame);
#line 233
        Graphu64_ScaleVector(b, key, morph->secondFrame);
        out->x = (s16) (a[0] + t * (b[0] - a[0]));
        out->y = (s16) (a[1] + t * (b[1] - a[1]));
        out->z = (s16) (a[2] + t * (b[2] - a[2]));
        out->s = (s16) (morph->textureScaleS * scale);
        out->t = (s16) (morph->textureScaleT * fade);
        from = &blend->from;
        if (Geometry_GetViewEffect() != 0) {
            blue = blend->from.b;
            green = blend->from.g;
            red = blend->from.r;
            grey = (f32) (blue + green + red)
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
        blend++;
        out++;
        fade = fade + morph->step;
    }
}

s32 Linked_UpdateRibbonLifetime(void *owner, StateSmpUpdateRibbonLifetime *state) {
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
#line 284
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
#line 296
    if (node != 0) {
        zero = 0.0f;
        decay = g_ribbonNodeTransformDecayConstants[1];
        cutoff = g_ribbonNodeTransformCutoffConstants[0];
        do {
            next = ((Nodes *)(node->next));
#line 302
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
#line 324
    if (((uintptr_t)(state->object))!= 0 && (state->flags & 1) &&
#line 325
        !(object->flags & 0x200)) {
        Fx_DetachEffectObject(state);
    }
    g_frameElapsedTime = saved_step;

    if (state->active == 0) {
        if (state->timer != 0.0f) {
            if (((uintptr_t)(state->object))== 0) {
#line 333
                return 0;
            }
        } else {
            return 0;
        }
    }
    return 1;
}

void Linked_BuildRibbonSegmentMatrix(Node438C *firstSegment, Node438C *secondSegment, GameplayCamera *camera, void *matrix) {
    f32 setup[4];
    CVector3 first;
    CVector3 basis;
    CVector3 cross;
    CVector3 result;
    f32 neg_y;
    f32 neg_z;

    Graphu64_SubtractVectors(&first, &firstSegment->position,
                  &secondSegment->position);
    Graphu64_NormalizeVec3(&first);
    setup[0] = 0;
    setup[1] = 0;
    setup[2] = g_ribbonNodeTransformCutoffConstants[1];
    Graphu64_TransformDirection(camera->inverseViewOrient, setup, &basis);
    neg_y = -basis.y;
    neg_z = -basis.z;
    basis.y = neg_y;
    basis.z = neg_z;
    Graphu64_ScaleVector(&cross, &basis,
                  basis.x * first.x + neg_y * first.y + neg_z * first.z);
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

struct GameplayCamera;

void Linked_UpdateRibbonMatrices(void *ribbon, void *camera) {
    f32 matrix[16];
    Node438C *first;
    Node438C *next;
    ItemMenuRenderNode *state = ribbon;

    if (state->vertexCount < 2) {
        return;
    }

    first = ((Node438C *)(state->vertices));
#line 399
    next = ((Node438C *)(first->next));
#line 400
    if (first != 0) {
        Graphu64_BuildScaleMatrix(matrix, first->a, first->b, first->c);
    } else {
        Graphu64_IdentityMatrix(matrix);
    }

    while (first != 0) {
        Node438C *a;
        Node438C *b;

        if (next == 0) {
            break;
        }
        a = first;
        b = next;
        if (first == 0) {
            goto no_pair;
        }
        if (first->position.x != next->position.x || first->position.y != next->position.y) {
            goto boundary;
        }
z_test:
        if (a->position.z != b->position.z) {
            goto boundary;
        }
        a = b;
        b = ((Node438C *)(b->next));
#line 427
        if (a == 0) {
            goto no_pair;
        }
        if (b == 0 || a->position.x != b->position.x || a->position.y != b->position.y) {
            goto boundary;
        }
        goto z_test;
boundary:
        if (a != 0 && b != 0) {
            Linked_BuildRibbonSegmentMatrix(a, b, camera, matrix);
            goto apply;
        }
no_pair:
        {
            matrix[12] = first->position.x;
            matrix[13] = first->position.y;
            matrix[14] = first->position.z;
        }
apply:
        Graphu64_ConvertMatrixToFixed(matrix, first->matrices[g_lightingBufferIndex]);
        first = next;
        next = ((Node438C *)(first->next));
#line 449
    }

    matrix[12] = first->position.x;
    matrix[13] = first->position.y;
    matrix[14] = first->position.z;
    Graphu64_ConvertMatrixToFixed(matrix, first->matrices[g_lightingBufferIndex]);
}

extern f32 g_ribbonPositiveLayerScale, g_ribbonNegativeLayerScale;
extern void Graphu64_ConvertMatrixToFloat(void *, void *);
extern void ScaleMatrixLocal(void *, f32, f32, f32);
extern void Graphu64_ClampMatrixToFixedRange(void *);
typedef struct LinkNode802A {
    void *parent; void *next;   /* 0x04 */
    f32 value;                   /* 0x08 */
    char padC[4];
    CVector3 pos;                /* 0x10 */
    CVector3 scale; /* 0x1C: Graphu64_GetMatrixScale output */
    Matrix matrices[2];         /* 0x28, double buffered */
    char pad_A8[4];
    f32 length;                  void *source;                /* 0xB0: -1 = copy the other buffer, else the node to follow */
} LinkNode802A;
typedef struct LinkOwner802A {
    char pad0[8];
    void *range;      /* 0x08 */
    char pad0C[0x18];
    f32 unk24; /* set to range[0] when a source transform changes */
    char pad28[0x14];
    u32 flags;        void *head; /* 0x40 */
    char pad44[8];
    f32 totalLength;  /* 0x4C */
} LinkOwner802A;
/* Updates a chain of linked nodes: nodes following a source take its matrix (scaled by a size flag) or copy the
 * other matrix buffer, then each node's distance to its parent is measured and summed into the owner's total. */
static inline void Render_UpdateLinkedSource(LinkOwner802A *owner, LinkNode802A *node, struct EffectActor *source) {
    f32 matrix[16];
    f32 scale;
    Graphu64_ConvertMatrixToFloat(matrix, &source->u60.matrices[g_lightingBufferIndex]);
    scale = g_ribbonPositiveLayerScale;
    if (((struct EffectActorModel *)(source->model))->scaleModeFlag != 0) {
#line 492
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
void Linked_UpdateLinkedNodeTransforms(LinkOwner802A *owner) {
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
                Render_UpdateLinkedSource(owner, node, source);
            }
            changed = 1;
            node->value = ((f32 *)(owner->range))[2];
        }
        parent = ((struct LinkNode802A *)(node->parent));
        if (parent != 0) {
            f32 length;
            Graphu64_SubtractVectors((CVector3 *)delta, &node->pos, &parent->pos);
            length = R_Sqrtf(delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2]);
            parent->length = length;
            owner->totalLength += length;
        }
    }
    if (changed) {
        owner->unk24 = ((f32 *)(owner->range))[0];
    }
}

extern float g_texturedRibbonTextureCoordinateScale, g_ribbonTextureCoordinateOffset, g_ribbonInterpolationUnit, g_ribbonTexturePeriod;

void *Textload_RequestTextureVariation(s32 *, s32);
void Cache_UnlockResource(void *, void *);
s32 Fx_SelectAnimationFrame(AnimationFrameState *state, AnimationFrameDefinition *definition, s32 *frame_count);
/* Draws a textured ribbon: spaces the texture along the tail by length, picks the animation frame, sets the
 * combiner and colours (greyscale on a monochrome camera), then emits two vertex rows per clock node and the
 * triangle strip between them. */
void Linked_DrawTexturedRibbon(VertexArena *pool, RibbonActor *actor, GameplayCamera *camera) {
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
#line 564
    used = 0;
    if (track->kind == 2 && 0.0f < actor->length) {
        offset = 0.0f;
        for (node = ((RibbonClockNode *)(actor->tail)); node != 0; node = ((RibbonClockNode *)(node->prev))) {
#line 568
            node->offset = offset / actor->length;
            offset += node->length;
        }
    }
    model = Textload_RequestTextureVariation(&actor->model, -1);
    if (model == 0) return;
    Textload_ReadTextureAnimationInfo(model, &info);
    anim = &info;
    ((storage.blends) = (((struct CROMSwoosh_t *)(actor->track))->blends));
#line 577
    storage.count = ((struct CROMSwoosh_t *)(actor->track))->count;
#line 578
    if (actor->flags & 2) { storage.first = actor->first; storage.second = actor->second; }
    else { storage.first = actor->first; storage.second = actor->first; }
    storage.scaleS = ((struct CROMSwoosh_t *)(actor->track))->scaleS * g_texturedRibbonTextureCoordinateScale;
#line 581
    storage.scaleT = ((struct CROMSwoosh_t *)(actor->track))->scaleT * g_texturedRibbonTextureCoordinateScale;
#line 582
    if (anim != 0) {
        storage.textureScaleS = 1 << (((struct Shared_AnimFrame *)(anim->frame))->shiftS + 5);
#line 584
        storage.textureScaleS = storage.textureScaleS * ((struct CROMSwoosh_t *)(actor->track))->textureScale - g_ribbonTextureCoordinateOffset;
#line 585
        storage.textureScaleT = 1 << (((struct Shared_AnimFrame *)(anim->frame))->shiftT + 5);
#line 586
        storage.step = g_ribbonInterpolationUnit / (storage.count - g_ribbonInterpolationUnit);
    }
    period = g_ribbonTexturePeriod;
    while (actor->phase >= period) actor->phase -= period;
    switch (((struct Shared_AnimFrame *)(info.frame))->kind) {
#line 592
    case 3:
        R_CaptureMaterialCombine(41);
        if (camera->monochrome) {
            grey = track->env[0] + track->env[1] + track->env[2];
            R_CaptureMaterialEnv(0, 0, grey / 3, 255);
            grey = track->prim[0] + track->prim[1] + track->prim[2];
            R_CaptureMaterialPrim(0, 0, grey / 3, 255);
        } else {
            R_CaptureMaterialEnv(track->env[0], track->env[1], track->env[2], 255);
            R_CaptureMaterialPrim(track->prim[0], track->prim[1], track->prim[2], 255);
        }
        break;
    case 0:
    case 1:
        R_CaptureMaterialCombine(40);
        break;
    default:
        abort();
    }
    R_CaptureMaterialRender(0x00504B50, 0);
    clock = ((RibbonClockNode *)(actor->clock));
#line 611
    count = track->count;
    next = ((RibbonClockNode *)(clock->next));
#line 613
    frame = Fx_SelectAnimationFrame((AnimationFrameState *)actor, (AnimationFrameDefinition *)track, &info.count);
    Textload_BindEffectFrame(model, frame, 0xFFFF, 0xFFFF, 0);
    R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)clock, R_INTERP_RIBBON, 1, (uint64_t)(uintptr_t)actor,
                                    (uintptr_t)&clock->matrix[g_lightingBufferIndex],
                                    &clock->matrix[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
    while (clock != 0 && next != 0 && 0.0f < clock->time && 0.0f < next->time && used + count * 2 < 32) {
        f32 scale;
        vertices = ((Vtx *)(uintptr_t)(Fx_AllocateRibbonVertices(pool, count)));
#line 624
        if (vertices == 0) break;
        Linked_BuildTexturedRibbonVertices(actor, clock, vertices, clock->offset, &storage);
        const void *first = vertices;
        used += count;
        R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)next, R_INTERP_RIBBON, 1, (uint64_t)(uintptr_t)actor,
                                        (uintptr_t)&next->matrix[g_lightingBufferIndex],
                                        &next->matrix[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
        vertices = ((Vtx *)(uintptr_t)(Fx_AllocateRibbonVertices(pool, count)));
#line 630
        if (vertices == 0) break;
        scale = next->offset;
        while (clock->offset < scale) scale -= period;
        Linked_BuildTexturedRibbonVertices(actor, next, vertices, scale, &storage);
        used += count;
        SubmitEffect(((const void *)(g_displayListCursor)),
                     R_CaptureRibbon(first, vertices, &clock->matrix[g_lightingBufferIndex],
                                     &next->matrix[g_lightingBufferIndex], count,
                                     ((struct CROMSwoosh_t *)(actor->track))->closed));
        clock = next;
        next = ((RibbonClockNode *)(clock->next));
#line 648
    }
    Cache_UnlockResource(0, model);
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
