/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Effect world upkeep: impact marks and blast smoke, timed callbacks, the ribbons that follow an actor or a particle, and the
 * passes that draw them.
 */
#include <math.h>
#include <stdlib.h>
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
#include "COMMON/WORLD.H"
#include "FX/FX_BLOODPICTURE.H"
#include "include_asm.h"
#include "PORT/FIGHTER_BODY.H"
#include "PORT/GAME_FAIL.H"
#include "renderer/r_smoke.h"
#include "FX/FX_SPAWNIMPACTMARK.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"

/* The number of mark records of a scene and the number of its surface lists. */
enum { FX_MARK_RECORDS = 100, FX_MARK_SURFACES = 10 };

void ScaleMatrixLocal(void *, f32, f32, f32);
extern void Graphu64_ConvertMatrixToFixed(void *, void *);
extern s32 Fx_UpdateRibbonLifetime(void *owner, ItemMenuRenderNode *state);
extern float g_frameElapsedTime;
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

/* The solid triangles of the level around a box, in game units. */
static bool GroundInGameUnits(const float low[3], const float high[3], MoTechLevelMesh *out) {
    static MoTechVec3 *scaled;
    static size_t capacity;
    float lowMetres[3];
    float highMetres[3];
    MoTechLevelMesh mesh;
    size_t i;

    for (i = 0; i < 3; i++) {
        lowMetres[i] = low[i] / (float)FIGHTER_UNITS_PER_METRE;
        highMetres[i] = high[i] / (float)FIGHTER_UNITS_PER_METRE;
    }
    if (!Fighter_Ground(lowMetres, highMetres, &mesh)) {
        return false;
    }
    if (mesh.vertex_count > capacity) {
        MoTechVec3 *grown = realloc(scaled, mesh.vertex_count * sizeof *grown);
        if (grown == 0) {
            return false;
        }
        scaled = grown;
        capacity = mesh.vertex_count;
    }
    for (i = 0; i < mesh.vertex_count; i++) {
        scaled[i] = motech_vec3_scale(mesh.vertices[i], (float)FIGHTER_UNITS_PER_METRE);
    }
    mesh.vertices = scaled;
    *out = mesh;
    return true;
}

void Fx_ResetImpactEffects(void) {
    R_Decals_Reset(GroundInGameUnits);
    R_Smoke_Reset();
}

/* Marks the scene as holding effects, which the next level clears: that one frees every record. */
static void HoldEffects(RibbonWorld *scene) {
    Particle *node = scene->recordList.head;

    if (scene->recordList.count == FX_MARK_RECORDS && node != 0) {
        List_RemoveIntrusive(&scene->recordList, node);
    }
}

/* Half the width of the mark of a blast, in game units. The cartridge has none. */
static constexpr f32 FX_SCORCH_HALF = 40.0f;

/* The usual size of a kind. A hole has the size of the cartridge's impact mark and blood that of its splatter. A kind that is
 * none has no size, and no mark is laid without one. */
static R_DecalShape MarkShape(R_DecalKind kind) {
    R_DecalShape shape = {.kind = kind};

    if (kind == R_DECAL_BLOOD || kind == R_DECAL_OIL) {
        const FxBloodPicture blood = Fx_BloodPictureOf(g_world.batchSlotPool.resource);
        shape.half_width = blood.half_width;
        shape.half_height = blood.half_height;
    } else if (kind == R_DECAL_BULLET) {
        shape.half_width = shape.half_height = g_impactMarkScaleConstants[0];
    } else if (kind == R_DECAL_SCORCH) {
        shape.half_width = shape.half_height = FX_SCORCH_HALF;
    }
    return shape;
}

bool Fx_LayMark(RibbonWorld *scene, CVector3 position, CVector3 normal, R_DecalKind kind, float scale,
                const float color[4]) {
    if (scene == 0) {
        return false;
    }
    R_DecalShape shape = MarkShape(kind);
    shape.half_width *= scale;
    shape.half_height *= scale;
    if (!R_Decals_Add(&position.x, &normal.x, &shape, color)) {
        return false;
    }
    HoldEffects(scene);
    return true;
}

/* Lays one mark per frame on the level around a hit. */
bool Fx_SpawnImpactMark(RibbonWorld *scene, CVector3 position, CVector3 normal, R_DecalKind kind, const float color[4]) {
    if (g_particleQuadDisplayListState != 0 || !Fx_LayMark(scene, position, normal, kind, 1.0f, color)) {
        return false;
    }
    g_particleQuadDisplayListState = 1;
    return true;
}

/* How far the blood of a shot flies past the body, in game units, and the size of its marks as a share of the splatter. */
static constexpr float FX_SPATTER_REACH = 300.0f;
static constexpr float FX_SPATTER_SCALE = 0.6f;

/* Where blood that flies from a place along a way of length 1 first meets the front of a triangle within its reach. */
static bool SpatterHit(const MoTechLevelMesh *mesh, MoTechVec3 from, MoTechVec3 way, MoTechVec3 *point, MoTechVec3 *normal) {
    float nearest = FX_SPATTER_REACH;
    bool found = false;
    const bool unbacked = mesh->indices == nullptr || mesh->vertices == nullptr;

    if (mesh->triangle_count != 0 && unbacked) {
        G_Fatal("a level mesh of %u triangles has no vertex data", (unsigned)mesh->triangle_count);
    }
    for (u32 i = 0; i < mesh->triangle_count; i++) {
        const uint32_t *corner = &mesh->indices[(size_t)i * 3];
        const MoTechVec3 a = mesh->vertices[corner[0]];
        const MoTechVec3 ab = motech_vec3_sub(mesh->vertices[corner[1]], a);
        const MoTechVec3 ac = motech_vec3_sub(mesh->vertices[corner[2]], a);
        const MoTechVec3 out = motech_vec3_cross(ab, ac);
        const float facing = -motech_vec3_dot(out, way);
        if (!(facing > 0.0f)) {
            continue;
        }
        const MoTechVec3 gone = motech_vec3_sub(from, a);
        const MoTechVec3 turned = motech_vec3_cross(gone, way);
        const float along = motech_vec3_dot(gone, out) / facing;
        const float u = motech_vec3_dot(ac, turned);
        const float v = -motech_vec3_dot(ab, turned);
        const bool outside = u < 0.0f || v < 0.0f || u + v > facing;
        const bool beyond = along < 0.0f || along > nearest;
        if (outside || beyond) {
            continue;
        }
        nearest = along;
        *normal = motech_vec3_normalize(out);
        found = true;
    }
    *point = motech_vec3_add(from, motech_vec3_scale(way, nearest));
    return found;
}

void Fx_SpatterBlood(RibbonWorld *scene, CVector3 place, CVector3 way, bool oil) {
    enum { WAYS = 2 };
    const MoTechVec3 from = motech_vec3(place.x, place.y, place.z);
    const MoTechVec3 on = motech_vec3_normalize(motech_vec3(way.x, way.y, way.z));
    /* The drops that fall short land a little behind the body. */
    const MoTechVec3 fall = motech_vec3_normalize(motech_vec3(0.5f * on.x, 0.5f * on.y - 1.0f, 0.5f * on.z));
    const MoTechVec3 ways[WAYS] = {on, fall};
    const float low[3] = {place.x - FX_SPATTER_REACH, place.y - FX_SPATTER_REACH, place.z - FX_SPATTER_REACH};
    const float high[3] = {place.x + FX_SPATTER_REACH, place.y + FX_SPATTER_REACH, place.z + FX_SPATTER_REACH};
    MoTechVec3 point[WAYS];
    MoTechVec3 normal[WAYS];
    bool struck[WAYS];
    MoTechLevelMesh mesh;

    if (!GroundInGameUnits(low, high, &mesh)) {
        return;
    }
    /* A mark reads the ground anew, so every way is followed before the first mark is laid. */
    for (s32 i = 0; i < WAYS; i++) {
        struck[i] = SpatterHit(&mesh, from, ways[i], &point[i], &normal[i]);
    }
    for (s32 i = 0; i < WAYS; i++) {
        if (struck[i]) {
            (void)Fx_LayMark(scene, (CVector3){point[i].x, point[i].y, point[i].z},
                             (CVector3){normal[i].x, normal[i].y, normal[i].z}, Fx_BloodKind(oil), FX_SPATTER_SCALE,
                             Fx_BloodInk(oil));
        }
    }
}

void Fx_SpawnWeaponSmoke(RibbonWorld *scene, CVector3 position, const R_SmokeProfile *profile) {
    if (scene != 0 && R_Smoke_SpawnProfile(&position.x, profile)) {
        HoldEffects(scene);
    }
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
    timer = (TimedEffect *)world->timerLists.inactive.head;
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
