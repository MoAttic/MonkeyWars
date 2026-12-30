#include <string.h>
#include "COMMON/LEVEL_ACTOR.H"
#include "include_asm.h"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "AI/SOURCE.H"
#include "AI/ACTOR_SETUP_VERSIONS.H"
#include "TYPES.H"
#include "stddef.h"
#include "RESMGR/X_PLUS.H"
#include "AI/NAV/ACTOR/ACTOR.H"

/* 80212C90_18.CPP */
/* Seeds an actor record from its definition: clears the sound handle, pending flag and channel, copies the
   definition's first, second and send bytes into the source object, and takes the health from the
   definition (unsigned for kinds 1 and 4, with kind 1's two levels; signed short for kind 7). For kinds 1
   and 4 the scene mask scales it: 8 by g_actorSceneMaskEightHealthLimits with a floor and no second level, 0x20 by
   g_actorSceneMaskTwentyHealthScale with second level g_actorSceneMaskTwentySecondaryLevel. The health is kept as 24.8 fixed point. */
static void Actor_ApplyActorDefinition(Dest *actor, void *def, CVector3 position, LevelActor *source) {
    (void)position;
    s8 send;
    s8 first;
    s8 second;
    f32 pitch;
    f32 level;
    f32 level2;
    f64 wide;
    f32 scaled;
    s32 raw;

    send = 0;
    level = g_actorDefaultLevelPair[0];
    level2 = g_actorDefaultLevelPair[1];
    first = 0;
    second = 0;
    actor->handle = -1;
    actor->pending = 0;
    actor->channel = -1;
    pitch = level;
    if (def != 0) {
        send = ((ActorDefinitionHeader *)def)->send;
        first = ((ActorDefinitionHeader *)def)->first;
        second = ((ActorDefinitionHeader *)def)->second;
        switch (((ActorDefinitionHeader *)def)->kind) {
        case 1:
            raw = ((ActorHealthDefinition *)def)->health;
            wide = raw;
            if (raw < 0) {
                wide += g_actorKindOneUnsignedHealthBias;
            }
            level = ((MovementDescriptor *)def)->level;
            level2 = ((MovementDescriptor *)def)->secondaryLevel;
            pitch = (f32)wide;
            break;
        case 4:
            raw = ((ActorHealthDefinition *)def)->health;
            wide = raw;
            if (raw < 0) {
                wide += g_actorKindFourUnsignedHealthBias;
            }
            pitch = (f32)wide;
            break;
        case 7:
            pitch = ((PickupHealthDefinition *)def)->health;
            break;
        default:
            break;
        }
        if (((ActorDefinitionHeader *)def)->kind == 1 || ((ActorDefinitionHeader *)def)->kind == 4) {
            switch (g_gameSettings.sceneMask) {
            case 8:
                scaled = pitch * g_actorSceneMaskEightHealthLimits[0];
                level2 = 0.0f;
                if (scaled < g_actorSceneMaskEightHealthLimits[1]) {
                    scaled = g_actorSceneMaskEightHealthLimits[1];
                }
                pitch = scaled;
                break;
            case 32:
                level2 = g_actorSceneMaskTwentySecondaryLevel;
                pitch *= g_actorSceneMaskTwentyHealthScale;
                break;
            default:
                break;
            }
        }
    }
    source->renderPass = send;
    source->team = first;
    source->modelVariant = second;
    actor->health = (s32)pitch;
    actor->level = (s8)(s32)level;
    actor->secondaryLevel = (s8)(s32)level2;
    actor->health = (s32)((u32)actor->health << 8U);
    actor->maxHealth = actor->health;
}

/* Builds an actor record from its source object: clears the record (keeping animation), applies the
 * definition, installs this version's two behaviour tables, seeds the position, height and scale copies,
 * the sentinel indices (-1) and the unit scales, clears the attach count and its flag bit, runs the
 * optional spawn callback, and sets the attach count when the source has bit 27 of its flags. */
#if defined(VERSION_US_REV1)
extern void Gobjinst_BuildActorTransform(struct LevelActor *levelActor, struct Dest *behavior);
extern void Gobjinst_DrawMaskedModel(struct LevelActor *levelActor,
                                     struct Dest *behavior,
                                     struct ActorRenderSettings *settings);
#else
extern char ACTOR_TABLE_A;
extern char ACTOR_TABLE_B;
#endif
extern f32 Region_GetPolygonHeight(void *, f32, f32);
void Actor_InitSpawnedActor(LevelActor *source, Dest *actor, const struct ActorKindOperations *operations) {
    void *saved;
    void *surface;
    f32 scale;

    saved = ((void *)(actor->animation));
#line 108
    memset(actor, 0, sizeof(Dest));
    actor->flags = 0x40;
    ((actor->animation) = (saved));
#line 111
    Actor_ApplyActorDefinition(actor, ((void *)(source->definition)), source->position0, source);
#line 112
    ((actor->callback11C) = (&ACTOR_TABLE_A));
#line 113
    ((actor->draw) = (&ACTOR_TABLE_B));
#line 114
    actor->state = -1;
    actor->old_state = -1;
    ((actor->entry) = (void *)(0));
#line 117
    actor->initialPosition = source->position0;
    actor->previousPosition = source->position0;
    actor->goalOffset.x = 0.0f;
    actor->goalOffset.y = 0.0f;
    actor->goalOffset.z = 0.0f;
    actor->initialHeight = source->yaw;
    actor->cueTimer = 0;
    actor->lockOn = 0;
    actor->height8C = source->yaw;
    actor->height90 = source->position0.y;
    actor->height9C = source->yaw;
    actor->positionA0 = source->position0;
    actor->surfaceAC = source->model;
    actor->positionB0 = source->position0;
    surface = ((void *)(source->model));
#line 136
    ((actor->surfaceBC) = (surface));
#line 137
    if (((u32)((ActorDefinitionHeader *)(source->definition))->gate & 4U) && surface != NULL) {
#line 138
        actor->positionB0.y = Region_GetPolygonHeight(surface, actor->positionB0.x, actor->positionB0.z);
    }
    scale = 1.0f;
    actor->state_result = -1;
    actor->state13 = 20;
    actor->routeCursor.clip = -1;
    actor->result = -1;
    actor->old_state = -1;
    actor->state14[0] = -1;
    actor->state14[1] = -1;
    actor->state14[2] = -1;
    actor->state14[3] = -1;
    actor->channel = -1;
    actor->routeCursor.frame = -1;
    actor->busy = 0;
    actor->state12 = 0;
    actor->pending = 0;
    actor->routeCursor.state = 0;
    actor->sound = 0;
#line 168
    actor->scale = scale;
    actor->entry_scale = scale;
    actor->flags &= ~1U;
    actor->initialScale = scale;
    if (operations != NULL && operations->initialize != NULL) {
        operations->initialize(source, actor);
    }
    if ((u32)source->flags & 0x08000000U) {
        actor->busy = 1;
    }
}

/* 800C6E84_10.CPP */

#if defined(__has_include)
#endif
/* end of guest layout checks */
