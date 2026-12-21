#include "PORT/STORAGE_VIEW.H"
#include "RSP/RANDOM_DIRECTION_AND_AFFINE_MATH.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/GAME_SESSION.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "abi.h"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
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
extern void R_CaptureMaterialIntensity(const void *texels, unsigned int width, unsigned int height);
extern void R_CaptureMaterialCombine(unsigned int mode);
extern void R_CaptureMaterialRender(unsigned int c1, unsigned int c2);
extern void R_CaptureMaterialScale(unsigned int scale_s, unsigned int scale_t);


extern void Graphu64_CrossVectors(CVector3 *out, CVector3 *a, CVector3 *b);


extern void Graphu64_ScaleVector(CVector3 *out, CVector3 *in, f32 scale);

extern unsigned char g_cameraVolumeBoundsMinZ[];
#define g_cameraVolumeBoundsMinZ STORAGE_VIEW(g_cameraVolumeBoundsMinZ, f32)

extern unsigned char g_materialIntensityMaskTexture[256];
#define g_materialIntensityMaskTexture STORAGE_VIEW(g_materialIntensityMaskTexture, char)

void Fx_UpdateAttachedEffects(void *);

extern void Fx_UpdateTimedCallbacks(void *owner);

extern s32 g_particleQuadDisplayListState;


extern u32 g_lightingBufferIndex;

extern void CopyMatrix(void *, void *);

extern void ScaleMatrixLocal(void *matrix, f32 sx, f32 sy, f32 sz);

extern void Graphu64_ClampMatrixToFixedRange(f32 *matrixComponents);

extern void Linked_AppendRibbonSegment(void *effectSystem, void *ribbon, f32 *local);

extern void Graphu64_ConvertMatrixToFloat(f32 *, PackedMatrixWords *);

extern f32 g_effectContributionInitialScale;

CQuatern *Fx_BuildUpAxisQuaternion(CQuatern *out, u32 bx, u32 by, u32 bz) {
    CVector3 axis;
    CVector3 cross;
    CQuatern result;
    f32 one;
    f32 magnitude;
    f32 angle;
    f32 trig;

    one = g_effectUpQuaternionConstants;
    axis.x = 0.0f;
    axis.y = one;
    axis.z = 0.0f;
    Graphu64_CrossVectors(&cross, &axis, (CVector3 *)&bx);

    magnitude = Gu_Sqrtf((cross.x * cross.x) +
                              (cross.y * cross.y) +
                              (cross.z * cross.z));
    if (magnitude == 0.0f) {
        result.z = 0.0f;
        result.y = 0.0f;
        result.x = 0.0f;
        result.w = one;
    } else {
        Graphu64_ScaleVector(&cross, &cross, one / magnitude);
        angle = Graphu64_ArcCos((axis.x * *(f32 *)&bx) +
                              (axis.y * *(f32 *)&by) +
                              (axis.z * *(f32 *)&bz));
        angle *= ((struct PaddedFloatView *) ((f32 *) (&g_effectUpQuaternionConstants)))->value;
        trig = Gu_Sinf(angle);
        result.x = cross.x * trig;
        result.y = cross.y * trig;
        result.z = cross.z * trig;
        g_turretAimSine = trig;
        result.w = Math_Cosf(angle);
    }
    *out = result;
    return out;
}

static void BeginParticleQuads(u32 red, u32 green, u32 blue, u32 alpha) {
    R_CaptureMaterialIntensity(&g_materialIntensityMaskTexture, 16, 16);
    R_CaptureMaterialCombine(34);
    R_CaptureMaterialRender(0xC8104B50u, 0);
    R_CaptureMaterialScale(0x8000u, 0x8000u);
    R_CaptureMaterialPrim(red, green, blue, alpha);
}

static void DrawParticleQuad(const void *matrix) {
    R_CaptureViewModelview(matrix);
    SubmitParticleQuad(GUEST_GET(g_displayListCursor, const void *), g_particleQuadVertices);
}

void Fx_DrawBoundedParticleQuads(ParticleQuadPoolScene *scene) {
    Particle *particle;
    Particle *next;
    f32 *max;
    IntrusiveList *list;
    f32 pos[3];
    s32 i;

    if (scene->free.count == 100) {
        return;
    }
    BeginParticleQuads(255, 255, 255, 200);
    for (i = 0; i < 10; i++) {
        max = (&g_cameraVolumeBoundsMinZ + 1);
        list = &scene->lists[i];
#if __SIZEOF_POINTER__ > 4
        particle = GUEST_GET(list->head, Particle *);
#else
#line 137
        particle = list->head;
#endif
#line 138
        while (particle != 0) {
            Transform *transform = &particle->transform;

#if __SIZEOF_POINTER__ > 4
            next = GUEST_GET(particle->next, Particle *);
#else
#line 141
            next = particle->next;
#endif
#line 142
            pos[0] = transform->position[0];
            pos[1] = transform->position[1];
            pos[2] = transform->position[2];
            if (!(pos[0] < max[0] && pos[1] < max[1] && pos[2] < max[2] && max[-3] <= pos[0] &&
                  max[-2] <= pos[1] && max[-1] <= pos[2])) {
                List_RemoveIntrusive(list, particle);
                List_AppendIntrusive(&scene->free, particle);
            } else {
                R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)particle, R_INTERP_FX_QUAD, (uint32_t)i, 0,
                                                (uintptr_t)transform, transform, R_INTERP_FLAG_NONE);
                DrawParticleQuad(transform);
            }
            particle = next;
        }
    }
    Geometry_InvalidateMaterialKeys();
    TextLoad_ResetTextureCache();
}

void Fx_DrawRedParticleQuad(u32 matrixAddress) {
    BeginParticleQuads(200, 0, 0, 150);
    DrawParticleQuad(GUEST_PTR(matrixAddress, const void *));

    Geometry_InvalidateMaterialKeys();
    TextLoad_ResetTextureCache();
}

void Fx_UpdateEffectLists(s32 owner) {
    g_particleQuadDisplayListState = 0;
    if (g_gameSession.clockPaused == 0) {
#if __SIZEOF_POINTER__ > 4
        Fx_UpdateAttachedEffects(GUEST_PTR(owner, void *));
#else
#line 208
        Fx_UpdateAttachedEffects((void *)owner);
#endif
#line 209
        Fx_UpdateTimedCallbacks(GUEST_PTR(owner, void *));
#line 210
    }
}

s32 Fx_AllocateRibbonVertices(void *vertexPool, s32 vertexCount)
{
    struct RibbonVertexPool *pool = vertexPool;
    s32 avail;
    s32 head;

    avail = pool->remaining;
    if (avail < vertexCount) {
        return 0;
    }
#if __SIZEOF_POINTER__ > 4
    head = ((s32)GUEST_GET_WORD(pool->next));
#else
#line 223
    head = (s32)pool->next;
#endif
#line 224
#if __SIZEOF_POINTER__ > 4
    pool->remaining = avail - vertexCount;
#else
#line 224
    pool->remaining = avail - vertexCount;
#endif
#line 225
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(pool->next, GUEST_GET(pool->next, Vtx *) + vertexCount);
#else
#line 225
    pool->next += vertexCount;
#endif
#line 226
    return head;
}

/** Reset the object and compute its trailing-data end pointer. */
void Fx_ResetRibbonVertexPool(void *object) {
    struct RibbonVertexPool *pool = object;
    u32 index = g_lightingBufferIndex;
    pool->state = 0;
    pool->remaining = 300;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(pool->next, pool->vertices[index]);
#else
#line 235
    pool->next = pool->vertices[index];
#endif
#line 236
}

s32 Fx_AllocateRibbonSegment(struct ParticleActorListView *ribbonWorld, s32 ribbon) {
    s32 actors;
    actors = ribbonWorld->particleActors;
    if (actors != 0) {
#if __SIZEOF_POINTER__ > 4
        Lists_Remove(&ribbonWorld->particleActors, GUEST_PTR(actors, ListLink *));
#else
#line 242
        Lists_Remove(&ribbonWorld->particleActors, (ListLink *)actors);
#endif
#line 243
        Lists_Append(GUEST_PTR(ribbon + 64, void *), GUEST_PTR(actors, void *));
#line 244
    }
    return actors;
}

void Fx_FreeRibbonSegment(s32 ribbonWorld, struct ParticleRibbonLifetimeView *ribbon, struct FloatStateB0 *actors) {
    ribbon->length = (f32) (ribbon->length - actors->segmentLength);
    Lists_Remove(&((Node44 *)ribbon)->segments, actors);
    Lists_Append(GUEST_PTR(ribbonWorld + 27280, void *), actors);
#line 252
}

void Fx_RibbonNoop(void) {
}

void Fx_AddActorRibbonSamples(RibbonWorld *ribbonWorld, s32 actor, char *boneMatrices) {
    f32 quadMatrix[16];
    f32 quadScale;
    f32 zero;
    ItemMenuRenderNode *node;

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(ribbonWorld->lists.inactive.head, ItemMenuRenderNode *);
#else
#line 263
    node = ribbonWorld->lists.inactive.head;
#endif
#line 264
    if (node != 0) {
        zero = 0.0f;
        quadScale = g_particleQuadMatrixScale;
        do {
#if __SIZEOF_POINTER__ > 4
            if (((s32)GUEST_GET_WORD(node->object)) == actor && node->value > zero) {
#else
#line 268
            if ((s32)node->object == actor && node->value > zero) {
#endif
#line 269
#if __SIZEOF_POINTER__ > 4
                CopyMatrix(quadMatrix, (f32 *)(boneMatrices + (GUEST_GET(node->node, struct EffectBoneNode *)->matrixIndex << 6)));
#else
#line 269
                CopyMatrix(quadMatrix, (f32 *)(boneMatrices + (node->node->matrixIndex << 6)));
#endif
#line 270
                ScaleMatrixLocal(quadMatrix, quadScale, quadScale, quadScale);
                Graphu64_ClampMatrixToFixedRange(quadMatrix);
                Linked_AppendRibbonSegment(ribbonWorld, node, quadMatrix);
            }
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(node->next, ItemMenuRenderNode *);
#else
#line 274
            node = node->next;
#endif
#line 275
        } while (node != 0);
    }
}

void Fx_AddParticleRibbonSamples(ParticleRibbonStorageView *ribbonWorld, Shared_Particle *particle, PackedMatrixWords *packedMatrixWords) {
    f32 local[16];
    f32 scale;
    f32 zero;
    ParticleRibbonNodeView *node;

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(ribbonWorld->ribbonStorage, ParticleRibbonNodeView *);
#else
#line 285
    node = ribbonWorld->ribbonStorage;
#endif
#line 286
    if (node != 0) {
        zero = 0.0f;
        do {
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(node->samples, Shared_Particle *)== particle &&
#else
#line 289
            if (node->samples == particle &&
#endif
#line 290
                node->time > zero &&
                node->time > zero) {
                Graphu64_ConvertMatrixToFloat(local, packedMatrixWords);
                scale = g_particleRibbonActorScale;
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(particle->desc, struct Shared_ParticleDesc *)->renderModel != 0) {
#else
#line 294
                if (particle->desc->renderModel != 0) {
#endif
#line 295
                    scale = g_particleRibbonSpecialActorScale;
                }
                ScaleMatrixLocal(local, scale, scale, scale);
                Graphu64_ClampMatrixToFixedRange(local);
                Linked_AppendRibbonSegment(ribbonWorld, node, local);
            }
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(node->next, ParticleRibbonNodeView *);
#else
#line 301
            node = node->next;
#endif
#line 302
        } while (node != 0);
    }
}

void Fx_DetachEffectOwner(SwooshAttachmentOwnerView *owner, int object) {
    float minimumValue;
    u8 effectReferenceCount;
    u8 ribbonReferenceCount;
    void *attachedObject;
    void *secondaryObject;
    void *effect;

#if __SIZEOF_POINTER__ > 4
    effect = GUEST_GET(owner->head, void *);
#else
#line 314
    effect = owner->head;
#endif
#line 315
    if (effect != 0) {
        do {
#if __SIZEOF_POINTER__ > 4
            attachedObject = GUEST_GET(((struct ParticleSwooshAttachment *)effect)->object, void *);
#else
#line 317
            attachedObject = ((struct ParticleSwooshAttachment *)effect)->object;
#endif
#line 318
#if __SIZEOF_POINTER__ > 4
            if (GUEST_WORD(int, attachedObject) == object) {
#else
#line 318
            if ((int)attachedObject == object) {
#endif
#line 319
                if (attachedObject != 0) {
                    if (((struct ParticleSwooshAttachment *)effect)->flags & 1) {
                        effectReferenceCount = ((Entity1DC *)attachedObject)->effectReferenceCount;
                        if (effectReferenceCount != 0) {
                            ((Entity1DC *)attachedObject)->effectReferenceCount = (u8)(effectReferenceCount - 1);
                        }
                    }
                    if (((struct ParticleSwooshAttachment *)effect)->flags & 2) {
#if __SIZEOF_POINTER__ > 4
                        secondaryObject = GUEST_GET(((struct ParticleSwooshAttachment *)effect)->object, void *);
#else
#line 327
                        secondaryObject = ((struct ParticleSwooshAttachment *)effect)->object;
#endif
#line 328
                        ribbonReferenceCount = ((Entity1DC *)secondaryObject)->ribbonReferenceCount;
                        if (ribbonReferenceCount != 0) {
                            ((Entity1DC *)secondaryObject)->ribbonReferenceCount = (u8)(ribbonReferenceCount - 1);
                        }
                    }
                }
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(((struct ParticleSwooshAttachment *)effect)->object, 0);
#else
#line 334
                ((struct ParticleSwooshAttachment *)effect)->object = 0;
#endif
#line 335
#if __SIZEOF_POINTER__ > 4
                minimumValue = GUEST_GET(((struct ParticleSwooshAttachment *)effect)->node, struct EffectBoneNode *)->value;
#else
#line 335
                minimumValue = ((struct ParticleSwooshAttachment *)effect)->node->value;
#endif
#line 336
                if (((struct ParticleSwooshAttachment *)effect)->value < minimumValue) {
                    ((struct ParticleSwooshAttachment *)effect)->value = minimumValue;
                }
            }
#if __SIZEOF_POINTER__ > 4
            effect = GUEST_GET(((struct ParticleSwooshAttachment *)effect)->next, void *);
#else
#line 340
            effect = ((struct ParticleSwooshAttachment *)effect)->next;
#endif
#line 341
        } while (effect != 0);
    }
}

void Fx_ResetEffectContribution(EffectContribution *contribution, s32 effectId)
{
  contribution->scale = (f32) g_effectContributionInitialScale;
  contribution->id = effectId;
  contribution->state = 0;
  contribution->stateC = 0;
  contribution->state10 = 0;
  contribution->weight = 0;
  contribution->x = 0;
  contribution->y = 0;
  contribution->z = 0;
}
