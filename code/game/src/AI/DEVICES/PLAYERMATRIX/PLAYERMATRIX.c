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

extern void G_LevelThingsLift(LevelActor *mover, struct Dest *rider);

void Device_BuildPlayerMatrix(struct LevelActor *object, struct Dest *state) {
    SharedPlayer *player = object;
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
#line 58
    ActorMotionDefinition *body = &resource->motion;

    if (Rumble_TestActorStateBit(&g_world, mover) == 0) {
        mover->actor.flags &= ~0x10000;
        mover->actor.flags &= ~0x100;
        return;
    }
    mover->actor.flags |= 0x10000;
    if (rider->entry != 0 && ((StateEntry *)(rider->entry))->update != 0) {
        ((StateEntry *)(rider->entry))->update((LevelActor *)mover, rider);
    }
    rider->wavePhase += body->progressScale * g_frameElapsedTime;
    Triggered_UpdateTriggeredMotion(mover, rider);
    if (rider->state != 4) {
        Triggered_PositionPlatformRider(mover, rider);
    }
    G_LevelThingsLift(levelActor, rider);
}

void PlayerMatrix_ClearUnsupportedOpenFlag(struct LevelActor *actor, struct Dest *behavior) {
    s32 *stateFlags = (s32 *)&behavior->flags;
    if (!((((LevelActor *) (((s8 *)(((LevelActor *) actor)->definition))))->motionState) & 0x40)) {
#line 78
        *stateFlags &= 0xFFFEFFFF;
    }
}

extern void Link_DispatchActorLinks(void *actor, s32 eventMask, void *eventSource);


extern void Rumble_SetActorStateBit(Shared_World *, void *, s32);

extern void Scene_SetLevelActorStateBit(void *a, int b, int c, int d);

void PlayerMatrix_UpdateOpeningDelay(struct LevelActor *object, struct Dest *state) {
    SharedPlayer *player = object;
    Dest *motionState = state;
    s32 transitionFlags;
    ActorMotionResource *resource;
    ActorMotionDefinition *motionDefinition;
    s32 transitionAllowed;
    s32 requiredStateFlag;

    resource = ((ActorMotionResource *)(player->actor.definition));
#line 99
    motionDefinition = &resource->motion;
    transitionFlags = motionDefinition->transitionFlags;
    transitionAllowed = 1;
    if (transitionFlags & 0x10) {
        requiredStateFlag = motionState->flags & 0x10000;
        transitionAllowed = (u32)0 < (u32)requiredStateFlag;
    }
    if ((transitionFlags & 0x100) && !(player->actor.motionState & 0x40)) {
        transitionAllowed = 0;
    }
    if ((motionDefinition->transitionFlags & 0x400) && (player->actor.motionState & 0x40)) {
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
    u32 *stateFlags = (u32 *)&behavior->flags;
    SharedPlayer *player = object;
    ActorMotionResource *resource;
    ActorMotionDefinition *motionDefinition;

    resource = ((ActorMotionResource *)(player->actor.definition));
#line 127
    motionDefinition = &resource->motion;
    Link_DispatchActorLinks(player, 0x10000, player);
    if (!(motionDefinition->transitionFlags & 0x40)) {
        *stateFlags &= 0xFFFEFFFF;
    }
}

void PlayerMatrix_AdvanceOpening(struct LevelActor *object, struct Dest *state) {
    SharedPlayer *player = object;
    Dest *motionState = state;
    ActorMotionResource *resource;
    ActorMotionDefinition *motionDefinition;
    s32 transitionFlags;
    s32 progressAllowed;

    resource = ((ActorMotionResource *)(player->actor.definition));
#line 143
    motionDefinition = &resource->motion;
    transitionFlags = motionDefinition->transitionFlags;
    progressAllowed = 1;
    if (transitionFlags & 0x10000) {
        progressAllowed = (u32)(player->actor.motionState & 0x40) < (u32)progressAllowed;
    }
    if ((transitionFlags & 0x4000) && !(player->actor.motionState & 0x40)) {
        progressAllowed = 0;
    }
    if (player->actor.motionState & 8) {
        progressAllowed = 0;
    }
    if (progressAllowed != 0) {
        motionState->cueTimer = motionState->cueTimer + (g_frameElapsedTime / motionDefinition->transitionTime);
    }
    if (motionState->cueTimer >= k_motionOpenCompletionSpeed) {
        Actor_RequestActorState(player, motionState, 2);
    }
}

void PlayerMatrix_ClearUnsupportedCloseFlag(struct LevelActor *actor, struct Dest *behavior) {
    s32 *stateFlags = (s32 *)&behavior->flags;
    if (!((((LevelActor *) (((s8 *)(((LevelActor *) actor)->definition))))->motionState) & 0x80)) {
#line 165
        *stateFlags &= 0xFFFDFFFF;
    }
}

void PlayerMatrix_UpdateClosingDelay(struct LevelActor *object, struct Dest *state) {
    SharedPlayer *player = object;
    Dest *motionState = state;
    s32 transitionFlags;
    ActorMotionResource *resource;
    ActorMotionDefinition *motionDefinition;
    s32 transitionAllowed;
    s32 requiredCloseFlag;

    resource = ((ActorMotionResource *)(player->actor.definition));
#line 179
    motionDefinition = &resource->motion;
    transitionFlags = motionDefinition->transitionFlags;
    transitionAllowed = 1;
    if (transitionFlags & 0x20) {
        requiredCloseFlag = motionState->flags & 0x20000;
        transitionAllowed = (u32)0 < (u32)requiredCloseFlag;
    }
    if ((transitionFlags & 0x200) && !(player->actor.motionState & 0x40)) {
        transitionAllowed = 0;
    }
    if ((motionDefinition->transitionFlags & 0x800) && (player->actor.motionState & 0x40)) {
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
    u32 *stateFlags = (u32 *)&behavior->flags;
    SharedPlayer *player = object;
    ActorMotionResource *resource;
    ActorMotionDefinition *motionDefinition;

    resource = ((ActorMotionResource *)(player->actor.definition));
#line 207
    motionDefinition = &resource->motion;
    Link_DispatchActorLinks(player, 0x20000, player);
    if (!(motionDefinition->transitionFlags & 0x80)) {
        *stateFlags &= 0xFFFDFFFF;
    }
}

void PlayerMatrix_AdvanceClosing(struct LevelActor *object, struct Dest *state) {
    SharedPlayer *player = object;
    Dest *motionState = state;
    ActorMotionResource *resource;
    ActorMotionDefinition *motionDefinition;
    s32 transitionFlags;
    s32 progressAllowed;

    resource = ((ActorMotionResource *)(player->actor.definition));
#line 223
    motionDefinition = &resource->motion;
    transitionFlags = motionDefinition->transitionFlags;
    progressAllowed = 1;
    if (transitionFlags & 0x20000) {
        progressAllowed = (u32)(player->actor.motionState & 0x40) < (u32)progressAllowed;
    }
    if ((transitionFlags & 0x8000) && !(player->actor.motionState & 0x40)) {
        progressAllowed = 0;
    }
    if (player->actor.motionState & 8) {
        progressAllowed = 0;
    }
    if (progressAllowed != 0) {
        motionState->cueTimer = motionState->cueTimer - (g_frameElapsedTime / motionDefinition->transitionTime);
    }
    if (motionState->cueTimer <= 0.0f) {
        Actor_RequestActorState(player, motionState, 0);
    }
}

void PlayerMatrix_RequestOpen(LevelActor *actor, struct Dest *behavior, struct Trigger *unusedTriggerRecord) {
    int *motionFlags = (int *)&behavior->flags;
    actor->flags |= 0x2100;
    *motionFlags |= 0x10000;
    Actor_RequestActorState(actor, motionFlags, 1);
}

void PlayerMatrix_RequestClose(LevelActor *actor, struct Dest *behavior, struct Trigger *unusedTriggerRecord) {
    int *motionFlags = (int *)&behavior->flags;
    actor->flags |= 0x2100;
    *motionFlags |= 0x20000;
    Actor_RequestActorState(actor, motionFlags, 3);
}

void PlayerMatrix_ActivateMotion(LevelActor *actor, struct Dest *unusedBehavior, struct Trigger *unusedTriggerRecord) {
    Rumble_SetActorStateBit(&g_world, actor, 1);
    actor->flags |= 0x100;
}

void PlayerMatrix_EnableEventActor(struct Trigger *event) {
    Trigger *trigger = event;
    Scene_SetLevelActorStateBit(&g_world, trigger->owner, trigger->actor, 1);
}

void PlayerMatrix_DeactivateMotion(LevelActor *actor,
                                   struct Dest *unusedBehavior,
                                   struct Trigger *unusedTriggerRecord) {
    Rumble_SetActorStateBit(&g_world, actor, 0);
    actor->flags &= ~0x100;
}

void PlayerMatrix_DisableEventActor(struct Trigger *event) {
    Trigger *trigger = event;
    Scene_SetLevelActorStateBit(&g_world, trigger->owner, trigger->actor, 0);
}

/** Set flags 0x2100 in the word at offset 0x100. */
void PlayerMatrix_EnableCollisionFlags(struct LevelActor *object,
                                       struct Dest *unusedBehavior,
                                       struct Trigger *unusedTriggerRecord) {
    SharedPlayer *player = object;
    player->actor.flags |= 0x2100;
}

void PlayerMatrix_MarkOpenAndResetTimer(LevelActor *actor, Dest *motionState, struct Trigger *unusedTriggerRecord) {
    motionState->flags = (s32) (motionState->flags | 0x10000);
    actor->flags = (s32) (actor->flags | 0x2100);
    motionState->openTimer = 0;
}

/** Set the fixed flags on the supplied object and word. */
void PlayerMatrix_MarkCloseRequested(struct LevelActor *levelActor,
                                     struct Dest *behavior,
                                     struct Trigger *unusedTriggerRecord) {
    char *object = (char *)levelActor;
    unsigned int *flags = (unsigned int *)&behavior->flags;
    SharedPlayer *actor = (void *)object;
    *flags |= 0x20000;
    actor->actor.flags |= 0x2100;
}

              /* size 0x0 */

void PlayerMatrix_ClearCollisionBit(struct LevelActor *actor,
                                    struct Dest *unusedBehavior,
                                    struct Trigger *unusedTriggerRecord) {
    actor->flags &= ~0x2000;
}


