#include "include_asm.h"
#include "COMMON/OBJRECAT30.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/REC.H"
#include "COMMON/LISTHEADER.H"
#include "TYPES.H"
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "LEVEL/ACTIONHIT.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"

extern void Events_DispatchCallback(void *, void *, s32, CVector3, ResourceManagerState);
typedef struct BreakableContactRule {
    u32 flags;
    f32 limit;
    s8 damageFactor;
} BreakableContactRule;

/* The hit record carries its team in byte 2 and its active flag in byte 3 of resourceKey. */
#define HIT_TEAM(hit) ((hit)->state_result)
#define HIT_ACTIVE(hit) ((hit)->busy)

/* Whether the hits taken reach the object's limit: at once when it is forced, else only from the hit's own team. */
static bool Action_HitsReachLimit(const LevelActor *actor, const Dest *hit, f32 damageScale) {
    if (actor->stateE6 == 1) {
        return true;
    }
    const s8 team = HIT_TEAM(hit);
    if (actor->currentTrack.current != team || actor->currentTrack.next != team) {
        return false;
    }
    if (HIT_ACTIVE(hit) != 0 && ((u32)actor->flags & 0x400U) == 0U) {
        return true;
    }
    if (actor->currentTrack.frames < 3 && ((u32)actor->flags & 0x400U) != 0U) {
        return (f32)actor->blendFrames * damageScale <= actor->blendTime;
    }
    return (f32)actor->currentTrack.frames * damageScale <= actor->currentTrack.time;
}

/* Apply the descriptor hit rule, then update the contact response timer. The timer is stateTimer and its limit is cueTimer. */
void Action_UpdateBreakableHit(LevelActor *ctx, Dest *hit) {
    BreakableContactRule *rule = (BreakableContactRule *)(&(((ActorDefinitionHeader *)(ctx->definition)))->flags);
    ResourceManagerState eventState = {0};

    if (rule->damageFactor != -1 && Action_HitsReachLimit(ctx, hit, (f32)rule->damageFactor * (1.0f / 127.0f))) {
        Events_DispatchCallback(ctx, ctx, 6, ctx->position0, eventState);
        Rumble_SetActorStateBit(&g_world, ctx, 1);
    }
    if (((u32)rule->flags & 1U) != 0U && HIT_ACTIVE(hit) != 0) {
        f32 timeLimit = rule->limit;
        if (timeLimit == 0.0f || hit->cueTimer < timeLimit) {
            if (hit->cueTimer == 0.0f) {
                hit->stateTimer = 0.0f;
            }
            hit->cueTimer = timeLimit;
        }
    }
    if (hit->cueTimer != 0.0f && hit->cueTimer <= hit->stateTimer) {
        Actor_RequestActorState(ctx, hit, 1);
    }
}

/* Destroys a breakable object after a hit: when its descriptor has a damage factor at 0x1D, scaled
   by k_breakableDamageScale, and the object is forced at 0xE6, or the hit's team byte at 0xCA matches both ids at
   0x108 and 0x10A and either the hit at 0xCB bypasses an object without flag 0x400 or the scaled count
   reaches its limit (the count at 0x12C against 0x134 while flagged 0x400 below three hits at 0x10C,
   otherwise the hits against 0x104), it raises event 7 at its position through Events_DispatchCallback and
   releases it through Rumble_SetActorStateBit_Actionhit. Written from its own assembly with the destroy decision as an
   if/else chain on a byte-sized damage factor. */









extern s32 Rumble_TestActorStateBit(void *, void *);




extern void Events_DispatchCallback(void *sourceActor, void *targetActor, s32 eventKind,
                          CVector3 eventPosition, ResourceManagerState eventParams);

extern void Scene_SetLevelActorStateBit(void *a, int b, int c, int d);

void Action_ResolveBreakableHit(LevelActor *breakableHitContext, Dest *hitState) {
    ResourceManagerState local = {0};
    const s8 factor = (((struct BreakableDamageScaleView *)(breakableHitContext->definition)))->damageScale;

    if (factor != -1 && Action_HitsReachLimit(breakableHitContext, hitState, (f32)factor * k_breakableDamageScale)) {
        Events_DispatchCallback(breakableHitContext, breakableHitContext, 7, breakableHitContext->position0, local);
        Rumble_SetActorStateBit(&g_world, breakableHitContext, 0);
    }
}

void Action_SetEnterHandler(struct LevelActor *unused0, Dest *dispatchState) {
    (void)unused0;
    ((dispatchState->table) = (&g_actionEnterDispatchTable));
#line 140
    ((dispatchState->enter) = (&Action_InvokeOwnerCallback));
#line 141
}

void Action_ToggleActorState(struct LevelActor *actor, struct Dest *requestContext) {
    s32 different = Rumble_TestActorStateBit(&g_world, actor) != 1;

    if (different == 0) {
        Actor_RequestActorState(actor, requestContext, 0);
    } else {
        Actor_RequestActorState(actor, requestContext, 1);
    }
}

void Action_InvokeOwnerCallback(struct LevelActor *callbackContext, Dest *callbackOwner) {
    StateEntry *obj = ((StateEntry *)(callbackOwner->entry));
    if (obj != 0) {
        if (obj->update != 0) {
            obj->update(callbackContext, callbackOwner);
        }
    }
}

void Action_ActivateActorAndClearMotion(struct LevelActor *actor, Dest *motionState) {
    ResourceManagerState local = {0};
    Shared_World *flag;

    flag = &g_world;
    Rumble_SetActorStateBit(flag, actor, 1);
    Link_DispatchActorLinks(actor, 0x4000, actor);
    motionState->cueTimer = 0;
    Fx_RecycleOwnerParticles((struct RibbonWorld *)(void *)&g_actorParticleScene, actor);
#line 173
    if (flag->mode != 4) {
        Events_DispatchCallback(actor, actor, 6,
                      ((LevelActor *)actor)->position0, local);
        ((LevelActor *)actor)->flags = (s32)((u32)((LevelActor *)actor)->flags | 0x08000000U);
    }
}

void Action_DeactivateBreakable(LevelActor *breakableHitContext, struct Dest *unusedBehavior) {
    (void)unusedBehavior;
    ResourceManagerState local = {0};
    Shared_World *flag;

    flag = &g_world;
    Rumble_SetActorStateBit(flag, breakableHitContext, 0);
    Link_DispatchActorLinks(breakableHitContext, 0x8000, breakableHitContext);
    Fx_RecycleOwnerParticles((struct RibbonWorld *)(void *)&g_actorParticleScene, breakableHitContext);
#line 189
    if (flag->mode != 4) {
        Events_DispatchCallback(breakableHitContext, breakableHitContext, 7,
                      breakableHitContext->position0, local);
        breakableHitContext->flags = (s32)((u32)breakableHitContext->flags | 0x08000000U);
    }
}

void Action_RequestInactiveState(struct LevelActor *a, struct Dest *b, struct Trigger *unusedTriggerRecord) {
    (void)unusedTriggerRecord;
    Actor_RequestActorState(a, b, 0); }

void Action_EnableTriggerActor(Trigger *trigger) {
    Scene_SetLevelActorStateBit(&g_world, trigger->owner, trigger->actor, 1);
}

void Action_RequestActiveState(struct LevelActor *a, struct Dest *b, struct Trigger *unusedTriggerRecord) {
    (void)unusedTriggerRecord;
    Actor_RequestActorState(a, b, 1); }

void Action_DisableTriggerActor(Trigger *trigger) {
    Scene_SetLevelActorStateBit(&g_world, trigger->owner, trigger->actor, 0);
}




int Action_IsActorStateActive(void *actor) {
    return Rumble_TestActorStateBit(&g_world, actor) == 1;
#line 215
}

/** Submit an object's three-word record, then attach it in mode one. */
void Action_NotifyActorActivated(LevelActor *actor) {
    ResourceManagerState pair = {0};

    Events_DispatchCallback(actor, actor, 6, actor->position0, pair);
    Rumble_SetActorStateBit(&g_world, actor, 1);
}

/** Submit an object's three-word record, then attach it to the global owner. */
void Action_NotifyActorDeactivated(LevelActor *actor) {
    ResourceManagerState pair = {0};

    Events_DispatchCallback(actor, actor, 7, actor->position0, pair);
    Rumble_SetActorStateBit(&g_world, actor, 0);
}

/** Update the floating state at offsets 0x40 and 0x64 under its range rules. */
void Action_RaiseMotionSpeed(void *unused, char *object, float value) {
    (void)unused;
    Dest *state = (void *)object;
    if (value == 0.0f || state->cueTimer < value) {
        if (state->cueTimer == 0.0f) {
            state->stateTimer = 0.0f;
        }
        state->cueTimer = value;
    }
}

#if defined(__has_include)
#endif
/* end of guest layout checks */
