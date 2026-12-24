#include <math.h>
#include "COMMON/OBJ.H"
#include "COMMON/MODEL_RENDER.H"
#include "include_asm.h"
#include "COMMON/REC.H"
#include "COMMON/LIGHTDATA.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/WORLD.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/LISTHEADER.H"
#include "TYPES.H"
#include "RENDER/TRIGGERED_UPDATETRIGGEREDMOTION.H"
#include "RENDER/MOVINGAI.H"
#include "COMMON/SHAREDPLAYER.H"
#include "stddef.h"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "GOBJINST/GASTATE_ADVANCEROOTMOTION_DATA.H"

extern void Scene_SetLevelActorStateBit(void *a, int b, int c, int d);

extern int Cinema_IsSequenceInWindow(void);

/** For each of the object's child slots, attach the child to the record and spawn its effect. */
extern int g_lightingBufferIndex;

extern void *Gobjinst_RequestAnimatedModelVariant(void *, int);

extern void GameObject_DrawActorShadow(char *obj, void *unused, char *info);

struct SharedTrackObject;
extern void Track_RequestTrackByIds(LevelActor *owner, TrackRequestIds *obj);

void Triggered_StartTriggerAnimation(struct LevelActor *actor, struct Dest *motionState, Trigger *trigger) {
    extern void Rumble_SetActorStateBit(Shared_World *a, void *b, int c);
    MovingAI_RequestMotionAnimation(actor, motionState, trigger->trackArgument);
    ((LevelActor *)actor)->flags = ((LevelActor *)actor)->flags | 0x2100;
    Gobjinst_AdvanceActorRootMotion(actor);
    Rumble_SetActorStateBit(&g_world, actor, 0);
}

void Triggered_ClearCollisionAndActivate(LevelActor *actor,
                                         struct Dest *unusedBehavior,
                                         struct Trigger *unusedTriggerRecord) {
    extern void Rumble_SetActorStateBit(Shared_World *, void *, s32);
    s32 v = actor->flags;
    v &= ~0x2000;
    v &= ~0x100;
    actor->flags = v;
    Rumble_SetActorStateBit(&g_world, actor, 1);
}

void Triggered_EnableTriggeredActorState(Trigger *trigger) {
    Scene_SetLevelActorStateBit(&g_world, trigger->owner, trigger->actor, 1);
}

void Triggered_DeactivateForSequence(LevelActor *actor, struct Dest *behavior, struct Trigger *unusedTriggerRecord) {
    s32 *sequenceFlags = (s32 *)&behavior->flags;
    extern void Rumble_SetActorStateBit(Shared_World *, void *, s32);
    actor->flags |= 0x2100;
    if (Cinema_IsSequenceInWindow() != 0) {
        *sequenceFlags |= 0x200;
    }
    Gobjinst_AdvanceActorRootMotion(actor);
    Rumble_SetActorStateBit(&g_world, actor, 0);
}

void Triggered_DisableTriggeredActorState(Trigger *trigger) {
    Scene_SetLevelActorStateBit(&g_world, trigger->owner, trigger->actor, 0);
}

void Triggered_RequestTrackAndDeactivate(LevelActor *actor, void *unusedContext, void *trackRequest) {
    extern void Rumble_SetActorStateBit(Shared_World *, void *, s32);
    (void)unusedContext;
    Track_RequestTrackByIds((LevelActor *)actor, (TrackRequestIds *)trackRequest);
    actor->flags |= 0x2100;
    Rumble_SetActorStateBit(&g_world, actor, 0);
}

void Triggered_RequestTrackById(void *trackRequest) {
    Track_RequestTrackByIds(0, (TrackRequestIds *)trackRequest);
}
#line 80

/** Copy the source byte at offset 7 into two fields under object offset 0x18. */
void Triggered_SetPairedDefinitionBytes(LevelActor *actor, struct Dest *unusedContext, Trigger *triggerRecord) {
    void *inner = ((void *)(actor->definition));
#line 84
    ((ActorDefinitionHeader *)inner)->first = (s8)triggerRecord->trackArgument;
    inner = ((void *)(actor->definition));
#line 86
    ((ActorDefinitionHeader *)inner)->second = (s8)triggerRecord->trackArgument;
}

void Triggered_DrawAnimatedVariants(struct LevelActor *levelActor,
                                    struct Dest *renderContext,
                                    struct ActorRenderSettings *settingsRecord) {
    char *actor = (char *)levelActor;
    struct Rec *info = (struct Rec *)settingsRecord;
    struct ActorRenderSettings *settings = (struct ActorRenderSettings *)info;
    int i;
    int n;
    void *child;

    n = (s8)((LevelActor *)actor)->stateE7;
    for (i = 0; i < n; i++) {
        child = Gobjinst_RequestAnimatedModelVariant(actor, i);
        if (child != 0) {
            settings->view = child;
#line 99
            settings->second = child;
#line 100
            GameObject_DrawActorShadow(actor, renderContext, info);
#line 101
            Geometry_DrawModelResource(child, ((void *)(((LevelActor *)actor)->animationMatrices)), 1, &((LevelActor *)actor)->lighting[g_lightingBufferIndex], 0, ((LevelActor *)actor)->renderPass);
#line 102
        }
    }
}

extern float g_frameElapsedTime;

/* Advance triggered shaking and vertical motion, invalidating animation on a state change. */
/* A hold segment keeps the motion until the input is held. */
void Triggered_UpdateTriggeredMotion(SharedPlayer *actor, Dest *motion) {
    CTurretIntelligence *segment;
    s32 oldState;
    s32 release;
    f32 shakeMin;
    f32 shakeMax;
    f32 displacement;

    oldState = motion->motionPhase;
    segment = &((struct NavigationTrack *)(actor->actor.definition))->segment;
    displacement = segment->m_FireAngle;
#line 119
    switch (oldState) {
    case 0:
        if (segment->flags & 0xC00000) {
            if (segment->flags & 0x04000000) {
                if (actor->actor.motionState & 0x40) {
                    motion->triggerTime = motion->triggerTime + g_frameElapsedTime;
                } else {
                    motion->triggerTime = 0.0f;
                    break;
                }
            } else if (motion->triggerTime > 0.0f || (actor->actor.motionState & 0x20)) {
                motion->triggerTime += g_frameElapsedTime;
            }
            if (motion->triggerTime >= segment->range) {
                motion->motionTimer = 0.0f;
                if (segment->flags & 0x01000000) {
                    motion->motionPhase = 3;
                } else if (segment->flags & 0x400000) {
                    motion->motionPhase = 1;
                } else if (segment->flags & 0x800000) {
                    motion->motionPhase = 4;
                }
            }
        }
        break;
    case 3:
        shakeMin = -0.512f;
        shakeMax = 0.512f;
        motion->platformShake.x = Graphu64_RandomBetween(shakeMin, shakeMax);
        motion->platformShake.y = Graphu64_RandomBetween(shakeMin, shakeMax);
        motion->platformShake.z = Graphu64_RandomBetween(shakeMin, shakeMax);
        motion->motionTimer += g_frameElapsedTime;
        if (45.0f < motion->motionTimer) {
            motion->motionTimer = 0.0f;
            if (segment->flags & 0x400000) {
                motion->motionPhase = 1;
            } else if (segment->flags & 0x800000) {
                motion->motionPhase = 4;
            }
        }
        break;
    case 1:
        if (motion->motionTimer < segment->duration) {
            motion->motionTimer += g_frameElapsedTime;
        } else if (segment->flags & 0x02000000) {
            actor->actor.flags &= ~0x2000;
        } else {
            motion->motionTimer = segment->duration;
            if ((segment->flags & 0x08000000) && !(actor->actor.motionState & 0x40)) {
                release = 0;
            } else {
                u32 flags = segment->flags;
                release = 1;
                if (flags & 0x10000000) {
                    release = (actor->actor.motionState & 0x40) < release;
                }
            }
            if (release) {
                motion->motionPhase = 2;
            }
        }
        if (segment->duration > 0.0f) {
            motion->platformShake.y = -displacement * Defs_CosineEase(motion->motionTimer / segment->duration);
        } else {
            motion->platformShake.y = -displacement;
        }
        break;
    case 2:
        if (motion->motionTimer > 0.0f) {
            motion->motionTimer -= g_frameElapsedTime;
        } else {
            motion->motionPhase = 0;
            motion->triggerTime = 0.0f;
        }
        if (segment->duration > 0.0f) {
            motion->platformShake.y = -displacement * Defs_CosineEase(motion->motionTimer / segment->duration);
        } else {
            motion->platformShake.y = -displacement;
        }
        break;
    case 4:
        if (motion->motionTimer < segment->duration) {
            motion->motionTimer += g_frameElapsedTime;
        }
        if (segment->duration > 0.0f) {
            motion->platformShake.y = -displacement * Defs_CosineEase(motion->motionTimer / segment->duration);
        } else {
            motion->platformShake.y = -displacement;
        }
        if (segment->flags & 0x02000000) {
            actor->actor.flags &= ~0x2000;
        }
        break;
    }
    if (oldState != motion->motionPhase) {
        motion->old_state = -1;
    }
}

/* Places a rider along its path for the frame: clamps the throttle to 0..1 (eased through Defs_CosineEase unless the segment is linear), offsets its base by the segment's rise and circle point, moves the rider there through Graphu64_InterpolateVector, adds a bob to its height (one wave or a sum of four detuned waves by the segment's bob mode), applies its shake offsets, turns the actor by the segment's yaw mode (interpolated, constant spin unless held, or constant spin) and, for free segments, snaps the actor to the ground through Region_GetPolygonHeight and Region_SetNodeGroupHeight. */

extern void Graphu64_InterpolateVector(CVector3 *, f32, CVector3 *, CVector3 *);

extern f32 Region_GetPolygonHeight(void *, f32, f32);

extern f32 Region_SetNodeGroupHeight(void *, f32);
#line 225

/* Steers an actor along path nodes, blending direction, speed and orientation as it advances waypoints. */
/* The values Triggered_AdvancePathMotion loads by address:
 * 0x800C6C18 = 3.0 (float, k_triggeredMinArrivalRadius in this cartridge's tables)
 * 0x800C6C1C = 10.24 (float, unnamed in this cartridge's tables)
 * 0x800C6C20 = 1.0 (float, k_triggeredBlendClampLimit in this cartridge's tables)
 * 0x800C6C24 = 1.0 (float, unnamed in this cartridge's tables)
 * 0x800C6C28 = 1.0 (float, k_triggeredBlendCompleteThreshold in this cartridge's tables)
 * 0x800C6C2C = 3.1415927 (float, k_triggeredBrakeEasePi in this cartridge's tables)
 * 0x800C6C30 = 0.5 (float, k_triggeredBrakeFraction in this cartridge's tables)
 * 0x800C6C34 = 0.3 (float, k_triggeredStopSpeedThreshold in this cartridge's tables)
 * 0x800C6C38 = 15.0 (float, k_triggeredPauseDurationScale in this cartridge's tables)
 * 0x800D2988 = 1.0 (float, g_frameElapsedTime in this cartridge's tables; not a literal: a variable, its value in the image, since g_frameElapsedTime: `swc1` at %lo(g_frameElapsedTime) in Actor_UpdateActorStateAnimation.s)
 * 0x800C6C3C = 1.0 (float, k_triggeredAccelEaseOne in this cartridge's tables)
 * 0x800C6C40 = 3.1415927 (float, k_triggeredAccelEasePi in this cartridge's tables)
 * 0x800C6C44 = 0.5 (float, k_triggeredAccelBlendHalf in this cartridge's tables)
 * 0x800C6C48 = 2.670354 (float, k_triggeredStartEaseAngle in this cartridge's tables)
 * 0x800C6C4C = 0.5 (float, unnamed in this cartridge's tables)
 * 0x800C6C50 = 1.0 (float, k_triggeredStartEaseOffset in this cartridge's tables)
 * 0x800C6C54 = 0.017453294 (float, unnamed in this cartridge's tables)
 * 0x800C6C58 = 0.017453294 (float, k_triggeredHeadingSmoothDegToRad in this cartridge's tables)
 * 0x800C6C5C = 0.1 (float, unnamed in this cartridge's tables)
 * 0x800C6C60 = 0.017453294 (float, k_triggeredSecondaryBlendDegToRad in this cartridge's tables)
 * 0x800C6C64 = 0.017453294 (float, unnamed in this cartridge's tables)
 * 0x800C6C68 = 0.1 (float, k_triggeredSecondarySmoothFactor in this cartridge's tables)
 * 0x800C6C6C = 0.017453294 (float, k_triggeredTertiaryBlendDegToRad in this cartridge's tables)
 * 0x800C6C70 = 0.017453294 (float, k_triggeredTertiarySmoothDegToRad in this cartridge's tables)
 * 0x800C6C74 = 0.1 (float, unnamed in this cartridge's tables)
 */
#include "WEAPONS/BARREL_APPLYCLAMPEDTURN.H"

void Playerai_AdvanceRouteCursor(void *);

void * Playerai_GetRouteCursorPoint(struct Cursor *);

void *Playerai_GetRouteCursorNextPoint(struct Cursor *);

void Graphu64_SubtractVectors(void *, void *, void *);


f32 Barrel_GetSignedAngleToPoint(void *, CVector3);

 /* extern */

extern char g_triggeredMotionDispatchTable;

extern void PlayerMatrix_UpdateTriggeredMotion(struct LevelActor *levelActor, struct Dest *behavior);

extern void Device_BuildPlayerMatrix(struct LevelActor *levelActor, struct Dest *behavior);

extern f32 k_triggeredInitialMotionScale;

void Triggered_PositionPlatformRider(SharedPlayer *actor, Dest *rider) {
    CVector3 point;
    CTurretIntelligence *segment;
    f32 t;
    f32 phase;
    f32 amp;
    f32 bob;
    f32 segmentYaw;
    CVector3 *base;
    LevelActor *owner;
    t = rider->cueTimer;
    segment = &((struct NavigationTrack *)(actor->actor.definition))->segment;
    bob = segment->rate;
    __builtin_memcpy(&segmentYaw, &segment->m_GunNode, sizeof segmentYaw);
#line 297
    if (t < 0.0f) {
        t = 0.0f;
    } else if (t > 1.0f) {
        t = 1.0f;
    }
    if (segment->linear == 0) {
        t = Defs_CosineEase(t);
    }
    owner = &actor->actor;
    point = rider->positionA0;
    base = &rider->positionA0;
    point.y += segment->rise;
    if (segment->moving != 0) {
        point.x += segment->radius * sinf(segment->angle);
        point.z += segment->radius * cosf(segment->angle);
    }
    Graphu64_InterpolateVector(&rider->previousPosition, t, base, &point);
    switch (segment->bobMode) {
    case 0:
        rider->previousPosition.y += bob * sinf(rider->wavePhase);
        break;
    case 1:
        phase = rider->wavePhase;
        amp = 0.25f;
        rider->previousPosition.y += bob * (sinf(phase) * amp);
        rider->previousPosition.y += bob * (sinf(phase * 1.1f) * amp);
        rider->previousPosition.y += bob * (sinf(phase * 1.2f) * amp);
        rider->previousPosition.y += bob * (sinf(phase * 1.3f) * amp);
        break;
    }
    rider->previousPosition.x += rider->platformShake.x;
    rider->previousPosition.y += rider->platformShake.y;
    rider->previousPosition.z += rider->platformShake.z;
    switch (segment->yawMode) {
    case 0:
        owner->yaw = rider->height9C + t * ((rider->height9C + segmentYaw) - rider->height9C);
        break;
    case 1:
        if (rider->entry_flags & 0x400) {
            break;
        }
    case 2:
        owner->yaw += segmentYaw * 0.06666667f;
        break;
    }
    if (segment->moving == 0) {
        Region_SetNodeGroupHeight(owner->model, Region_GetPolygonHeight(owner->model, owner->position0.x, owner->position0.z) + rider->previousPosition.y - owner->position0.y);
    }
}

struct Cursor;

/* Warning: Gap in callee-saved word stack region.
 * Saved: [0x40, 0x44, 0x48, 0x4c, 0x50, 0x54, 0x58, 0x68, 0x6c], gap at: 0x5c. */
/* Steers an actor along path nodes, blending direction, speed and orientation as it advances waypoints. */
void Triggered_AdvancePathMotion(struct LevelActor *levelActor, Dest *pathState) {
    SharedPlayer *actor = (SharedPlayer *)levelActor;
    LevelActor *path = &actor->actor;
    Triple initial;
    CVector3 vec0;
    CVector3 vec1;
    f32 advancedBlend;
    f32 remainingPause;
    f32 previousBlend;
    f32 unusedPathInterpolationOne;
    f32 previousDirectionY;
    f32 previousDirectionZ;
    f32 pauseOrDirectionZ;
    f32 currentHeading;
    f32 currentSecondaryAngle;
    f32 currentTertiaryAngle;
    f32 blendRate;
    f32 targetDistance;
    f32 unusedPathInterpolationTwo;
    f32 segmentDirectionY;
    f32 segmentDirectionZ;
    f32 arg0_2;
    f32 initialHeading;
    f32 initialSecondaryAngle;
    f32 initialTertiaryAngle;
    f32 arrivalRadius;
    f32 movementSpeed;
    u16 half;
    struct PathMotionWaypoint *segmentNode;
    void *pathCursor;
    struct PathMotionWaypoint *targetNode;
    pathCursor = &pathState->routeCursor;
    targetNode = Playerai_GetRouteCursorPoint(pathCursor);
    initial = targetNode->pos;
    Graphu64_SubtractVectors(&vec0, &initial, &path->position0);
    segmentNode = Playerai_GetRouteCursorNextPoint(pathCursor);
    targetDistance = sqrtf(vec0.x * vec0.x + vec0.y * vec0.y + vec0.z * vec0.z);
    arrivalRadius = targetNode->arrivalRadius;
    blendRate = segmentNode->directionBlendRate;
    if (arrivalRadius < 3.0f) {
        arrivalRadius = 3.0f;
    }
    if (targetDistance <= arrivalRadius * 10.24f) {
        path->directionBlend = 0.0f;
        segmentNode->flags = (u16) (segmentNode->flags & 0x7FFF);
        Playerai_AdvanceRouteCursor(pathCursor);
        path->previousDirection = path->pathDirection;
        path->initialSecondaryAngle = pathState->tilt.y;
        arg0_2 = path->yaw;
        path->initialTertiaryAngle = pathState->tilt.z;
        path->initialHeading = (f32) arg0_2;
        return;
    }
    if (segmentNode->flags & 2) {
        previousBlend = path->directionBlend;
        if (previousBlend <= 0.0f) {
            path->directionBlend = blendRate;
        } else {
            advancedBlend = previousBlend + blendRate;
            path->directionBlend = advancedBlend;
            if (advancedBlend > 1.0f) {
                path->directionBlend = 1.0f;
            }
        }
        if (segmentNode == targetNode) {
            Graphu64_SubtractVectors(&vec1, segmentNode, &path->position0);
        } else {
            Graphu64_SubtractVectors(&vec1, targetNode, segmentNode);
        }
        Graphu64_NormalizeVec3(&vec1);
        ;
        vec1.x = path->previousDirection.x + path->directionBlend * (vec1.x - path->previousDirection.x);
        segmentDirectionY = path->previousDirection.y;
        vec1.y = segmentDirectionY + path->directionBlend * (vec1.y - segmentDirectionY);
        segmentDirectionZ = path->previousDirection.z;
        vec1.z = segmentDirectionZ + path->directionBlend * (vec1.z - segmentDirectionZ);
        Graphu64_NormalizeVec3(&vec1);
        if (path->directionBlend >= 1.0f) {
            goto block_17;
        }
    } else {
        Graphu64_NormalizeVec3(&vec0);
        ;
        vec1.x = path->previousDirection.x + blendRate * (vec0.x - path->previousDirection.x);
        previousDirectionY = path->previousDirection.y;
        vec1.y = previousDirectionY + blendRate * (vec0.y - previousDirectionY);
        previousDirectionZ = path->previousDirection.z;
        vec1.z = previousDirectionZ + blendRate * (vec0.z - previousDirectionZ);
        Graphu64_NormalizeVec3(&vec1);
        block_17:
        path->previousDirection = vec1;
    }
    path->pathDirection = vec1;
    half = segmentNode->flags;
    if (half & 1) {
        if (path->movementSpeed > 0.0f && !(half & 0x8000)) {
            movementSpeed = path->movementSpeed + (cosf((1.0f - segmentNode->speedCurvePhase) * 3.1415927f) + 1.0f) * (-path->movementSpeed * 0.5f);
            if (movementSpeed <= 0.3f) {
                path->pauseRemaining = (f32) (segmentNode->pauseDuration * 15.0f);
                movementSpeed = 0.0f;
                segmentNode->flags = (u16) (segmentNode->flags | 0x8000);
            }
        } else {
            pauseOrDirectionZ = path->pauseRemaining;
            movementSpeed = 0.0f;
            if (pauseOrDirectionZ > 0.0f) {
                remainingPause = pauseOrDirectionZ - g_frameElapsedTime;
                path->pauseRemaining = remainingPause;
                if (remainingPause <= 0.0f) {
                    path->pauseRemaining = 0.0f;
                }
            } else if (pauseOrDirectionZ == 0.0f) {
                movementSpeed = path->movementSpeed + (cosf((1.0f - segmentNode->speedCurvePhase) * 3.1415927f) + 1.0f) * ((segmentNode->targetSpeed - path->movementSpeed) * 0.5f);
            }
        }
    } else {
        movementSpeed = path->movementSpeed + (cosf(2.670354f) + 1.0f) * ((segmentNode->targetSpeed - path->movementSpeed) * 0.5f);
    }
    if (path->motionState & 8) {
        movementSpeed = 0.0f;
    }
    path->movementSpeed = movementSpeed;
    pathState->previousPosition.x = (f32) (path->position0.x + vec1.x * movementSpeed * g_frameElapsedTime);
    pathState->previousPosition.y = (f32) (path->position0.y + vec1.y * movementSpeed * g_frameElapsedTime);
    pauseOrDirectionZ = vec1.z;
    pathState->previousPosition.z = (f32) (path->position0.z + pauseOrDirectionZ * movementSpeed * g_frameElapsedTime);
    if (segmentNode->flags & 8) {
        if ((segmentNode->flags & 0x42) == 0x42) {
            initialHeading = path->initialHeading;
            path->yaw = (f32) (initialHeading + path->directionBlend * (segmentNode->headingDegrees * 0.017453294f - initialHeading));
        } else {
            currentHeading = path->yaw;
            path->yaw = (f32) (currentHeading + (segmentNode->headingDegrees * 0.017453294f - currentHeading) * 0.1f);
        }
    } else {
        Barrel_ApplyClampedTurn(actor, pathState, 10.0f, Barrel_GetSignedAngleToPoint(actor, pathState->previousPosition));
#line 492
    }
    if (segmentNode->flags & 4) {
        if ((segmentNode->flags & 0x22) == 0x22) {
            initialSecondaryAngle = path->initialSecondaryAngle;
            pathState->tilt.y = (f32) (initialSecondaryAngle + path->directionBlend * (segmentNode->secondaryAngleDegrees * 0.017453294f - initialSecondaryAngle));
        } else {
            currentSecondaryAngle = pathState->tilt.y;
            pathState->tilt.y = (f32) (currentSecondaryAngle + (segmentNode->secondaryAngleDegrees * 0.017453294f - currentSecondaryAngle) * 0.1f);
        }
    }
    if (segmentNode->flags & 0x10) {
        if ((segmentNode->flags & 0x82) == 0x82) {
            initialTertiaryAngle = path->initialTertiaryAngle;
            pathState->tilt.z = (f32) (initialTertiaryAngle + path->directionBlend * (segmentNode->tertiaryAngleDegrees * 0.017453294f - initialTertiaryAngle));
            return;
        }
        currentTertiaryAngle = pathState->tilt.z;
        pathState->tilt.z = (f32) (currentTertiaryAngle + (segmentNode->tertiaryAngleDegrees * 0.017453294f - currentTertiaryAngle) * 0.1f);
    }
}

/** Perform no operation. */
void Triggered_PathMotionNoOp(void) {
}

/* Picks the motion sound from the behavior record's platform phase and, at rest, its action state. */
s32 Triggered_SelectMotionSound(struct LevelActor *context, Dest *option) {
    s32 result;
    switch (option->motionPhase) {
    case 3:
        return 21120;
    case 1:
    case 2:
        return 21140;
    case 0:
        result = 21100;
        switch (option->state) {
        case 0:
        case 2:
            return 21100;
        case 1:
        case 3:
            return 21110;
        }
        break;
    default:
        return 21100;
    case 4:
        return 21130;
    }
    return result;
}

extern s32 Rumble_TestActorStateBit(void *, void *);
void Triggered_TestActorStateCallback(void *actorHandle) {
    Rumble_TestActorStateBit(&g_world, actorHandle);
#line 547
}

void Triggered_InitializeMotionState(struct LevelActor *object, struct Dest *state)
{
    SharedPlayer *actor = object;
    Dest *motionState = state;
    f32 k;
    f32 value;
    f32 scaled;
    ActorMotionResource *motionResource;
    ActorMotionDefinition *motionDefinition;

    motionResource = ((ActorMotionResource *)(actor->actor.definition));
#line 560
    k = k_triggeredInitialMotionScale;
    ((motionState->table) = (&g_triggeredMotionDispatchTable));
#line 562
    ((motionState->enter) = (&PlayerMatrix_UpdateTriggeredMotion));
#line 563
    ((motionState->callback11C) = (&Device_BuildPlayerMatrix));
#line 564
    motionState->tilt.y = 0;
    motionState->tilt.z = 0;
    motionDefinition = &motionResource->motion;
    value = motionDefinition->speed;
    motionState->actionTimer = 0;
    motionState->actionDuration = 0;
    motionState->cueTimer = value;
    scaled = motionDefinition->speed;
    scaled = scaled * k;
    actor->actor.previousDirection.x = 0;
    actor->actor.previousDirection.y = 0;
    actor->actor.previousDirection.z = 0;
    actor->actor.directionBlend = 0;
    actor->actor.movementSpeed = 0;
    actor->actor.pauseRemaining = 0;
    motionState->wavePhase = scaled;
    if (motionResource->motion.flags & 4) {
        actor->actor.flags = actor->actor.flags & ~0x2000;
    }
}

void Triggered_ResetMotionState(struct LevelActor *object, struct Dest *state) {
    SharedPlayer *player = object;
    Dest *motionState = state;
    motionState->state = 0;
    Actor_RequestActorState(player, motionState, 0);
    if (motionState->routeCursor.state == 1) {
        motionState->routeCursor.previous = motionState->routeCursor.frame;
        Actor_RequestActorState(player, motionState, 4);
    }
    if (Rumble_TestActorStateBit(&g_world, player) == 0) {
        player->actor.flags &= ~0x100;
    }
}

/* ROM-grounded data: src/k_triggeredFullTurnFloatUsRev1.c */
const float k_triggeredUpdatetriggeredmotionFloatConstantWords[1] = {
    6.283186f,
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
