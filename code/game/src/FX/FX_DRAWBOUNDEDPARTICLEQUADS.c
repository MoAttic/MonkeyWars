#include "PORT/STORAGE_VIEW.H"
#include "RSP/RANDOM_DIRECTION_AND_AFFINE_MATH.H"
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
extern void R_CaptureMaterialIntensity(const void *texels, unsigned int width, unsigned int height);
extern void R_CaptureMaterialCombine(unsigned int mode);
extern void R_CaptureMaterialRender(unsigned int c1, unsigned int c2);
extern void R_CaptureMaterialScale(unsigned int scale_s, unsigned int scale_t);


extern void Graphu64_CrossVectors(CVector3 *out, CVector3 *a, CVector3 *b);


extern void Graphu64_ScaleVector(CVector3 *out, CVector3 *in, f32 scale);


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

    magnitude = R_Sqrtf((cross.x * cross.x) +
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
        trig = R_Sinf(angle);
        result.x = cross.x * trig;
        result.y = cross.y * trig;
        result.z = cross.z * trig;
        g_turretAimSine = trig;
        result.w = R_Cosf(angle);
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
    SubmitParticleQuad(((const void *)(g_displayListCursor)), g_particleQuadVertices);
}

void Fx_DrawBoundedParticleQuads(RibbonWorld *scene) {
    Particle *particle;
    Particle *next;
    IntrusiveList *list;
    f32 pos[3];
    s32 i;

    if (scene->recordList.count == 100) {
        return;
    }
    BeginParticleQuads(255, 255, 255, 200);
    for (i = 0; i < 10; i++) {
        list = &scene->cells[i];
        particle = ((Particle *)(list->head));
#line 138
        while (particle != 0) {
            Transform *transform = &particle->transform;

            next = ((Particle *)(particle->next));
#line 142
            pos[0] = transform->position[0];
            pos[1] = transform->position[1];
            pos[2] = transform->position[2];
            if (!(pos[0] < g_cameraVolumeBounds.max.x && pos[1] < g_cameraVolumeBounds.max.y && pos[2] < g_cameraVolumeBounds.max.z && g_cameraVolumeBounds.min.x <= pos[0] &&
                  g_cameraVolumeBounds.min.y <= pos[1] && g_cameraVolumeBounds.min.z <= pos[2])) {
                List_RemoveIntrusive(list, particle);
                List_AppendIntrusive(&scene->recordList, particle);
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

void Fx_DrawRedParticleQuad(const void * matrixAddress) {
    BeginParticleQuads(200, 0, 0, 150);
    DrawParticleQuad(((const void *)(uintptr_t)(matrixAddress)));

    Geometry_InvalidateMaterialKeys();
    TextLoad_ResetTextureCache();
}

void Fx_UpdateEffectLists(void *owner) {
    g_particleQuadDisplayListState = 0;
    if (g_gameSession.clockPaused == 0) {
        Fx_UpdateAttachedEffects(((void *)(owner)));
#line 209
        Fx_UpdateTimedCallbacks(((void *)(owner)));
#line 210
    }
}

void *Fx_AllocateRibbonVertices(void *vertexPool, s32 vertexCount)
{
    struct RibbonVertexPool *pool = vertexPool;
    s32 avail;
    s32 head;

    avail = pool->remaining;
    if (avail < vertexCount) {
        return 0;
    }
    head = pool->next;
#line 224
    pool->remaining = avail - vertexCount;
#line 225
    ((pool->next) = (((Vtx *)(pool->next)) + vertexCount));
#line 226
    return head;
}

/** Reset the object and compute its trailing-data end pointer. */
void Fx_ResetRibbonVertexPool(void *object) {
    struct RibbonVertexPool *pool = object;
    u32 index = g_lightingBufferIndex;
    pool->state = 0;
    pool->remaining = 300;
    ((pool->next) = (pool->vertices[index]));
#line 236
}

s32 Fx_AllocateRibbonSegment(struct ParticleActorListView *ribbonWorld, s32 ribbon) {
    s32 actors;
    actors = ribbonWorld->particleActors;
    if (actors != 0) {
        Lists_Remove(&ribbonWorld->particleActors, ((ListLink *)(actors)));
#line 243
        Lists_Append(((void *)(ribbon + 64)), ((void *)(actors)));
#line 244
    }
    return actors;
}

void Fx_FreeRibbonSegment(s32 ribbonWorld, struct ParticleRibbonLifetimeView *ribbon, struct FloatStateB0 *actors) {
    ribbon->length = (f32) (ribbon->length - actors->segmentLength);
    Lists_Remove(&((Node44 *)ribbon)->segments, actors);
    Lists_Append(((void *)(ribbonWorld + 27280)), actors);
#line 252
}

void Fx_RibbonNoop(void) {
}

void Fx_AddActorRibbonSamples(RibbonWorld *ribbonWorld, void *actor, char *boneMatrices) {
    f32 quadMatrix[16];
    f32 quadScale;
    f32 zero;
    ItemMenuRenderNode *node;

    node = ((ItemMenuRenderNode *)(ribbonWorld->lists.inactive.head));
#line 264
    if (node != 0) {
        zero = 0.0f;
        quadScale = g_particleQuadMatrixScale;
        do {
            if (node->object == actor && node->value > zero) {
#line 269
                CopyMatrix(quadMatrix, (f32 *)(boneMatrices + (((struct EffectBoneNode *)(node->node))->matrixIndex << 6)));
#line 270
                ScaleMatrixLocal(quadMatrix, quadScale, quadScale, quadScale);
                Graphu64_ClampMatrixToFixedRange(quadMatrix);
                Linked_AppendRibbonSegment(ribbonWorld, node, quadMatrix);
            }
            node = ((ItemMenuRenderNode *)(node->next));
#line 275
        } while (node != 0);
    }
}

void Fx_AddParticleRibbonSamples(ParticleRibbonStorageView *ribbonWorld, Shared_Particle *particle, PackedMatrixWords *packedMatrixWords) {
    f32 local[16];
    f32 scale;
    f32 zero;
    ParticleRibbonNodeView *node;

    node = ((ParticleRibbonNodeView *)(ribbonWorld->ribbonStorage));
#line 286
    if (node != 0) {
        zero = 0.0f;
        do {
            if (((Shared_Particle *)(node->samples))== particle &&
#line 290
                node->time > zero &&
                node->time > zero) {
                Graphu64_ConvertMatrixToFloat(local, packedMatrixWords);
                scale = g_particleRibbonActorScale;
                if (((struct Shared_ParticleDesc *)(particle->desc))->renderModel != 0) {
#line 295
                    scale = g_particleRibbonSpecialActorScale;
                }
                ScaleMatrixLocal(local, scale, scale, scale);
                Graphu64_ClampMatrixToFixedRange(local);
                Linked_AppendRibbonSegment(ribbonWorld, node, local);
            }
            node = ((ParticleRibbonNodeView *)(node->next));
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

    effect = ((void *)(owner->head));
#line 315
    if (effect != 0) {
        do {
            attachedObject = ((void *)(((struct ParticleSwooshAttachment *)effect)->object));
#line 318
            if (((int)(attachedObject)) == object) {
#line 319
                if (attachedObject != 0) {
                    if (((struct ParticleSwooshAttachment *)effect)->flags & 1) {
                        effectReferenceCount = ((Entity1DC *)attachedObject)->effectReferenceCount;
                        if (effectReferenceCount != 0) {
                            ((Entity1DC *)attachedObject)->effectReferenceCount = (u8)(effectReferenceCount - 1);
                        }
                    }
                    if (((struct ParticleSwooshAttachment *)effect)->flags & 2) {
                        secondaryObject = ((void *)(((struct ParticleSwooshAttachment *)effect)->object));
#line 328
                        ribbonReferenceCount = ((Entity1DC *)secondaryObject)->ribbonReferenceCount;
                        if (ribbonReferenceCount != 0) {
                            ((Entity1DC *)secondaryObject)->ribbonReferenceCount = (u8)(ribbonReferenceCount - 1);
                        }
                    }
                }
                ((((struct ParticleSwooshAttachment *)effect)->object) = (void *)(0));
#line 335
                minimumValue = ((struct EffectBoneNode *)(((struct ParticleSwooshAttachment *)effect)->node))->value;
#line 336
                if (((struct ParticleSwooshAttachment *)effect)->value < minimumValue) {
                    ((struct ParticleSwooshAttachment *)effect)->value = minimumValue;
                }
            }
            effect = ((void *)(((struct ParticleSwooshAttachment *)effect)->next));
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
