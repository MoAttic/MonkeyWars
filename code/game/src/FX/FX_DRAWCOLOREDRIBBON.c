/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Ribbons of the effect world: the coloured ribbon draw, the animation frame pick, the attach and detach of the
 * ribbons that follow a particle, and the pass that draws every live ribbon of a view.
 */
#include "COMMON/FIXED_STEP.H"
#include "COMMON/WORLD.H"
#include <limits.h>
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
#include "SCENE/MATCH_TEXTURES.H"
#include "FX/FX_DRAWCOLOREDRIBBON.H"
#include "qcommon/com_opaque.h"

extern void Graphu64_ConvertMatrixToFixed(void *, void *);
extern void Graphu64_ConvertMatrixToFloat(void *, void *);
extern void Graphu64_ClampMatrixToFixedRange(void *);
extern void Graphu64_GetMatrixTranslation(void *, void *);
extern void Graphu64_GetMatrixScale(void *, void *);
extern void ScaleMatrixLocal(void *, f32, f32, f32);
extern void *Fx_AppendRibbonSegment(void *, void *, void *);
extern void Fx_DetachEffectObject(ItemMenuRenderNode *state);

/* True when the ribbon has a pool to draw from, a description and a segment. */
static bool colored_ribbon_drawable(const RibbonWorld *pool, const ItemMenuRenderNode *actor) {
    if (pool == 0 || actor == 0) {
        return false;
    }
    return actor->node != 0 && actor->tail != 0;
}

/* True while both ends of a strip are there and alive. */
static bool colored_pair_live(const RibbonSegment *segment, const RibbonSegment *next) {
    if (segment == 0 || next == 0) {
        return false;
    }
    return 0.0f < segment->value && 0.0f < next->value;
}

void Fx_DrawColoredRibbon(RibbonWorld *pool, ItemMenuRenderNode *actor, GameplayCamera *camera) {
    Morph storage;
    RibbonSegment *segment, *next;
    const struct CROMSwoosh_t *track;
    Vtx *vertices;
    s32 count;

    (void)camera;
    if (!colored_ribbon_drawable(pool, actor)) {
        return;
    }
    track = actor->node;
    count = track->count;
    /* A cross section of fewer than two corners spans no strip. */
    if (count < 2) {
        return;
    }
    /* The blend records follow the header, one per corner, past the one-record member. */
    storage.blends = (u8 *)actor->node + offsetof(struct CROMSwoosh_t, blends);
    storage.count = count;
    storage.first = actor->first;
    storage.second = (actor->flags & 2u) ? actor->second : actor->first;
    Effect_SetUntextured();
    Effect_SetMix(R_MIX_MODULATE);
    Effect_SetPrim(255, 255, 255, 255);
    storage.scaleS = (f32)track->scaleS * g_coloredRibbonTextureCoordinateScale;
    storage.scaleT = (f32)track->scaleT * g_coloredRibbonTextureCoordinateScale;
    segment = actor->tail;
    next = segment->prev;
    R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)segment, R_INTERP_RIBBON, 0, (uint64_t)(uintptr_t)actor,
                                    (uintptr_t)&segment->matrices[g_lightingBufferIndex],
                                    &segment->matrices[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
    while (colored_pair_live(segment, next)) {
        vertices = Fx_AllocateRibbonVertices(pool, count);
        if (vertices == 0) break;
        Fx_BuildColoredRibbonVertices(actor, segment, vertices, &storage);
        const void *first = vertices;
        R_InterpGlobalRecordPackedFixed((uint64_t)(uintptr_t)next, R_INTERP_RIBBON, 0, (uint64_t)(uintptr_t)actor,
                                        (uintptr_t)&next->matrices[g_lightingBufferIndex],
                                        &next->matrices[g_lightingBufferIndex], R_INTERP_FLAG_NONE);
        vertices = Fx_AllocateRibbonVertices(pool, count);
        if (vertices == 0) break;
        Fx_BuildColoredRibbonVertices(actor, next, vertices, &storage);
        Effect_SetOwner((uint64_t)(uintptr_t)segment);
        Effect_Check(Effect_DrawRibbon(first, vertices, &segment->matrices[g_lightingBufferIndex],
                                       &next->matrices[g_lightingBufferIndex], (uint32_t)count, track->closed != 0));
        segment = next;
        next = segment->prev;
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

/* The whole part of the playback position, held in the range of a frame counter. */
static s32 ribbon_playback_frame(f32 position) {
    if (!(position > 0.0f)) {
        return 0;
    }
    if (position >= 2147483648.0f) {
        return INT_MAX;
    }
    return (s32)position;
}

/* The strip runs forward and back, so one round is twice the frames less the two ends. */
static s32 ribbon_pingpong_frame(s32 frame, s32 count) {
    const long long period = (long long)count * 2 - 2;
    const long long step = period > 0 ? frame % period : 0;
    return (s32)(step >= count ? period - step : step);
}

/* The playback modes that draw a random frame: one anew each thirtieth of a second, and one kept for the life of the ribbon. */
enum { RIBBON_RANDOM_EACH_FRAME = 4, RIBBON_RANDOM_KEPT = 5 };

void Fx_AdvanceRibbonFrame(ItemMenuRenderNode *state) {
    const AnimationFrameDefinition *const definition = state->node;
    if (definition->mode == RIBBON_RANDOM_EACH_FRAME && Game_TimerStep(&state->frameSeconds, (float)g_tickSeconds, Game_StepSeconds(GAME_AUTHORED_STEP))) {
        state->cachedFrame = -1;
    }
}

/* Selects a frame using clamping, looping, ping-pong or random playback. The ribbon keeps the end point in count_up,
   the playback position in total and a random frame in cachedFrame. */
s32 Fx_SelectAnimationFrame(ItemMenuRenderNode *state,
                     AnimationFrameDefinition *definition, s32 *frame_count) {
    s32 frame;
    s32 count;

    const bool missing = state == 0 || definition == 0;
    if (missing || frame_count == 0 || *frame_count <= 0) {
        G_Fatal("the ribbon frame pick has no frame to choose from");
    }
    count = *frame_count;
    frame = ribbon_playback_frame(state->total);
    switch (definition->mode) {
    case 0:
        if (frame >= count - 1) {
            frame = count - 1;
            state->count_up = (f32)count;
        }
        break;
    case 1:
        if (frame >= count) {
            frame = count - 1;
            state->count_up = (f32)count;
        }
        break;
    case 2:
        frame %= count;
        break;
    case 3:
        frame = ribbon_pingpong_frame(frame, count);
        break;
    case RIBBON_RANDOM_EACH_FRAME:
    case RIBBON_RANDOM_KEPT:
        if (state->cachedFrame == -1) {
            state->cachedFrame = ribbon_random_frame(count);
        }
        frame = state->cachedFrame;
        break;
    default:
        break;
    }
    return frame;
}

/* The float matrix of a particle, scaled to the size its model is drawn at. */
static void ribbon_particle_matrix(f32 *matrix, Shared_Particle *particle, f32 plain, f32 modelled) {
    const f32 scale = particle->desc->rangeModeFlag != 0 ? modelled : plain;

    Graphu64_ConvertMatrixToFloat(matrix, &particle->mtx[g_lightingBufferIndex]);
    ScaleMatrixLocal(matrix, scale, scale, scale);
    Graphu64_ClampMatrixToFixedRange(matrix);
}

void Fx_DetachParticleSwooshes(RibbonWorld *effectWorld, Shared_Particle *detachedEntity) {
    f32 localMatrix[16];
    RibbonSegment *segment;
    ItemMenuRenderNode *ribbon;

    /* A missing particle would match every ribbon that already let go. */
    if (effectWorld == 0 || detachedEntity == 0) {
        return;
    }
    for (ribbon = effectWorld->lists.inactive.head; ribbon != 0; ribbon = ribbon->next) {
        if (ribbon->flags & 8u) {
            for(segment = ribbon->vertices; segment != 0; segment = segment->next) {
                if (segment->attachedEntity != detachedEntity) {
                    continue;
                }
                ribbon_particle_matrix(localMatrix, detachedEntity, g_detachedRibbonActorScale,
                                       g_detachedRibbonSpecialActorScale);
                Graphu64_GetMatrixTranslation(localMatrix, &segment->position);
                if (ribbon->flags & 4u) {
                    Graphu64_GetMatrixScale(localMatrix, &segment->scale);
                } else {
                    Graphu64_ConvertMatrixToFixed(localMatrix, segment->matrices[g_lightingBufferIndex]);
                }
                segment->value = ((DefC *)ribbon->node)->segmentLifetime;
                /* One more update copies this matrix to the other buffer, then the segment stands on its own. */
                segment->attachedEntity = (void *)-1;
            }
        } else if (ribbon->object == detachedEntity) {
            if ((ribbon->flags & 2u) && ribbon->value > 0.0f) {
                ribbon_particle_matrix(localMatrix, detachedEntity, g_detachedRibbonEntityScale,
                                       g_detachedRibbonSpecialEntityScale);
                Fx_AppendRibbonSegment(&g_actorParticleScene, ribbon, localMatrix);
            }
            Fx_DetachEffectObject(ribbon);
        }
    }
}

typedef struct EffectResource {
    f32 value; char pad04[0xC]; s16 attachment; char pad12[0xD]; u8 first, second;
} EffectResource;
_Static_assert(sizeof(EffectResource) == 36, "pack record");
extern EffectResource *Scene_GetLinkedResourceSection(void *, s32);
extern void Lists_ClearHeader(void *);
extern void Textload_LocateTextureResource(void *, s32);
extern void Graphu64_IdentityMatrix(void *);

s32 Fx_RibbonTexture(s32 ribbon) {
    return Scene_GetLinkedResourceSection(&g_world, ribbon)->attachment;
}

/* The live ribbon the particles of one type and one owner share. */
static ItemMenuRenderNode *ribbon_find_shared(RibbonWorld *world, const Shared_Particle *actor) {
    ItemMenuRenderNode *it;
    const void *owner = actor->owner;
    const s32 kind = actor->inst.type;
    for (it = world->lists.inactive.head; it; it = it->next) {
        if (it->object == owner && it->contextId == kind) return it;
    }
    return 0;
}

/* Takes a ribbon from the pool and sets it up from its pack record. Returns NULL when the pool is empty. */
static ItemMenuRenderNode *ribbon_create(RibbonWorld *world, Shared_Particle *actor, s32 resourceId) {
    ItemMenuRenderNode *node;
    EffectResource *resource;

    node = (ItemMenuRenderNode *)Lists_MoveHeadToInactiveList((struct Lists18 *)&world->lists);
    if (node == 0) {
        return 0;
    }
    resource = Scene_GetLinkedResourceSection(&g_world, resourceId);
    if (resource == 0 || resource->first >= RIBBON_SHAPES || resource->second >= RIBBON_SHAPES) {
        G_Fatal("ribbon record %d names no ribbon shape", resourceId);
    }
    Lists_ClearHeader((void *)&node->vertices);
    if (actor->desc->flags & 0x10000u) {
        node->flags = 10;
        node->object = actor->owner;
        node->contextId = actor->inst.type;
    } else {
        node->flags = 2;
        node->object = actor;
        node->contextId = -1;
    }
    node->node = resource;
    node->first = Com_Opaque(g_ribbonBlendResourceTable[resource->first]);
    node->second = Com_Opaque(g_ribbonBlendResourceTable[resource->second]);
    node->value = resource->value;
    node->phase = 0;
    node->renderMode = resource->attachment;
    node->length = 0;
    node->clearedWord = 0;
    node->count_up = 0;
    node->total = 0;
    node->cachedFrame = -1;
    node->idleSeconds = 0.0f;
    node->frameSeconds = 0.0f;
    if (node->renderMode != -1) {
        Textload_LocateTextureResource(&node->model, node->renderMode);
        node->palette = Particle_TexturePalette(actor);
    }
    return node;
}

void Fx_AttachActorRibbon(RibbonWorld *world, Shared_Particle *actor, s32 resourceId) {
    ItemMenuRenderNode *node;
    f32 matrix[4][4];
    RibbonSegment *instance;
    bool linked;

    if (world == 0 || actor == 0 || actor->desc == 0) {
        return;
    }
    linked = (actor->desc->flags & 0x10000u) != 0;
    node = linked ? ribbon_find_shared(world, actor) : 0;
    if (node == 0) {
        node = ribbon_create(world, actor, resourceId);
    }
    if (node == 0) {
        return;
    }
    ++actor->activeSwooshes;
    if (linked) {
        Graphu64_IdentityMatrix(matrix);
        instance = Fx_AppendRibbonSegment(world, node, matrix);
        if (instance) instance->attachedEntity = actor;
    }
}

extern void TextLoad_ResetTextureCache(void);
extern void Fx_UpdateLinkedNodeTransforms(ItemMenuRenderNode *ribbon);
extern void Fx_UpdateRibbonMatrices(ItemMenuRenderNode *ribbon, GameplayCamera *camera);
extern void Fx_DrawTexturedRibbon(RibbonWorld *pool, ItemMenuRenderNode *ribbon, GameplayCamera *camera);

void Fx_StepLinkedRibbons(RibbonWorld *world) {
    for (ItemMenuRenderNode *ribbon = world->lists.inactive.head; ribbon != 0; ribbon = ribbon->next) {
        if (ribbon->flags & 8u) {
            Fx_UpdateLinkedNodeTransforms(ribbon);
        }
    }
}

/* Turns the points of one ribbon to the camera, then draws it once it has at least two of them. */
static void ribbon_draw_linked(RibbonWorld *pool, ItemMenuRenderNode *ribbon, GameplayCamera *camera) {
    if (ribbon->flags & 4u) {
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

/* Sets the fixed render state, then draws every ribbon, those with a negative layer first and positive layers
 * second. */
void Fx_DrawLinkedGeometry(RibbonWorld *pool, GameplayCamera *camera) {
    ItemMenuRenderNode *ribbon;
    if (pool == 0 || camera == 0) {
        return;
    }
    Geometry_InvalidateMaterialKeys();
    TextLoad_ResetTextureCache();
    Effect_Begin();
    Effect_SetBlend(R_BLEND_ALPHA);
    Effect_SetZbuffer(true);
    Effect_SetVertexColor(true);
    Effect_SetUntextured();
    for (ribbon = pool->lists.inactive.head; ribbon != 0; ribbon = ribbon->next) {
        if (ribbon->renderMode < 0) ribbon_draw_linked(pool, ribbon, camera);
    }
    for (ribbon = pool->lists.inactive.head; ribbon != 0; ribbon = ribbon->next) {
        if (ribbon->renderMode > 0) ribbon_draw_linked(pool, ribbon, camera);
    }
}
