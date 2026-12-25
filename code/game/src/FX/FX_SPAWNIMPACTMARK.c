/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Effect world upkeep: impact marks, timed callbacks, the ribbons that follow an actor or a particle, and the
 * passes that draw them.
 */
#include <math.h>
#include <string.h>
#include "COMMON/VECTOR4F.H"
#include "RENDER/MATERIAL_COLOR_AND_FOG_VIEWS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/OBJRECAT18V6.H"
#include "TYPES.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/S1.H"
#include "COMMON/TRIGGER_AND_FLOAT_VALUE_OPERATIONS.H"
#include "SYSTEM/TIMED_EFFECT_AND_ITEM_MENU_VIEWS.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "SYSTEM/LIST.H"
#include "LISTS/LISTS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "SYSTEM/FX_SPAWNIMPACTMARK.H"
#include "include_asm.h"

/* The number of particle quads and the number of surfaces that keep their own marks. */
enum { FX_MARK_RECORDS = 100, FX_MARK_SURFACES = 10 };

void PitchMatrixLocal(void *, f32);
extern void TranslateMatrix(void *, f32, f32, f32);
void ScaleMatrixLocal(void *, f32, f32, f32);
extern void Graphu64_ConvertMatrixToFixed(void *, void *);
extern s32 Fx_UpdateRibbonLifetime(void *owner, ItemMenuRenderNode *state);
extern float g_frameElapsedTime;
extern void Textload_LocateTextureResource(s32 *resourceOutput, s32 sectionIndex);
extern void Particle_EncodeRenderLayer(void *actor, s32 *resource);
extern s32 g_lightingBufferIndex;
extern void Graphu64_ConvertMatrixToFloat(f32 *, void *);
extern void Graphu64_ClampMatrixToFixedRange(f32 *matrixComponents);
extern void Graphu64_GetMatrixTranslation(void *, void *);
extern void Graphu64_GetMatrixScale(void *matrix, f32 *scaleOutput);
extern void Fx_UpdateLinkedNodeTransforms(void *owner);
extern void Fx_UpdateRibbonMatrices(void *, void *);
extern void Fx_DrawTexturedRibbon(void *, void *, void *);
extern void Fx_DrawColoredRibbon(void *, void *, void *);
extern void Fx_AppendRibbonSegment(void *ribbonOwner, void *attachmentState, f32 *local);

void Fx_AccumulateEffectComponents(EffectColorContribution *contribution) {
    if (contribution == 0) {
        return;
    }
    if (contribution->alpha != 0.0f) {
        g_menuModelFillColor[0] += contribution->red;
        g_menuModelFillColor[1] += contribution->green;
        g_menuModelFillColor[2] += contribution->blue;
        g_menuModelFillColor[3] += contribution->alpha;
    }
    g_menuModelFillColor[4] += contribution->auxiliaryAlpha;
}

/* Clamps to zero and the contribution ceiling. A value that is not a number becomes zero. */
void Fx_ClampScalarRange(f32 *scalarPointer) {
    if (scalarPointer == 0) {
        return;
    }
    if (!(*scalarPointer >= 0.0f)) {
        *scalarPointer = 0.0f;
    } else if (g_effectContributionInitialScale[1] < *scalarPointer) {
        *scalarPointer = g_effectContributionInitialScale[1];
    }
}

void Fx_AddTimedCallback(void *owner, void (*callback)(void *), void *data, s32 remainingCalls, f32 interval) {
    RibbonWorld *world = owner;
    TimedEffect *timer;

    /* An interval that is not a number would leave the timer waiting for ever. */
    if (world == 0 || callback == 0 || interval != interval) {
        return;
    }
    timer = (TimedEffect *)Lists_MoveHeadToInactiveList((struct Lists18 *)&world->timerLists);
    if (timer) {
        timer->callback = callback;
        timer->data = data;
        timer->remainingTime = 0;
        timer->interval = interval;
        timer->remainingCalls = remainingCalls;
    }
}

/* Lays one mark per frame on a surface, taking a free record first and the oldest mark of that surface after that. */
Particle *Fx_SpawnImpactMark(RibbonWorld *scene, CVector3 position, CVector3 normal, s32 surface, void *owner) {
    f32 matrix[16];
    CQuatern rotation;
    Particle *node;
    IntrusiveList *list;

    if (scene == 0 || surface < 0 || surface >= FX_MARK_SURFACES) {
        return 0;
    }
    /* The arc cosine under the rotation reads outside its table for a value that is not finite. */
    if (!isfinite(position.x) || !isfinite(position.y) || !isfinite(position.z) || !isfinite(normal.x) ||
        !isfinite(normal.y) || !isfinite(normal.z)) {
        return 0;
    }
    rotation = Graphu64_BuildDirectionQuaternion(&normal.x);
    if (g_particleQuadDisplayListState != 0) {
        return 0;
    }
    g_particleQuadDisplayListState = 1;
    list = &scene->cells[surface];
    node = scene->recordList.head;
    if (node != 0) {
        List_RemoveIntrusive(&scene->recordList, node);
    } else {
        node = list->head;
        if (node == 0) {
            return 0;
        }
        List_RemoveIntrusive(list, node);
    }
    List_AppendIntrusive(list, node);
    node->owner = owner;
    MatrixFromQuaternion(&rotation.x, matrix);
    PitchMatrixLocal(matrix, 1.5707965f);
    Graphu64_NormalizeVec3(&normal);
    Graphu64_ScaleVector(&normal, &normal, 2.048f);
    Graphu64_AddVec3(&position, &position, &normal);
    TranslateMatrix(matrix, position.x, position.y, position.z);
    ScaleMatrixLocal(matrix, g_impactMarkScaleConstants[0], 1.0f, g_impactMarkScaleConstants[0]);
    Graphu64_ConvertMatrixToFixed(matrix, &node->transform);
    return node;
}

/* Returns every mark of one owner to the free records. */
void Fx_RecycleOwnerParticles(RibbonWorld *particlePool, void *ownerId) {
    s32 surface;
    Particle *node;
    Particle *next;

    if (particlePool == 0 || particlePool->recordList.count == FX_MARK_RECORDS) {
        return;
    }
    for (surface = 0; surface < FX_MARK_SURFACES; surface++) {
        for (node = particlePool->cells[surface].head; node != 0; node = next) {
            next = node->next;
            if (node->owner == ownerId) {
                List_RemoveIntrusive(&particlePool->cells[surface], node);
                List_AppendIntrusive(&particlePool->recordList, node);
            }
        }
    }
}

/* Drops a ribbon's hold on what it follows and leaves it at least its minimum life. A linked ribbon follows the actor that
 * fired its particles, which holds no count of ribbons: each particle holds its own. */
void Fx_DetachEffectObject(ItemMenuRenderNode *state) {
    Shared_Particle *object;

    if (state == 0 || state->node == 0) {
        return;
    }
    object = state->object;
    if (object != 0 && !(state->flags & 8u)) {
        if (state->flags & 1u) {
            if (object->releaseRequested != 0) {
                object->releaseRequested--;
            }
        }
        if (state->flags & 2u) {
            if (object->activeSwooshes != 0) {
                object->activeSwooshes--;
            }
        }
    }
    state->object = 0;
    if (state->value < ((struct EffectBoneNode *)state->node)->value) {
        state->value = ((struct EffectBoneNode *)state->node)->value;
    }
}

void Fx_UpdateAttachedEffects(RibbonWorld *owner) {
    ItemMenuRenderNode *state;
    ItemMenuRenderNode *next;

    if (owner == 0) {
        return;
    }
    for (state = owner->lists.inactive.head; state != 0; state = next) {
        next = state->next;
        if (Fx_UpdateRibbonLifetime(owner, state) == 0) {
            Fx_DetachEffectObject(state);
            Lists_MoveNodeToActiveList((struct Lists18 *)&owner->lists, (ListLink *)state);
        }
    }
}

void Fx_UpdateTimedCallbacks(void *owner) {
    RibbonWorld *world = owner;
    TimedEffect *timer;

    if (world == 0) {
        return;
    }
    timer = world->timerLists.inactive.head;
    while (timer) {
        TimedEffect *next = timer->next;
        timer->remainingTime -= g_frameElapsedTime;
        if (timer->remainingTime <= 0) {
            timer->remainingTime += timer->interval;
            if (timer->remainingTime < 0) timer->remainingTime = 0;
            timer->callback(timer);
            if (timer->remainingCalls > 1) {
                timer->remainingCalls--;
            } else {
                timer->remainingCalls = 0;
                Lists_MoveNodeToActiveList((struct Lists18 *)&world->timerLists, (ListLink *)timer);
            }
        }
        timer = next;
    }
}

void Fx_ResolveEntryResource(void *unused, void *itemEntry, void *actor) {
    CItem *entry = itemEntry;
    s32 resourceId;
    s32 *p;

    (void)unused;
    if (entry == 0) {
        return;
    }
    resourceId = entry->textureId;
    if (resourceId != -1) {
        p = &entry->imageFrameOrTextureHandle;
        Textload_LocateTextureResource(p, resourceId);
        if (actor != 0) {
            Particle_EncodeRenderLayer(actor, p);
        }
    }
}

void Fx_UpdateChildTransform(ItemMenuRenderNode *ribbon, RibbonSegment *child) {
    f32 local[16];
    f32 scale;
    Shared_Particle *entry;

    if (ribbon == 0 || ribbon->node == 0 || child == 0) {
        return;
    }
    entry = child->attachedEntity;
    if (entry != 0) {
        if (entry == (void *)-1) {
            memcpy(child->matrices[g_lightingBufferIndex], child->matrices[(u32)g_lightingBufferIndex ^ 1u], sizeof child->matrices[0]);
            child->attachedEntity = 0;
        } else {
            Graphu64_ConvertMatrixToFloat(local, &entry->mtx[g_lightingBufferIndex]);
            scale = g_childTransformDefaultScale;
            if (entry->desc->rangeModeFlag != 0) {
                scale = g_childTransformAlternateScale;
            }
            ScaleMatrixLocal(local, scale, scale, scale);
            Graphu64_ClampMatrixToFixedRange(local);
            Graphu64_GetMatrixTranslation(local, &child->position);
            if (ribbon->flags & 4u) {
                Graphu64_GetMatrixScale(local, &child->scale);
            } else {
                Graphu64_ConvertMatrixToFixed(local, child->matrices[g_lightingBufferIndex]);
            }
        }
        child->value = ((DefC *)ribbon->node)->segmentLifetime;
    }
}

void Fx_UpdateNodeFractions(void *ribbonState) {
    ItemMenuRenderNode *state = ribbonState;
    f32 accum;
    RibbonSegment *node;

    if (state == 0 || !(state->length > 0.0f)) {
        return;
    }
    accum = 0.0f;
    for (node = state->vertices; node != 0; node = node->next) {
        node->phase = accum / state->length;
        accum += node->segmentLength;
    }
}

void Fx_DrawEffectGeometry(void *pool, void *ribbon, void *camera) {
    ItemMenuRenderNode *state = ribbon;
    if (state == 0) {
        return;
    }
    if (state->flags & 8u) {
        Fx_UpdateLinkedNodeTransforms(ribbon);
    }
    if (state->flags & 4u) {
        Fx_UpdateRibbonMatrices(ribbon, camera);
    }
    if (state->vertexCount >= 2) {
        if (state->renderMode >= 0) {
            Fx_DrawTexturedRibbon(pool, ribbon, camera);
            return;
        }
        Fx_DrawColoredRibbon(pool, ribbon, camera);
    }
}

void Fx_AppendAttachedTransform(void *ribbonOwner, void *attachmentState, void *particle, void *sourceMatrix) {
    ItemMenuRenderNode *state = attachmentState;
    f32 local[16];
    Shared_Particle *entry;
    f32 scale;

    if (state == 0 || particle == 0 || sourceMatrix == 0) {
        return;
    }
    entry = state->object;
    if (entry == particle && state->value > 0.0f) {
        Graphu64_ConvertMatrixToFloat(local, sourceMatrix);
        scale = g_attachedTransformDefaultScale;
        if (((EffectEntry *)entry->desc)->rangeModeFlag != 0) {
            scale = g_attachedTransformModelScale;
        }
        ScaleMatrixLocal(local, scale, scale, scale);
        Graphu64_ClampMatrixToFixedRange(local);
        Fx_AppendRibbonSegment(ribbonOwner, state, local);
    }
}

void *Fx_FindAttachedEffect(RibbonWorld *owner, void *particle, s32 contextId) {
    ItemMenuRenderNode *node;

    if (owner == 0) {
        return 0;
    }
    for (node = owner->lists.inactive.head; node != 0; node = node->next) {
        if (node->object == particle && node->contextId == contextId) {
            return node;
        }
    }
    return 0;
}

/* Negative layers draw first, positive layers second. */
void Fx_DrawEffectPasses(void *pool, void *camera) {
    ItemMenuRenderNode *node;

    if (pool == 0) {
        return;
    }
    for (node = ((RibbonWorld *)pool)->lists.inactive.head; node != 0; node = node->next) {
        if (node->renderMode < 0) {
            Fx_DrawEffectGeometry(pool, node, camera);
        }
    }
    for (node = ((RibbonWorld *)pool)->lists.inactive.head; node != 0; node = node->next) {
        if (node->renderMode > 0) {
            Fx_DrawEffectGeometry(pool, node, camera);
        }
    }
}
