#include "COMMON/WORLD.H"
#include <stddef.h>
#include <string.h>
#include "include_asm.h"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/OBJRECAT18V6.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/NATIVE_EFFECT.H"
#include "RENDER/RIBBON_DRAW.H"
#include "COMMON/SELF.H"
#include "COMMON/WEAPON_MARKER_AND_PROFILE_VIEWS.H"
#include "COMMON/SESSIONHANDLERROW.H"
#include "COMMON/TRIPLE.H"
#include "RENDER/LINKED_BUILDCOLOREDRIBBONVERTICES.H"
#include "LISTS/LISTS.H"
#include "renderer/r_interp.h"
#include "PORT/GAME_FAIL.H"
#include "qcommon/com_rng.h"

/* Detaches an entity from linked effects while preserving their transforms and lifetimes; the unsigned offset-to-pointer cast preserves matrix-address scheduling and addition operand order. */
extern void Graphu64_ConvertMatrixToFixed(void *, void *);
extern void Graphu64_ConvertMatrixToFloat(void *, void *);
extern void Graphu64_ClampMatrixToFixedRange(void *);
extern void Graphu64_GetMatrixTranslation(void *, void *);
extern void Graphu64_GetMatrixScale(void *, void *);
extern void ScaleMatrixLocal(void *, f32, f32, f32);
extern void *Fx_AppendRibbonSegment(void *, void *, void *);

void Fx_DrawColoredRibbon(RibbonWorld *pool, ItemMenuRenderNode *actor, GameplayCamera *camera) {
    Morph storage;
    Morph *morph = &storage;
    RibbonSegment *segment, *next;
    Vtx *vertices;
    u32 count;
    ((morph->blends) = (((struct CROMSwoosh_t *)(actor->node))->blends));
#line 29
    morph->count = ((struct CROMSwoosh_t *)(actor->node))->count;
#line 30
    if (actor->flags & 2) { morph->first = actor->first; morph->second = actor->second; }
    else { morph->first = actor->first; morph->second = actor->first; }
    Effect_SetUntextured();
    Effect_SetMix(R_MIX_MODULATE);
    Effect_SetPrim(255, 255, 255, 255);
    morph->scaleS = ((struct CROMSwoosh_t *)(actor->node))->scaleS * g_coloredRibbonTextureCoordinateScale;
#line 33
    morph->scaleT = ((struct CROMSwoosh_t *)(actor->node))->scaleT * g_coloredRibbonTextureCoordinateScale;
#line 34
    segment = actor->tail;
#line 35
    next = segment->prev;
#line 36
    count = ((struct CROMSwoosh_t *)(actor->node))->count;
#line 37
    R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)segment, R_INTERP_RIBBON, 0, (uint64_t)(uintptr_t)actor,
                                    (uintptr_t)&segment->matrices[g_lightingBufferIndex],
                                    &segment->matrices[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
    while (segment != 0 && next != 0 && 0.0f < segment->value && 0.0f < next->value) {
        vertices = ((Vtx *)(Fx_AllocateRibbonVertices(pool, count)));
#line 41
        if (vertices == 0) break;
        Fx_BuildColoredRibbonVertices(actor, segment, vertices, &storage);
        const void *first = vertices;
        R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)next, R_INTERP_RIBBON, 0, (uint64_t)(uintptr_t)actor,
                                        (uintptr_t)&next->matrices[g_lightingBufferIndex],
                                        &next->matrices[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
        vertices = ((Vtx *)(uintptr_t)(Fx_AllocateRibbonVertices(pool, count)));
#line 46
        if (vertices == 0) return;
        Fx_BuildColoredRibbonVertices(actor, next, vertices, &storage);
        Effect_SetOwner((uint64_t)(uintptr_t)segment);
        Effect_Check(Effect_DrawRibbon(first, vertices, &segment->matrices[g_lightingBufferIndex],
                                       &next->matrices[g_lightingBufferIndex], count,
                                       ((struct CROMSwoosh_t *)(actor->node))->closed != 0));
        segment = next;
        next = segment->prev;
#line 65

    }
}

/* A drawn frame pick uses the ribbon generator and never moves the match stream. */
static s32 ribbon_random_frame(s32 count) {
    u32 frame;

    if (count <= 0 ||
        motech_rng_range_u32(Com_RngLocal(COM_RNG_RIBBON), 0, (u32)count, &frame) != MOTECH_OK) {
        G_Fatal("the ribbon frame draw refused a frame count of %d", count);
    }
    return (s32)frame;
}

/* Selects a frame using clamping, looping, ping-pong or random playback. The ribbon keeps the end point in count_up,
   the playback position in total and a random frame in cachedFrame. */
s32 Fx_SelectAnimationFrame(ItemMenuRenderNode *state,
                     AnimationFrameDefinition *definition, s32 *frame_count) {
    s32 frame = (s32)state->total;
    s32 *selected = &frame;
    s32 value;

    switch (definition->mode) {
    case 0:
        value = *frame_count - 1;
        if (*selected >= value) {
            *selected = value;
            state->count_up = (f32)*frame_count;
        }
        break;
    case 1:
        if (*selected >= *frame_count) {
            *selected = *frame_count - 1;
        }
        break;
    case 2:
        *selected %= *frame_count;
        break;
    case 3:
        value = *frame_count * 2 - 2;
        if (value > 0) {
            value = *selected % value;
        } else {
            value = 0;
        }
        *selected = value;
        if (value >= *frame_count) {
            s32 reflected = *frame_count * 2;
            s32 adjusted = value + 2;
            *selected = reflected - adjusted;
        }
        break;
    case 4:
        *selected = ribbon_random_frame(*frame_count);
        break;
    case 5:
        if (state->cachedFrame == -1) {
            state->cachedFrame = ribbon_random_frame(*frame_count);
        }
        *selected = state->cachedFrame;
        break;
    }
    return frame;
}

void Fx_DetachParticleSwooshes(RibbonWorld *effectWorld, Shared_Particle *detachedEntity) {
    f32 localMatrix[16];
    f32 minimumLifetime;
    f32 scale;
    f32 entityScale;
    s32 effectFlags;
    u8 effectReferences;
    u8 ribbonReferences;
    Shared_Particle *attachedEntity;
    Shared_Particle *ribbonEntity;
    RibbonSegment *segment;
    ItemMenuRenderNode *ribbon;
    ribbon = effectWorld->lists.inactive.head;
#line 142
    if (ribbon != 0) {
        do {
            effectFlags = ribbon->flags;
            if (effectFlags & 8) {
                segment = ribbon->vertices;
#line 147
                if (segment != 0) {
loop_4:
                    if (segment->attachedEntity == detachedEntity) {
#line 150
                        if (detachedEntity != 0) {
                            if (detachedEntity == (void *)-1) {
                                memcpy(segment->matrices[g_lightingBufferIndex], segment->matrices[g_lightingBufferIndex ^ 1], sizeof segment->matrices[0]);
                                segment->attachedEntity = 0;
#line 154
                            } else {
                                Graphu64_ConvertMatrixToFloat(&localMatrix, &detachedEntity->mtx[g_lightingBufferIndex]);
                                scale = g_detachedRibbonActorScale;
                                if (detachedEntity->desc->rangeModeFlag != 0) {
#line 158
                                    scale = g_detachedRibbonSpecialActorScale;
                                }
                                ScaleMatrixLocal(&localMatrix, scale, scale, scale);
                                Graphu64_ClampMatrixToFixedRange(&localMatrix);
                                Graphu64_GetMatrixTranslation(&localMatrix, &segment->position);
                                if (ribbon->flags & 4) {
                                    Graphu64_GetMatrixScale(&localMatrix, &segment->scale);
                                } else {
                                    Graphu64_ConvertMatrixToFixed(&localMatrix, segment->matrices[g_lightingBufferIndex]);
                                }
                            }
                            segment->value = (f32) ((DefC *)(ribbon->node))->segmentLifetime;
#line 170
                        }
                        segment->attachedEntity = (void *)-1;
#line 172
                    }
                    segment = segment->next;
#line 174
                    if (segment != 0) {
                        goto loop_4;
                    }
                }
            } else if (ribbon->object == detachedEntity) {
#line 179
                if (effectFlags & 2) {
                    PackedMatrixWords *matrix = &detachedEntity->mtx[g_lightingBufferIndex];
#line 183
                    if (ribbon->value > 0.0f) {
                    Graphu64_ConvertMatrixToFloat(&localMatrix, matrix);
                    entityScale = g_detachedRibbonEntityScale;
                    if (detachedEntity->desc->rangeModeFlag != 0) {
#line 188
                        entityScale = g_detachedRibbonSpecialEntityScale;
                    }
                    ScaleMatrixLocal(&localMatrix, entityScale, entityScale, entityScale);
                    Graphu64_ClampMatrixToFixedRange(&localMatrix);
                    Fx_AppendRibbonSegment(&g_actorParticleScene, ribbon, &localMatrix);
                }
                }
                attachedEntity = ribbon->object;
#line 196
                if (attachedEntity != 0) {
                    if (ribbon->flags & 1) {
                        effectReferences = attachedEntity->releaseRequested;
                        if (effectReferences != 0) {
                            attachedEntity->releaseRequested = (u8) (effectReferences - 1);
                        }
                    }
                    if (ribbon->flags & 2) {
                        ribbonEntity = ribbon->object;
#line 205
                        ribbonReferences = ribbonEntity->activeSwooshes;
                        if (ribbonReferences != 0) {
                            ribbonEntity->activeSwooshes = (u8) (ribbonReferences - 1);
                        }
                    }
                }
                ((ribbon->object) = (void *)(0));
#line 212
                minimumLifetime = ((DefC *)(ribbon->node))->minimumLifetime;
#line 213
                if (ribbon->value < minimumLifetime) {
                    ribbon->value = minimumLifetime;
                }
            }
            ribbon = ribbon->next;
#line 218
        } while (ribbon != 0);
    }
}

#include "TYPES.H"

typedef struct EffectResource {
    f32 value; char pad04[0xC]; s16 attachment; char pad12[0xD]; u8 first, second;
} EffectResource;
_Static_assert(sizeof(EffectResource) == 36, "pack record");
extern EffectResource *Scene_GetLinkedResourceSection(void *, s32);
extern void Lists_ClearHeader(void *);
extern void Textload_LocateTextureResource(void *, s32);
extern void Particle_EncodeRenderLayer(void *, void *);
extern void Graphu64_IdentityMatrix(void *);

static inline ItemMenuRenderNode *FX_FIND_NODE(RibbonWorld *world, Shared_Particle *actor) {
    ItemMenuRenderNode *it;
    void *owner = actor->owner;
    s32 kind = actor->inst.type;
    for (it = world->lists.inactive.head; it; it = it->next) {
        if (it->object == owner && it->contextId == kind) return it;
    }
    return 0;
}
void Fx_AttachActorRibbon(RibbonWorld *world, Shared_Particle *actor, s32 resourceId) {
    ItemMenuRenderNode *node;
    EffectResource *resource;
    void *first, *second;
    f32 matrix[4][4];
    RibbonSegment *instance;
    if (actor->desc->flags & 0x10000) {
        node = FX_FIND_NODE(world, actor);
    } else {
        node = 0;
    }
    if (!node) {
        node = (ItemMenuRenderNode *)Lists_MoveHeadToInactiveList((struct Lists18 *)&world->lists);
        if (node) {
        resource = Scene_GetLinkedResourceSection(&g_world, resourceId);
        first = (void *)g_ribbonBlendResourceTable[resource->first];
        second = (void *)g_ribbonBlendResourceTable[resource->second];
        Lists_ClearHeader(&node->vertices);
        node->flags = 2;
        if (actor->desc->flags & 0x10000) {
            node->flags = 10;
            node->object = actor->owner;
            node->contextId = actor->inst.type;
        } else {
            node->object = actor;
            node->contextId = -1;
        }
        node->node = resource;
        node->first = first;
        node->second = second;
        node->value = resource->value;
        node->phase = 0;
        node->renderMode = resource->attachment;
        node->length = 0;
        node->clearedWord = 0;
        node->count_up = 0;
        node->total = 0;
        node->cachedFrame = -1;
        if (node->renderMode != -1) {
            Textload_LocateTextureResource(&node->model, node->renderMode);
            if (actor) Particle_EncodeRenderLayer(actor, &node->model);
        }
        }
    }
    if (node) {
    ++actor->activeSwooshes;
    if (actor->desc->flags & 0x10000) {
        Graphu64_IdentityMatrix(matrix);
        instance = Fx_AppendRibbonSegment(world, node, matrix);
        if (instance) instance->attachedEntity = actor;
    }
    }
}

extern void TextLoad_ResetTextureCache(void);
extern void Fx_UpdateLinkedNodeTransforms(ItemMenuRenderNode *ribbon);
extern void Fx_UpdateRibbonMatrices(ItemMenuRenderNode *ribbon, GameplayCamera *camera);
extern void Fx_DrawTexturedRibbon(RibbonWorld *pool, ItemMenuRenderNode *ribbon, GameplayCamera *camera);
/* Updates one ribbon's linked transforms and points, then draws it once it has at least two points. */
static inline void Render_DrawLinkedRibbon(RibbonWorld *pool, ItemMenuRenderNode *ribbon, GameplayCamera *camera) {
    if (ribbon->flags & 8) {
        Fx_UpdateLinkedNodeTransforms(ribbon);
    }
    if (ribbon->flags & 4) {
        Fx_UpdateRibbonMatrices(ribbon, camera);
    }
    if (ribbon->vertexCount >= 2) {
        if (ribbon->renderMode >= 0) {
            Fx_DrawTexturedRibbon(pool, ribbon, camera);
        } else {
            Fx_DrawColoredRibbon(pool, ribbon, camera);
        }
    }
}
/* Builds the arena's ribbon display list once and replays it afterwards: the first call opens a branch list
 * (patched at the end to jump over the body), sets the fixed render state, then updates and draws every ribbon,
 * those with a negative layer first and positive layers second. */
void Fx_DrawLinkedGeometry(RibbonWorld *pool, GameplayCamera *camera) {
    ItemMenuRenderNode *ribbon;
    Geometry_InvalidateMaterialKeys();
    TextLoad_ResetTextureCache();
    Effect_Begin();
    Effect_SetBlend(R_BLEND_ALPHA);
    Effect_SetZbuffer(true);
    Effect_SetVertexColor(true);
    Effect_SetUntextured();
    for (ribbon = pool->lists.inactive.head; ribbon != 0; ribbon = ribbon->next) {
#line 360
        if (ribbon->renderMode < 0) Render_DrawLinkedRibbon(pool, ribbon, camera);
    }
    for (ribbon = pool->lists.inactive.head; ribbon != 0; ribbon = ribbon->next) {
#line 363
        if (ribbon->renderMode > 0) Render_DrawLinkedRibbon(pool, ribbon, camera);
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
