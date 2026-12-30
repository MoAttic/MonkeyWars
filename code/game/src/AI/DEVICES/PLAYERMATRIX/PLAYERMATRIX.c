#include "COMMON/LIBSN_AND_RESIDENT_CALLBACKS.H"
#include "COMMON/REC.H"
#include "COMMON/LISTHEADER.H"
#include "RENDER/MOVINGAI.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "RENDER/PLAYERMATRIX.H"
#include "include_asm.h"
#include "WORLD/INTEGERSTATE170.H"
#include "COMMON/AUDIO_CALLBACKS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "RENDER/PLAYER_CONTROLLER_RESET_VIEWS.H"

extern void BuildRollMatrix(void *matrix, f32 rollAngle);



extern void CopyMatrix(void *, void *);

extern void ScaleMatrixLocal(void *matrix, f32 sx, f32 sy, f32 sz);

extern s32 Graphu64_LimitVectorLength(f32 *vectorComponents, f32 maximumLength);

extern void TranslateMatrix(void *, f32, f32, f32);

extern void SwapMatrixUpForward(void *);

s32 Rumble_TestActorStateBit(void *, void *);

void Triggered_UpdateTriggeredMotion(SharedPlayer *mover, Dest *rider);

void Triggered_PositionPlatformRider(SharedPlayer *mover, Dest *rider);

/* The word of an actor or a behavior record with bits added or removed. */
static __inline__ s32 flagsWith(s32 flags, u32 bits) { return (s32)((u32)flags | bits); }
static __inline__ s32 flagsWithout(s32 flags, u32 bits) { return (s32)((u32)flags & ~bits); }
static __inline__ s32 hasFlag(s32 flags, u32 bits) { return ((u32)flags & bits) != 0U; }

void Device_BuildPlayerMatrix(struct LevelActor *object, struct Dest *state) {
    SharedPlayer *player = (SharedPlayer *)object;
    Dest *motionState = state;
    f32 orientationMatrix[16];
    f32 *matrix;

    BuildRollMatrix(orientationMatrix, motionState->tilt.z);
    PitchMatrix(orientationMatrix, motionState->tilt.y);
    YawMatrix(orientationMatrix, player->actor.yaw);
    matrix = player->actor.transform;
    CopyMatrix(matrix, orientationMatrix);
    ScaleMatrixLocal(matrix, player->actor.scale.x, player->actor.scale.y, player->actor.scale.z);
    Graphu64_LimitVectorLength(&player->actor.position0.x, 20000.0f);
    TranslateMatrix(matrix, player->actor.position0.x, player->actor.position0.y, player->actor.position0.z);
    SwapMatrixUpForward(matrix);
}

void PlayerMatrix_UpdateTriggeredMotion(struct LevelActor *levelActor, Dest *rider) {
    SharedPlayer *mover = (SharedPlayer *)levelActor;
    ActorMotionResource *resource = ((ActorMotionResource *)(mover->actor.definition));
    ActorMotionDefinition *body = &resource->motion;

    if (Rumble_TestActorStateBit(&g_world, mover) == 0) {
        mover->actor.flags = flagsWithout(mover->actor.flags, 0x10100U);
        return;
    }
    mover->actor.flags = flagsWith(mover->actor.flags, 0x10000U);
    if (rider->entry != 0 && ((StateEntry *)(rider->entry))->update != 0) {
        ((StateEntry *)(rider->entry))->update((LevelActor *)mover, rider);
    }
    rider->wavePhase += body->progressScale * g_frameElapsedTime;
    Triggered_UpdateTriggeredMotion(mover, rider);
    if (rider->state != 4) {
        Triggered_PositionPlatformRider(mover, rider);
    }
}

/* The transition flags of the actor's definition. They are read through the definition's own record: an actor record's
 * layout grows with the host's pointers and no longer lines up with the pack's. */
static __inline__ s32 transitionFlagsOf(const struct LevelActor *actor) {
    return ((const ActorMotionResource *)(actor->definition))->motion.transitionFlags;
}

void PlayerMatrix_ClearUnsupportedOpenFlag(struct LevelActor *actor, struct Dest *behavior) {
    if (!hasFlag(transitionFlagsOf(actor), 0x40U)) {
        behavior->flags &= ~0x10000U;
    }
}

extern void Link_DispatchActorLinks(void *actor, s32 eventMask, void *eventSource);


extern void Rumble_SetActorStateBit(Shared_World *, void *, s32);

extern void Scene_SetLevelActorStateBit(void *a, int b, int c, int d);

void PlayerMatrix_UpdateOpeningDelay(struct LevelActor *object, struct Dest *state) {
    SharedPlayer *player = (SharedPlayer *)object;
    Dest *motionState = state;
    ActorMotionResource *resource = ((ActorMotionResource *)(player->actor.definition));
    ActorMotionDefinition *motionDefinition = &resource->motion;
    s32 transitionFlags = motionDefinition->transitionFlags;
    s32 transitionAllowed = 1;

    if (hasFlag(transitionFlags, 0x10U)) {
        transitionAllowed = (motionState->flags & 0x10000U) != 0U;
    }
    if (hasFlag(transitionFlags, 0x100U) && !hasFlag(player->actor.motionState, 0x40U)) {
        transitionAllowed = 0;
    }
    if (hasFlag(transitionFlags, 0x400U) && hasFlag(player->actor.motionState, 0x40U)) {
        transitionAllowed = 0;
    }
    if (transitionAllowed != 0) {
        if (motionState->stateTimer >= motionDefinition->openThreshold) {
            Actor_RequestActorState(player, motionState, 1);
        }
    } else {
        motionState->stateTimer = 0.0f;
    }
}

void PlayerMatrix_DispatchOpenLinks(struct LevelActor *object, struct Dest *behavior) {
    SharedPlayer *player = (SharedPlayer *)object;

    Link_DispatchActorLinks(player, 0x10000, player);
    if (!hasFlag(transitionFlagsOf(object), 0x40U)) {
        behavior->flags &= ~0x10000U;
    }
}

void PlayerMatrix_AdvanceOpening(struct LevelActor *object, struct Dest *state) {
    SharedPlayer *player = (SharedPlayer *)object;
    Dest *motionState = state;
    ActorMotionResource *resource = ((ActorMotionResource *)(player->actor.definition));
    ActorMotionDefinition *motionDefinition = &resource->motion;
    s32 transitionFlags = motionDefinition->transitionFlags;
    s32 progressAllowed = 1;

    if (hasFlag(transitionFlags, 0x10000U)) {
        progressAllowed = !hasFlag(player->actor.motionState, 0x40U);
    }
    if (hasFlag(transitionFlags, 0x4000U) && !hasFlag(player->actor.motionState, 0x40U)) {
        progressAllowed = 0;
    }
    if (hasFlag(player->actor.motionState, 8U)) {
        progressAllowed = 0;
    }
    if (progressAllowed != 0) {
        /* A transition that takes no time is over at once. Dividing by it would leave a cue no later step can undo. */
        if (motionDefinition->transitionTime > 0.0f) {
            motionState->cueTimer += g_frameElapsedTime / motionDefinition->transitionTime;
        } else {
            motionState->cueTimer = k_motionOpenCompletionSpeed;
        }
    }
    if (motionState->cueTimer >= k_motionOpenCompletionSpeed) {
        Actor_RequestActorState(player, motionState, 2);
    }
}

void PlayerMatrix_ClearUnsupportedCloseFlag(struct LevelActor *actor, struct Dest *behavior) {
    if (!hasFlag(transitionFlagsOf(actor), 0x80U)) {
        behavior->flags &= ~0x20000U;
    }
}

void PlayerMatrix_UpdateClosingDelay(struct LevelActor *object, struct Dest *state) {
    SharedPlayer *player = (SharedPlayer *)object;
    Dest *motionState = state;
    ActorMotionResource *resource = ((ActorMotionResource *)(player->actor.definition));
    ActorMotionDefinition *motionDefinition = &resource->motion;
    s32 transitionFlags = motionDefinition->transitionFlags;
    s32 transitionAllowed = 1;

    if (hasFlag(transitionFlags, 0x20U)) {
        transitionAllowed = (motionState->flags & 0x20000U) != 0U;
    }
    if (hasFlag(transitionFlags, 0x200U) && !hasFlag(player->actor.motionState, 0x40U)) {
        transitionAllowed = 0;
    }
    if (hasFlag(transitionFlags, 0x800U) && hasFlag(player->actor.motionState, 0x40U)) {
        transitionAllowed = 0;
    }
    if (transitionAllowed != 0) {
        if (motionState->stateTimer >= motionDefinition->closeThreshold) {
            Actor_RequestActorState(player, motionState, 3);
        }
    } else {
        motionState->stateTimer = 0.0f;
    }
}

void PlayerMatrix_DispatchCloseLinks(struct LevelActor *object, struct Dest *behavior) {
    SharedPlayer *player = (SharedPlayer *)object;

    Link_DispatchActorLinks(player, 0x20000, player);
    if (!hasFlag(transitionFlagsOf(object), 0x80U)) {
        behavior->flags &= ~0x20000U;
    }
}

void PlayerMatrix_AdvanceClosing(struct LevelActor *object, struct Dest *state) {
    SharedPlayer *player = (SharedPlayer *)object;
    Dest *motionState = state;
    ActorMotionResource *resource = ((ActorMotionResource *)(player->actor.definition));
    ActorMotionDefinition *motionDefinition = &resource->motion;
    s32 transitionFlags = motionDefinition->transitionFlags;
    s32 progressAllowed = 1;

    if (hasFlag(transitionFlags, 0x20000U)) {
        progressAllowed = !hasFlag(player->actor.motionState, 0x40U);
    }
    if (hasFlag(transitionFlags, 0x8000U) && !hasFlag(player->actor.motionState, 0x40U)) {
        progressAllowed = 0;
    }
    if (hasFlag(player->actor.motionState, 8U)) {
        progressAllowed = 0;
    }
    if (progressAllowed != 0) {
        if (motionDefinition->transitionTime > 0.0f) {
            motionState->cueTimer -= g_frameElapsedTime / motionDefinition->transitionTime;
        } else {
            motionState->cueTimer = 0.0f;
        }
    }
    if (motionState->cueTimer <= 0.0f) {
        Actor_RequestActorState(player, motionState, 0);
    }
}

void PlayerMatrix_RequestOpen(LevelActor *actor, struct Dest *behavior, struct Trigger *unusedTriggerRecord) {
    (void)unusedTriggerRecord;
    actor->flags = flagsWith(actor->flags, 0x2100U);
    behavior->flags |= 0x10000U;
    Actor_RequestActorState(actor, behavior, 1);
}

void PlayerMatrix_RequestClose(LevelActor *actor, struct Dest *behavior, struct Trigger *unusedTriggerRecord) {
    (void)unusedTriggerRecord;
    actor->flags = flagsWith(actor->flags, 0x2100U);
    behavior->flags |= 0x20000U;
    Actor_RequestActorState(actor, behavior, 3);
}

void PlayerMatrix_ActivateMotion(LevelActor *actor, struct Dest *unusedBehavior, struct Trigger *unusedTriggerRecord) {
    (void)unusedBehavior;
    (void)unusedTriggerRecord;
    Rumble_SetActorStateBit(&g_world, actor, 1);
    actor->flags = flagsWith(actor->flags, 0x100U);
}

void PlayerMatrix_EnableEventActor(struct Trigger *event) {
    Trigger *trigger = event;
    Scene_SetLevelActorStateBit(&g_world, trigger->owner, trigger->actor, 1);
}

void PlayerMatrix_DeactivateMotion(LevelActor *actor,
                                   struct Dest *unusedBehavior,
                                   struct Trigger *unusedTriggerRecord) {
    (void)unusedBehavior;
    (void)unusedTriggerRecord;
    Rumble_SetActorStateBit(&g_world, actor, 0);
    actor->flags = flagsWithout(actor->flags, 0x100U);
}

void PlayerMatrix_DisableEventActor(struct Trigger *event) {
    Trigger *trigger = event;
    Scene_SetLevelActorStateBit(&g_world, trigger->owner, trigger->actor, 0);
}

/** Set flags 0x2100 in the word at offset 0x100. */
void PlayerMatrix_EnableCollisionFlags(struct LevelActor *object,
                                       struct Dest *unusedBehavior,
                                       struct Trigger *unusedTriggerRecord) {
    (void)unusedBehavior;
    (void)unusedTriggerRecord;
    SharedPlayer *player = (SharedPlayer *)object;
    player->actor.flags = flagsWith(player->actor.flags, 0x2100U);
}

void PlayerMatrix_MarkOpenAndResetTimer(LevelActor *actor, Dest *motionState, struct Trigger *unusedTriggerRecord) {
    (void)unusedTriggerRecord;
    motionState->flags |= 0x10000U;
    actor->flags = flagsWith(actor->flags, 0x2100U);
    motionState->openTimer = 0;
}

/** Set the fixed flags on the supplied object and word. */
void PlayerMatrix_MarkCloseRequested(struct LevelActor *levelActor,
                                     struct Dest *behavior,
                                     struct Trigger *unusedTriggerRecord) {
    (void)unusedTriggerRecord;
    behavior->flags |= 0x20000U;
    levelActor->flags = flagsWith(levelActor->flags, 0x2100U);
}

void PlayerMatrix_ClearCollisionBit(struct LevelActor *actor,
                                    struct Dest *unusedBehavior,
                                    struct Trigger *unusedTriggerRecord) {
    (void)unusedBehavior;
    (void)unusedTriggerRecord;
    actor->flags = flagsWithout(actor->flags, 0x2000U);
}
