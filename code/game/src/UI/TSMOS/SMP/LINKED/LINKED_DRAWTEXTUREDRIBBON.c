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
#include "gbi.h"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/RESIDENTSTATE.H"
#include "RENDER/RIBBON_DRAW.H"
#include "renderer/r_interp.h"
extern f32 g_roundTimerStep; /* the simulation-time scale after g_frameElapsedTime (COMMON/OBJRECAT26DD8.H) */

extern s32 Fx_AllocateRibbonSegment(struct ParticleActorListView *ribbonWorld, s32 ribbon);

extern void Graphu64_GetMatrixTranslation(void *, void *);

extern void Graphu64_GetMatrixScale(void *matrix, f32 *scaleOut);

extern void Graphu64_SubtractVectors(CVector3 *difference, CVector3 *leftVector, CVector3 *rightVector);

extern f32 Gu_Sqrtf(f32);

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

#if __SIZEOF_POINTER__ > 4
    ribbonSegmentResult = GUEST_PTR(Fx_AllocateRibbonSegment(effectSystem, GUEST_WORD(s32, ribbon)), char *);
#else
#line 112
    ribbonSegmentResult = GUEST_PTR(Fx_AllocateRibbonSegment(effectSystem, (s32)ribbon), void *);
#endif
#line 113
    segment = ribbonSegmentResult;
    if (ribbonSegmentResult != 0) {
        ((TexturedRibbonOwnerView *)(ribbon))->clearedWord = 0;
#if __SIZEOF_POINTER__ > 4
        ((TexturedRibbonStateView *)(segment))->value = (GUEST_GET(((TexturedRibbonOwnerView *) ribbon)->track, struct TexturedRibbonResourceView *))->total;
#else
#line 116
        ((TexturedRibbonStateView *)(segment))->value = ((struct TexturedRibbonResourceView *) ((TexturedRibbonOwnerView *) ribbon)->track)->total;
#endif
#line 117
        ((TexturedRibbonStateView *)(segment))->clearedWord = 0;
        Graphu64_GetMatrixTranslation(local, &((TexturedRibbonStateView *)(segment))->position.v0);
        if (((TexturedRibbonOwnerView *)(ribbon))->flags & 4) {
            Graphu64_GetMatrixScale(local, &((TexturedRibbonStateView *)(segment))->scale);
        } else {
            Graphu64_ConvertMatrixToFixed(local, &((TexturedRibbonStateView *)(segment))->fixedMatrixFirst);
            Graphu64_ConvertMatrixToFixed(local, &((TexturedRibbonStateView *)(segment))->fixedMatrixSecond);
        }
#if __SIZEOF_POINTER__ > 4
        previousSegment = GUEST_GET(*(N64cGuestPtr *)segment, void *);
#else
#line 125
        previousSegment = *(void **)segment;
#endif
        ((TexturedRibbonStateView *)(segment))->segmentLength.v0 = 0;
        ((TexturedRibbonStateView *)(segment))->phase = 0.0f;
        if (previousSegment != 0) {
            Graphu64_SubtractVectors(&segmentDelta, &((TexturedRibbonStateView *)(segment))->position.v1, &((TexturedRibbonSegmentView *)(previousSegment))->position);
            segmentDistance = Gu_Sqrtf((segmentDelta.x * segmentDelta.x) + (segmentDelta.y * segmentDelta.y) + (segmentDelta.z * segmentDelta.z));
            ((TexturedRibbonSegmentView *)(previousSegment))->segmentLength = segmentDistance;
            ((TexturedRibbonOwnerView *)(ribbon))->length += segmentDistance;
        }
#if __SIZEOF_POINTER__ > 4
        if ((GUEST_GET(((TexturedRibbonOwnerView *) ribbon)->track, struct TexturedRibbonResourceView *))->kind == 0) {
#else
#line 134
        if (((struct TexturedRibbonResourceView *) ((TexturedRibbonOwnerView *) ribbon)->track)->kind == 0) {
#endif
#line 135
            if (((TexturedRibbonOwnerView *)(ribbon))->length > 0.0f) {
                accumulatedDistance = 0.0f;
#if __SIZEOF_POINTER__ > 4
                segment = GUEST_GET(((TexturedRibbonOwnerView *)(ribbon))->firstSegment, char *);
#else
#line 137
                segment = ((TexturedRibbonOwnerView *)(ribbon))->firstSegment;
#endif
#line 138
                if (segment != 0) {
                    do {
                        ((TexturedRibbonStateView *)(segment))->phase = accumulatedDistance / ((TexturedRibbonOwnerView *)(ribbon))->length;
                        previousSegmentDistance = ((TexturedRibbonStateView *)(segment))->segmentLength.v1;
#if __SIZEOF_POINTER__ > 4
                        segment = GUEST_GET(((TexturedRibbonStateView *)(segment))->next, char *);
#else
#line 142
                        segment = ((TexturedRibbonStateView *)(segment))->next;
#endif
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

#if __SIZEOF_POINTER__ > 4
    weight = 0.5f - Math_Cosf(clock->time / GUEST_GET(actor->track, struct CROMSwoosh_t *)->total * 3.1415927f) * 0.5f;
#else
#line 171
    weight = 0.5f - Math_Cosf(clock->time / actor->track->total * 3.1415927f) * 0.5f;
#endif
#line 172
#if __SIZEOF_POINTER__ > 4
    if (actor->time <= GUEST_GET(actor->track, struct CROMSwoosh_t *)->span) {
#else
#line 172
    if (actor->time <= actor->track->span) {
#endif
#line 173
#if __SIZEOF_POINTER__ > 4
        weight = weight * (0.5f - Math_Cosf(actor->time / GUEST_GET(actor->track, struct CROMSwoosh_t *)->span * 3.1415927f) * 0.5f);
#else
#line 173
        weight = weight * (0.5f - Math_Cosf(actor->time / actor->track->span * 3.1415927f) * 0.5f);
#endif
#line 174
    }
    count = morph->count;
#if __SIZEOF_POINTER__ > 4
    blend = GUEST_GET(morph->blends, Blend *);
#else
#line 176
    blend = morph->blends;
#endif
#line 177
    t = 1.0f - weight;
    while (--count != -1) {
#if __SIZEOF_POINTER__ > 4
        key = &GUEST_GET(morph->second, struct Key *)[blend->second];
#else
#line 179
        key = &morph->second[blend->second];
#endif
#line 180
#if __SIZEOF_POINTER__ > 4
        Graphu64_ScaleVector(a, &GUEST_GET(morph->first, struct Key *)[blend->first], morph->firstFrame);
#else
#line 180
        Graphu64_ScaleVector(a, &morph->first[blend->first], morph->firstFrame);
#endif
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

#if __SIZEOF_POINTER__ > 4
    weight = 0.5f - Math_Cosf(clock->time / GUEST_GET(actor->track, struct CROMSwoosh_t *)->total * 3.1415927f) * 0.5f;
#else
#line 222
    weight = 0.5f - Math_Cosf(clock->time / actor->track->total * 3.1415927f) * 0.5f;
#endif
#line 223
#if __SIZEOF_POINTER__ > 4
    if (actor->time <= GUEST_GET(actor->track, struct CROMSwoosh_t *)->span) {
#else
#line 223
    if (actor->time <= actor->track->span) {
#endif
#line 224
#if __SIZEOF_POINTER__ > 4
        weight = weight * (0.5f - Math_Cosf(actor->time / GUEST_GET(actor->track, struct CROMSwoosh_t *)->span * 3.1415927f) * 0.5f);
#else
#line 224
        weight = weight * (0.5f - Math_Cosf(actor->time / actor->track->span * 3.1415927f) * 0.5f);
#endif
#line 225
    }
    fade = 0.0f;
    count = morph->count;
#if __SIZEOF_POINTER__ > 4
    blend = GUEST_GET(morph->blends, Blend *);
#else
#line 228
    blend = morph->blends;
#endif
#line 229
    t = 1.0f - weight;
    while (--count != -1) {
#if __SIZEOF_POINTER__ > 4
        key = &GUEST_GET(morph->second, struct Key *)[blend->second];
#else
#line 231
        key = &morph->second[blend->second];
#endif
#line 232
#if __SIZEOF_POINTER__ > 4
        Graphu64_ScaleVector(a, &GUEST_GET(morph->first, struct Key *)[blend->first], morph->firstFrame);
#else
#line 232
        Graphu64_ScaleVector(a, &morph->first[blend->first], morph->firstFrame);
#endif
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

s32 Linked_UpdateRibbonLifetime(s32 owner, StateSmpUpdateRibbonLifetime *state) {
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
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(state->object, 0);
#else
#line 283
            state->object = 0;
#endif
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

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(state->nodes, Nodes *);
#else
#line 295
    node = state->nodes;
#endif
#line 296
    if (node != 0) {
        zero = 0.0f;
        decay = g_ribbonNodeTransformDecayConstants[1];
        cutoff = g_ribbonNodeTransformCutoffConstants[0];
        do {
#if __SIZEOF_POINTER__ > 4
            next = GUEST_GET(node->next, Nodes *);
#else
#line 301
            next = node->next;
#endif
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

#if __SIZEOF_POINTER__ > 4
    object = GUEST_GET(state->object, LevelActor *);
#else
#line 323
    object = state->object;
#endif
#line 324
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(state->object)!= 0 && (state->flags & 1) &&
#else
#line 324
    if (state->object != 0 && (state->flags & 1) &&
#endif
#line 325
        !(object->flags & 0x200)) {
        Fx_DetachEffectObject(state);
    }
    g_frameElapsedTime = saved_step;

    if (state->active == 0) {
        if (state->timer != 0.0f) {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(state->object)== 0) {
#else
#line 332
            if (state->object == 0) {
#endif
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

#if __SIZEOF_POINTER__ > 4
    first = GUEST_GET(state->vertices, Node438C *);
#else
#line 398
    first = state->vertices;
#endif
#line 399
#if __SIZEOF_POINTER__ > 4
    next = GUEST_GET(first->next, Node438C *);
#else
#line 399
    next = first->next;
#endif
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
#if __SIZEOF_POINTER__ > 4
        b = GUEST_GET(b->next, Node438C *);
#else
#line 426
        b = b->next;
#endif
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
#if __SIZEOF_POINTER__ > 4
        next = GUEST_GET(first->next, Node438C *);
#else
#line 448
        next = first->next;
#endif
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
#if __SIZEOF_POINTER__ > 4
typedef struct LinkNode802A {
    N64cGuestPtr parent; N64cGuestPtr next;   /* 0x04 */
    f32 value;                   /* 0x08 */
    char padC[4];
    CVector3 pos;                /* 0x10 */
    CVector3 scale; /* 0x1C: Graphu64_GetMatrixScale output */
    Matrix matrices[2];         /* 0x28, double buffered */
    char pad_A8[4];
    f32 length;                  N64cGuestPtr source;                /* 0xB0: -1 = copy the other buffer, else the node to follow */
} LinkNode802A;
#else
#line 461
typedef struct LinkNode802A {
    struct LinkNode802A *parent; /* 0x00 */
    struct LinkNode802A *next;   /* 0x04 */
    f32 value;                   /* 0x08 */
    char padC[4];
    CVector3 pos;                /* 0x10 */
    CVector3 scale; /* 0x1C: Graphu64_GetMatrixScale output */
    Matrix matrices[2];         /* 0x28, double buffered */
    char pad_A8[4];
    f32 length;                  /* 0xAC */
    void *source;                /* 0xB0: -1 = copy the other buffer, else the node to follow */
} LinkNode802A;
#endif
#if __SIZEOF_POINTER__ > 4
typedef struct LinkOwner802A {
    char pad0[8];
    N64cGuestPtr range;      /* 0x08 */
    char pad0C[0x18];
    f32 unk24; /* set to range[0] when a source transform changes */
    char pad28[0x14];
    u32 flags;        N64cGuestPtr head; /* 0x40 */
    char pad44[8];
    f32 totalLength;  /* 0x4C */
} LinkOwner802A;
#else
#line 473
typedef struct LinkOwner802A {
    char pad0[8];
    f32 *range;      /* 0x08 */
    char pad0C[0x18];
    f32 unk24; /* set to range[0] when a source transform changes */
    char pad28[0x14];
    u32 flags;        /* 0x3C */
    LinkNode802A *head; /* 0x40 */
    char pad44[8];
    f32 totalLength;  /* 0x4C */
} LinkOwner802A;
#endif
/* Updates a chain of linked nodes: nodes following a source take its matrix (scaled by a size flag) or copy the
 * other matrix buffer, then each node's distance to its parent is measured and summed into the owner's total. */
static inline void Render_UpdateLinkedSource(LinkOwner802A *owner, LinkNode802A *node, struct EffectActor *source) {
    f32 matrix[16];
    f32 scale;
    Graphu64_ConvertMatrixToFloat(matrix, &source->u60.matrices[g_lightingBufferIndex]);
    scale = g_ribbonPositiveLayerScale;
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(source->model, struct EffectActorModel *)->scaleModeFlag != 0) {
#else
#line 491
    if (source->model->scaleModeFlag != 0) {
#endif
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
#if __SIZEOF_POINTER__ > 4
    for (node = GUEST_GET(owner->head, LinkNode802A *); node != 0; node = GUEST_GET(node->next, struct LinkNode802A *)) {
#else
#line 510
    for (node = owner->head; node != 0; node = node->next) {
#endif
#if __SIZEOF_POINTER__ > 4
        source = GUEST_GET(node->source, void *);
#else
#line 511
        source = node->source;
#endif
        if (source != 0) {
            if (source == (void *)-1) {
                node->matrices[g_lightingBufferIndex] = node->matrices[g_lightingBufferIndex ^ 1];
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(node->source, 0);
#else
#line 515
                node->source = 0;
#endif
            } else {
                Render_UpdateLinkedSource(owner, node, source);
            }
            changed = 1;
#if __SIZEOF_POINTER__ > 4
            node->value = GUEST_GET(owner->range, f32 *)[2];
#else
#line 520
            node->value = owner->range[2];
#endif
        }
#if __SIZEOF_POINTER__ > 4
        parent = GUEST_GET(node->parent, struct LinkNode802A *);
#else
#line 522
        parent = node->parent;
#endif
        if (parent != 0) {
            f32 length;
            Graphu64_SubtractVectors((CVector3 *)delta, &node->pos, &parent->pos);
            length = Gu_Sqrtf(delta[0] * delta[0] + delta[1] * delta[1] + delta[2] * delta[2]);
            parent->length = length;
            owner->totalLength += length;
        }
    }
    if (changed) {
#if __SIZEOF_POINTER__ > 4
        owner->unk24 = GUEST_GET(owner->range, f32 *)[0];
#else
#line 532
        owner->unk24 = owner->range[0];
#endif
    }
}

extern float g_texturedRibbonTextureCoordinateScale, g_ribbonTextureCoordinateOffset, g_ribbonInterpolationUnit, g_ribbonTexturePeriod;

void *Textload_RequestTextureVariation(s32 *, s32);
void Textload_ReadTextureAnimationInfo(void *, struct Shared_AnimInfo *);
#if defined(VERSION_US_REV1)
void Textload_LoadTextureFrameTiles(s32 *, void *, s32, s32, s32, s32, s32, s32, s32);
#else
void Textload_LoadTextureFrame(s32 *, void *, s32, s32, s32, s32, s32, s32, s32);
#endif
void Cache_UnlockResource(void *, void *);
s32 Fx_SelectAnimationFrame(AnimationFrameState *state, AnimationFrameDefinition *definition, s32 *frame_count);
/* Draws a textured ribbon: spaces the texture along the tail by length, picks the animation frame, sets the
 * combiner and colours (greyscale on a monochrome camera), then emits two vertex rows per clock node and the
 * triangle strip between them. */
#if __SIZEOF_POINTER__ > 4
/* The ribbon segment as one native draw over two posed rows (render/native_model.h NativeVertexRun). */
typedef struct { const void *records; unsigned int count; const void *matrix; } NativeRibbonRun;
extern unsigned long long native_model_submit_runs(const NativeRibbonRun *runs, unsigned int run_count,
                                                   const unsigned short *indices, unsigned int index_count);
extern void native_queue_draw(const void *at, unsigned long long id);
extern void native_material_prim(unsigned int r, unsigned int g, unsigned int b, unsigned int a);
extern void native_material_env(unsigned int r, unsigned int g, unsigned int b, unsigned int a);
#endif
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
    s32 count, edges, i, used, frame;

#if __SIZEOF_POINTER__ > 4
    track = GUEST_GET(actor->track, struct CROMSwoosh_t *);
#else
#line 563
    track = actor->track;
#endif
#line 564
    used = 0;
    if (track->kind == 2 && 0.0f < actor->length) {
        offset = 0.0f;
#if __SIZEOF_POINTER__ > 4
        for (node = GUEST_GET(actor->tail, RibbonClockNode *); node != 0; node = GUEST_GET(node->prev, RibbonClockNode *)) {
#else
#line 567
        for (node = actor->tail; node != 0; node = node->prev) {
#endif
#line 568
            node->offset = offset / actor->length;
            offset += node->length;
        }
    }
    model = Textload_RequestTextureVariation(&actor->model, -1);
    if (model == 0) return;
    Textload_ReadTextureAnimationInfo(model, &info);
    anim = &info;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(storage.blends, GUEST_GET(actor->track, struct CROMSwoosh_t *)->blends);
#else
#line 576
    storage.blends = actor->track->blends;
#endif
#line 577
#if __SIZEOF_POINTER__ > 4
    storage.count = GUEST_GET(actor->track, struct CROMSwoosh_t *)->count;
#else
#line 577
    storage.count = actor->track->count;
#endif
#line 578
    if (actor->flags & 2) { storage.first = actor->first; storage.second = actor->second; }
    else { storage.first = actor->first; storage.second = actor->first; }
#if __SIZEOF_POINTER__ > 4
    storage.scaleS = GUEST_GET(actor->track, struct CROMSwoosh_t *)->scaleS * g_texturedRibbonTextureCoordinateScale;
#else
#line 580
    storage.scaleS = actor->track->scaleS * g_texturedRibbonTextureCoordinateScale;
#endif
#line 581
#if __SIZEOF_POINTER__ > 4
    storage.scaleT = GUEST_GET(actor->track, struct CROMSwoosh_t *)->scaleT * g_texturedRibbonTextureCoordinateScale;
#else
#line 581
    storage.scaleT = actor->track->scaleT * g_texturedRibbonTextureCoordinateScale;
#endif
#line 582
    if (anim != 0) {
#if __SIZEOF_POINTER__ > 4
        storage.textureScaleS = 1 << (GUEST_GET(anim->frame, struct Shared_AnimFrame *)->shiftS + 5);
#else
#line 583
        storage.textureScaleS = 1 << (anim->frame->shiftS + 5);
#endif
#line 584
#if __SIZEOF_POINTER__ > 4
        storage.textureScaleS = storage.textureScaleS * GUEST_GET(actor->track, struct CROMSwoosh_t *)->textureScale - g_ribbonTextureCoordinateOffset;
#else
#line 584
        storage.textureScaleS = storage.textureScaleS * actor->track->textureScale - g_ribbonTextureCoordinateOffset;
#endif
#line 585
#if __SIZEOF_POINTER__ > 4
        storage.textureScaleT = 1 << (GUEST_GET(anim->frame, struct Shared_AnimFrame *)->shiftT + 5);
#else
#line 585
        storage.textureScaleT = 1 << (anim->frame->shiftT + 5);
#endif
#line 586
        storage.step = g_ribbonInterpolationUnit / (storage.count - g_ribbonInterpolationUnit);
    }
    period = g_ribbonTexturePeriod;
    while (actor->phase >= period) actor->phase -= period;
#if __SIZEOF_POINTER__ > 4
    gDPPipeSync(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))));
#else
#line 590
    gDPPipeSync(g_displayListCursor++);
#endif
#if __SIZEOF_POINTER__ > 4
    switch (GUEST_GET(info.frame, struct Shared_AnimFrame *)->kind) {
#else
#line 591
    switch (info.frame->kind) {
#endif
#line 592
    case 3:
        Geometry_SetCombineMode(41);
        if (camera->monochrome) {
            grey = track->env[0] + track->env[1] + track->env[2];
#if __SIZEOF_POINTER__ > 4
            { native_material_env(0, 0, grey / 3, 255); gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, grey / 3, 255); }
#else
#line 596
            gDPSetEnvColor(g_displayListCursor++, 0, 0, grey / 3, 255);
#endif
            grey = track->prim[0] + track->prim[1] + track->prim[2];
#if __SIZEOF_POINTER__ > 4
            { native_material_prim(0, 0, grey / 3, 255); gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, 0, 0, grey / 3, 255); }
#else
#line 598
            gDPSetPrimColor(g_displayListCursor++, 0, 0, 0, 0, grey / 3, 255);
#endif
        } else {
#if __SIZEOF_POINTER__ > 4
            { native_material_env(track->env[0], track->env[1], track->env[2], 255); gDPSetEnvColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), track->env[0], track->env[1], track->env[2], 255); }
#else
#line 600
            gDPSetEnvColor(g_displayListCursor++, track->env[0], track->env[1], track->env[2], 255);
#endif
#if __SIZEOF_POINTER__ > 4
            { native_material_prim(track->prim[0], track->prim[1], track->prim[2], 255); gDPSetPrimColor(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), 0, 0, track->prim[0], track->prim[1], track->prim[2], 255); }
#else
#line 601
            gDPSetPrimColor(g_displayListCursor++, 0, 0, track->prim[0], track->prim[1], track->prim[2], 255);
#endif
        }
        break;
    case 0:
    case 1:
        Geometry_SetCombineMode(40);
        break;
    }
    Geometry_SetModePreset(13);
#if __SIZEOF_POINTER__ > 4
    clock = GUEST_GET(actor->clock, RibbonClockNode *);
#else
#line 610
    clock = actor->clock;
#endif
#line 611
    count = track->count;
#if __SIZEOF_POINTER__ > 4
    next = GUEST_GET(clock->next, RibbonClockNode *);
#else
#line 612
    next = clock->next;
#endif
#line 613
    frame = Fx_SelectAnimationFrame((AnimationFrameState *)actor, (AnimationFrameDefinition *)track, &info.count);
#if defined(VERSION_US_REV1)
    Textload_LoadTextureFrameTiles(&actor->model, model, frame, 0, 0xFFFF, 0xFFFF, 0, 0, 0);
#else
    Textload_LoadTextureFrame(&actor->model, model, frame, 0, 0xFFFF, 0xFFFF, 0, 0, 0);
#endif
    edges = count - 1;
    R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)clock, R_INTERP_RIBBON, 1, (uint64_t)(uintptr_t)actor,
                                    (uintptr_t)&clock->matrix[g_lightingBufferIndex],
                                    &clock->matrix[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
#if __SIZEOF_POINTER__ > 4
    gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), &clock->matrix[g_lightingBufferIndex], G_MTX_LOAD);
#else
#line 620
    gSPMatrix(g_displayListCursor++, &clock->matrix[g_lightingBufferIndex], G_MTX_LOAD);
#endif
    while (clock != 0 && next != 0 && 0.0f < clock->time && 0.0f < next->time && used + count * 2 < 32) {
        f32 scale;
#if __SIZEOF_POINTER__ > 4
        void *nativeFirst; /* the clock row of the segment, for the native draw */
#endif
        int nativeDrawn = 0;
#if __SIZEOF_POINTER__ > 4
        vertices = GUEST_PTR(Fx_AllocateRibbonVertices(pool, count), Vtx *);
#else
#line 623
        vertices = GUEST_PTR(Fx_AllocateRibbonVertices(pool, count), void *);
#endif
#line 624
        if (vertices == 0) break;
        Linked_BuildTexturedRibbonVertices(actor, clock, vertices, clock->offset, &storage);
#if __SIZEOF_POINTER__ > 4
        nativeFirst = vertices;
#endif
        used += count;
#if __SIZEOF_POINTER__ > 4
        gSPVertex(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), vertices, count, 0);
#else
#line 627
        gSPVertex(g_displayListCursor++, vertices, count, 0);
#endif
        R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)next, R_INTERP_RIBBON, 1, (uint64_t)(uintptr_t)actor,
                                        (uintptr_t)&next->matrix[g_lightingBufferIndex],
                                        &next->matrix[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
#if __SIZEOF_POINTER__ > 4
        gSPMatrix(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), &next->matrix[g_lightingBufferIndex], G_MTX_LOAD);
#else
#line 628
        gSPMatrix(g_displayListCursor++, &next->matrix[g_lightingBufferIndex], G_MTX_LOAD);
#endif
#if __SIZEOF_POINTER__ > 4
        vertices = GUEST_PTR(Fx_AllocateRibbonVertices(pool, count), Vtx *);
#else
#line 629
        vertices = GUEST_PTR(Fx_AllocateRibbonVertices(pool, count), void *);
#endif
#line 630
        if (vertices == 0) break;
        scale = next->offset;
        while (clock->offset < scale) scale -= period;
        Linked_BuildTexturedRibbonVertices(actor, next, vertices, scale, &storage);
        used += count;
#if __SIZEOF_POINTER__ > 4
        gSPVertex(((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx))), vertices, count, count);
#else
#line 635
        gSPVertex(g_displayListCursor++, vertices, count, count);
#endif
#if __SIZEOF_POINTER__ > 4
        {
            /* the segment natively (render/native_model.h): the same triangles over the clock row and the next row */
            NativeRibbonRun runs[2];
            unsigned short tris[6 * 32 + 6];
            unsigned int n = 0;
            unsigned long long nativeId;
            int k;
            runs[0].records = nativeFirst;
            runs[0].count = (unsigned int)count;
            runs[0].matrix = &clock->matrix[g_lightingBufferIndex];
            runs[1].records = vertices;
            runs[1].count = (unsigned int)count;
            runs[1].matrix = &next->matrix[g_lightingBufferIndex];
            for (k = 0; k < edges; k++) {
                tris[n++] = (unsigned short)k; tris[n++] = (unsigned short)(count + k); tris[n++] = (unsigned short)(count + k + 1);
                tris[n++] = (unsigned short)k; tris[n++] = (unsigned short)(count + k + 1); tris[n++] = (unsigned short)(k + 1);
            }
            if (GUEST_GET(actor->track, struct CROMSwoosh_t *)->closed) {
                tris[n++] = (unsigned short)edges; tris[n++] = (unsigned short)(count + edges); tris[n++] = (unsigned short)count;
                tris[n++] = (unsigned short)edges; tris[n++] = (unsigned short)count; tris[n++] = 0;
            }
            nativeId = native_model_submit_runs(runs, 2, tris, n);
            if (nativeId != 0) {
                native_queue_draw(GUEST_GET(g_displayListCursor, Gfx *), nativeId);
                nativeDrawn = 1;
            }
        }
#endif
        if (!nativeDrawn) {
        for (i = 0; i < edges; i++) {
#if __SIZEOF_POINTER__ > 4
            Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 637
            Gfx *cmd = g_displayListCursor++;
#endif
            cmd->words.w0 = (((i * 2 & 255) << 16) | (((count + i) * 2 & 255) << 8) | ((count + i + 1) * 2 & 255)) | (G_TRI2 << 24);
            cmd->words.w1 = ((i * 2 & 255) << 16) | (((count + i + 1) * 2 & 255) << 8) | ((i + 1) * 2 & 255);
        }
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET(actor->track, struct CROMSwoosh_t *)->closed) {
#else
#line 641
        if (actor->track->closed) {
#endif
#line 642
#if __SIZEOF_POINTER__ > 4
            Gfx *cmd = ((Gfx *)n64c_guest_postinc(&g_displayListCursor, (long)sizeof(Gfx)));
#else
#line 642
            Gfx *cmd = g_displayListCursor++;
#endif
            cmd->words.w0 = (((i * 2 & 255) << 16) | (((count + i) * 2 & 255) << 8) | (count * 2 & 255)) | (G_TRI2 << 24);
            cmd->words.w1 = ((i * 2 & 255) << 16) | ((count * 2 & 255) << 8);
        }
        }
        clock = next;
#if __SIZEOF_POINTER__ > 4
        next = GUEST_GET(clock->next, RibbonClockNode *);
#else
#line 647
        next = clock->next;
#endif
#line 648
    }
    Cache_UnlockResource(0, model);
}
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../../../../../include/PORT/GUEST_CHECKS/SRC_UI_TSMOS_SMP_LINKED_LINKED_DRAWTEXTUREDRIBBON_C.H")
#include "../../../../../include/PORT/GUEST_CHECKS/SRC_UI_TSMOS_SMP_LINKED_LINKED_DRAWTEXTUREDRIBBON_C.H"
#endif
#endif
/* end of guest layout checks */
