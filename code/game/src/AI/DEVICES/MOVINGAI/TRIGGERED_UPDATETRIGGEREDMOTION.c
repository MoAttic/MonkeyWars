#include <math.h>
#include "COMMON/FIXED_STEP.H"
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


struct SharedTrackObject;
extern void Track_RequestTrackByIds(LevelActor *owner, TrackRequestIds *obj);

void Triggered_StartTriggerAnimation(struct LevelActor *actor, struct Dest *motionState, Trigger *trigger) {
    extern void Rumble_SetActorStateBit(Shared_World *a, void *b, int c);
    MovingAI_RequestMotionAnimation(actor, motionState, trigger->trackArgument);
    ((LevelActor *)actor)->flags = (s32)((u32)((LevelActor *)actor)->flags | 0x2100U);
    Gobjinst_AdvanceActorRootMotion(actor, g_frameElapsedTime);
    Rumble_SetActorStateBit(&g_world, actor, 0);
}

void Triggered_ClearCollisionAndActivate(LevelActor *actor,
                                         struct Dest *unusedBehavior,
                                         struct Trigger *unusedTriggerRecord) {
    (void)unusedBehavior;
    (void)unusedTriggerRecord;
    extern void Rumble_SetActorStateBit(Shared_World *, void *, s32);
    s32 v = actor->flags;
    v = (s32)((u32)v & ~0x2000U);
    v = (s32)((u32)v & ~0x100U);
    actor->flags = v;
    Rumble_SetActorStateBit(&g_world, actor, 1);
}

void Triggered_EnableTriggeredActorState(Trigger *trigger) {
    Scene_SetLevelActorStateBit(&g_world, trigger->owner, trigger->actor, 1);
}

void Triggered_DeactivateForSequence(LevelActor *actor, struct Dest *behavior, struct Trigger *unusedTriggerRecord) {
    (void)unusedTriggerRecord;
    s32 *sequenceFlags = (s32 *)&behavior->flags;
    extern void Rumble_SetActorStateBit(Shared_World *, void *, s32);
    actor->flags = (s32)((u32)actor->flags | 0x2100U);
    if (Cinema_IsSequenceInWindow() != 0) {
        *sequenceFlags = (s32)((u32)*sequenceFlags | 0x200U);
    }
    Gobjinst_AdvanceActorRootMotion(actor, g_frameElapsedTime);
    Rumble_SetActorStateBit(&g_world, actor, 0);
}

void Triggered_DisableTriggeredActorState(Trigger *trigger) {
    Scene_SetLevelActorStateBit(&g_world, trigger->owner, trigger->actor, 0);
}

void Triggered_RequestTrackAndDeactivate(LevelActor *actor, void *unusedContext, void *trackRequest) {
    extern void Rumble_SetActorStateBit(Shared_World *, void *, s32);
    (void)unusedContext;
    Track_RequestTrackByIds((LevelActor *)actor, (TrackRequestIds *)trackRequest);
    actor->flags = (s32)((u32)actor->flags | 0x2100U);
    Rumble_SetActorStateBit(&g_world, actor, 0);
}

void Triggered_RequestTrackById(void *trackRequest) {
    Track_RequestTrackByIds(0, (TrackRequestIds *)trackRequest);
}
#line 80

/** Copy the source byte at offset 7 into two fields under object offset 0x18. */
void Triggered_SetPairedDefinitionBytes(LevelActor *actor, struct Dest *unusedContext, Trigger *triggerRecord) {
    (void)unusedContext;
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
    (void)renderContext;
    (void)settingsRecord;
    char *actor = (char *)levelActor;
    int i;
    int n;
    void *child;

    n = (s32)(s8)((LevelActor *)(void *)actor)->stateE7;
    for (i = 0; i < n; i++) {
        child = Gobjinst_RequestAnimatedModelVariant(actor, i);
        if (child != 0) {
            Geometry_DrawModelResource((void **)child, ((void *)(((LevelActor *)(void *)actor)->animationMatrices)), 1, &((LevelActor *)(void *)actor)->lighting[g_lightingBufferIndex], 0, ((LevelActor *)(void *)actor)->renderPass);
#line 102
        }
    }
}

extern float g_frameElapsedTime;

/* Sends the platform on its way: down or up as its segment says. */
static void Triggered_StartTravel(Dest *motion, const CTurretIntelligence *segment) {
    if (((u32)segment->flags & 0x400000U) != 0U) {
        motion->motionPhase = 1;
    } else if (((u32)segment->flags & 0x800000U) != 0U) {
        motion->motionPhase = 4;
    }
}

/* Counts the time the trigger has held. A hold segment keeps the motion until the input is held. */
static void Triggered_WaitForTrigger(const SharedPlayer *actor, Dest *motion, const CTurretIntelligence *segment) {
    if (((u32)segment->flags & 0xC00000U) == 0U) {
        return;
    }
    if (((u32)segment->flags & 0x04000000U) != 0U) {
        if (((u32)actor->actor.motionState & 0x40U) == 0U) {
            motion->triggerTime = 0.0f;
            return;
        }
        motion->triggerTime += g_frameElapsedTime;
    } else if (motion->triggerTime > 0.0f || ((u32)actor->actor.motionState & 0x20U) != 0U) {
        motion->triggerTime += g_frameElapsedTime;
    }
    if (motion->triggerTime >= segment->range) {
        motion->motionTimer = 0.0f;
        if (((u32)segment->flags & 0x01000000U) != 0U) {
            motion->motionPhase = 3;
        } else {
            Triggered_StartTravel(motion, segment);
        }
    }
}

static void Triggered_Shake(Dest *motion, const CTurretIntelligence *segment) {
    const f32 shakeMin = -0.512f;
    const f32 shakeMax = 0.512f;

    motion->platformShake.x = Graphu64_RandomBetween(shakeMin, shakeMax);
    motion->platformShake.y = Graphu64_RandomBetween(shakeMin, shakeMax);
    motion->platformShake.z = Graphu64_RandomBetween(shakeMin, shakeMax);
    motion->motionTimer += g_frameElapsedTime;
    if (45.0f < motion->motionTimer) {
        motion->motionTimer = 0.0f;
        Triggered_StartTravel(motion, segment);
    }
}

/* Raises the platform offset along the eased travel time. */
static void Triggered_ApplyTravel(Dest *motion, const CTurretIntelligence *segment) {
    const f32 displacement = segment->m_FireAngle;

    if (segment->duration > 0.0f) {
        motion->platformShake.y = -displacement * Defs_CosineEase(motion->motionTimer / segment->duration);
    } else {
        motion->platformShake.y = -displacement;
    }
}

/* Whether a platform that has arrived goes back: some wait for a rider, some for the rider to leave. */
static bool Triggered_MayReturn(const SharedPlayer *actor, const CTurretIntelligence *segment) {
    const bool ridden = ((u32)actor->actor.motionState & 0x40U) != 0U;

    if (((u32)segment->flags & 0x08000000U) != 0U && !ridden) {
        return false;
    }
    return ((u32)segment->flags & 0x10000000U) == 0U || !ridden;
}

static void Triggered_TravelOut(SharedPlayer *actor, Dest *motion, const CTurretIntelligence *segment) {
    if (motion->motionTimer < segment->duration) {
        motion->motionTimer += g_frameElapsedTime;
    } else if (((u32)segment->flags & 0x02000000U) != 0U) {
        actor->actor.flags = (s32)((u32)actor->actor.flags & ~0x2000U);
    } else {
        motion->motionTimer = segment->duration;
        if (Triggered_MayReturn(actor, segment)) {
            motion->motionPhase = 2;
        }
    }
    Triggered_ApplyTravel(motion, segment);
}

static void Triggered_TravelBack(Dest *motion, const CTurretIntelligence *segment) {
    if (motion->motionTimer > 0.0f) {
        motion->motionTimer -= g_frameElapsedTime;
    } else {
        motion->motionPhase = 0;
        motion->triggerTime = 0.0f;
    }
    Triggered_ApplyTravel(motion, segment);
}

static void Triggered_TravelOnce(SharedPlayer *actor, Dest *motion, const CTurretIntelligence *segment) {
    if (motion->motionTimer < segment->duration) {
        motion->motionTimer += g_frameElapsedTime;
    }
    Triggered_ApplyTravel(motion, segment);
    if (((u32)segment->flags & 0x02000000U) != 0U) {
        actor->actor.flags = (s32)((u32)actor->actor.flags & ~0x2000U);
    }
}

/* Advance triggered shaking and vertical motion, invalidating animation on a state change. */
void Triggered_UpdateTriggeredMotion(SharedPlayer *actor, Dest *motion) {
    const CTurretIntelligence *segment = &((struct NavigationTrack *)(actor->actor.definition))->segment;
    const s32 oldState = (s32)motion->motionPhase;

    switch (oldState) {
    case 0:
        Triggered_WaitForTrigger(actor, motion, segment);
        break;
    case 3:
        Triggered_Shake(motion, segment);
        break;
    case 1:
        Triggered_TravelOut(actor, motion, segment);
        break;
    case 2:
        Triggered_TravelBack(motion, segment);
        break;
    case 4:
        Triggered_TravelOnce(actor, motion, segment);
        break;
    default:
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

struct Cursor;
void * Playerai_GetRouteCursorPoint(struct Cursor *);

void *Playerai_GetRouteCursorNextPoint(struct Cursor *);

void Graphu64_SubtractVectors(void *, void *, void *);


f32 Barrel_GetSignedAngleToPoint(void *, CVector3);

 /* extern */

extern uintptr_t g_triggeredMotionDispatchTable[84];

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
    default:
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
        if (((u32)rider->entry_flags & 0x400U) != 0U) {
            break;
        }
        [[fallthrough]];
    case 2:
        owner->yaw += segmentYaw * 0.06666667f;
        break;
    default:
        break;
    }
    if (segment->moving == 0) {
        Region_SetNodeGroupHeight(owner->model, Region_GetPolygonHeight(owner->model, owner->position0.x, owner->position0.z) + rider->previousPosition.y - owner->position0.y);
    }
}

struct Cursor;

/* The direction between two headings at a blend weight, kept a unit vector. */
static CVector3 Triggered_BlendDirection(CVector3 from, CVector3 to, f32 weight) {
    CVector3 blended;

    blended.x = from.x + weight * (to.x - from.x);
    blended.y = from.y + weight * (to.y - from.y);
    blended.z = from.z + weight * (to.z - from.z);
    Graphu64_NormalizeVec3(&blended.x);
    return blended;
}

/* The heading of this step: a blending node turns toward the next node over several steps, any other toward the one
 * ahead. The heading is remembered once the turn is complete. */
static CVector3 Triggered_PathDirection(LevelActor *path, struct PathMotionWaypoint *segmentNode,
                                        struct PathMotionWaypoint *targetNode, CVector3 ahead) {
    const f32 blendRate = segmentNode->directionBlendRate;
    CVector3 heading;

    if (((u32)segmentNode->flags & 2U) == 0U) {
        Graphu64_NormalizeVec3(&ahead.x);
        heading = Triggered_BlendDirection(path->previousDirection, ahead, blendRate);
        path->previousDirection = heading;
        return heading;
    }
    if (path->directionBlend <= 0.0f) {
        path->directionBlend = blendRate;
    } else {
        path->directionBlend += blendRate;
        if (path->directionBlend > 1.0f) {
            path->directionBlend = 1.0f;
        }
    }
    if (segmentNode == targetNode) {
        Graphu64_SubtractVectors(&heading, segmentNode, &path->position0);
    } else {
        Graphu64_SubtractVectors(&heading, targetNode, segmentNode);
    }
    Graphu64_NormalizeVec3(&heading.x);
    heading = Triggered_BlendDirection(path->previousDirection, heading, path->directionBlend);
    if (path->directionBlend >= 1.0f) {
        path->previousDirection = heading;
    }
    return heading;
}

/* The speed eased toward the node's target speed by the node's phase of the curve. */
static f32 Triggered_EasedSpeed(const LevelActor *path, const struct PathMotionWaypoint *node, f32 phase) {
    return path->movementSpeed + (cosf(phase) + 1.0f) * ((node->targetSpeed - path->movementSpeed) * 0.5f);
}

/* At a pausing node the actor brakes to a stop, waits, then speeds up again. */
static f32 Triggered_PausingSpeed(LevelActor *path, struct PathMotionWaypoint *node) {
    const f32 phase = (1.0f - node->speedCurvePhase) * 3.1415927f;

    if (path->movementSpeed > 0.0f && ((u32)node->flags & 0x8000U) == 0U) {
        const f32 braked = path->movementSpeed + (cosf(phase) + 1.0f) * (-path->movementSpeed * 0.5f);
        if (braked > 0.3f) {
            return braked;
        }
        path->pauseRemaining = (f32) (node->pauseDuration * 15.0f);
        node->flags = (u16)((u32)node->flags | 0x8000U);
        return 0.0f;
    }
    if (path->pauseRemaining > 0.0f) {
        path->pauseRemaining -= g_frameElapsedTime;
        if (path->pauseRemaining <= 0.0f) {
            path->pauseRemaining = 0.0f;
        }
    } else if (path->pauseRemaining == 0.0f) {
        return Triggered_EasedSpeed(path, node, phase);
    }
    return 0.0f;
}

static f32 Triggered_PathSpeed(LevelActor *path, struct PathMotionWaypoint *node) {
    f32 speed;

    if (((u32)node->flags & 1U) != 0U) {
        speed = Triggered_PausingSpeed(path, node);
    } else {
        speed = Triggered_EasedSpeed(path, node, 2.670354f);
    }
    return ((u32)path->motionState & 8U) != 0U ? 0.0f : speed;
}

/* Turns an angle toward a node's: over the whole blend when the node asks for that, else a tenth of the way an authored
 * frame. */
static f32 Triggered_SteerAngle(f32 current, f32 initial, f32 degrees, f32 blend, bool blending) {
    if (blending) {
        return (f32) (initial + blend * (degrees * 0.017453294f - initial));
    }
    return (f32) (current + (degrees * 0.017453294f - current) * Game_StepBlend(0.1f, g_frameElapsedTime));
}

static void Triggered_OrientOnPath(SharedPlayer *actor, Dest *pathState, const struct PathMotionWaypoint *node) {
    LevelActor *path = &actor->actor;
    const u16 flags = node->flags;

    if (((u32)flags & 8U) != 0U) {
        path->yaw = Triggered_SteerAngle(path->yaw, path->initialHeading, node->headingDegrees, path->directionBlend,
                                         ((u32)flags & 0x42U) == 0x42U);
    } else {
        Barrel_ApplyClampedTurn(actor, pathState, 10.0f, Barrel_GetSignedAngleToPoint(actor, pathState->previousPosition));
    }
    if (((u32)flags & 4U) != 0U) {
        pathState->tilt.y = Triggered_SteerAngle(pathState->tilt.y, path->initialSecondaryAngle,
                                                 node->secondaryAngleDegrees, path->directionBlend,
                                                 ((u32)flags & 0x22U) == 0x22U);
    }
    if (((u32)flags & 0x10U) != 0U) {
        pathState->tilt.z = Triggered_SteerAngle(pathState->tilt.z, path->initialTertiaryAngle,
                                                 node->tertiaryAngleDegrees, path->directionBlend,
                                                 ((u32)flags & 0x82U) == 0x82U);
    }
}

/* Steers an actor along path nodes, blending direction, speed and orientation as it advances waypoints. */
void Triggered_AdvancePathMotion(struct LevelActor *levelActor, Dest *pathState) {
    SharedPlayer *actor = (SharedPlayer *)levelActor;
    LevelActor *path = &actor->actor;
    CVector3 ahead;
    void *pathCursor = &pathState->routeCursor;
    struct PathMotionWaypoint *targetNode = Playerai_GetRouteCursorPoint(pathCursor);
    Triple initial = targetNode->pos;

    Graphu64_SubtractVectors(&ahead, &initial, &path->position0);
    struct PathMotionWaypoint *segmentNode = Playerai_GetRouteCursorNextPoint(pathCursor);
    const f32 targetDistance = sqrtf(ahead.x * ahead.x + ahead.y * ahead.y + ahead.z * ahead.z);
    f32 arrivalRadius = targetNode->arrivalRadius;
    if (arrivalRadius < 3.0f) {
        arrivalRadius = 3.0f;
    }
    if (targetDistance <= arrivalRadius * 10.24f) {
        path->directionBlend = 0.0f;
        segmentNode->flags = (u16)((u32)segmentNode->flags & 0x7FFFU);
        Playerai_AdvanceRouteCursor(pathCursor);
        path->previousDirection = path->pathDirection;
        path->initialSecondaryAngle = pathState->tilt.y;
        path->initialTertiaryAngle = pathState->tilt.z;
        path->initialHeading = path->yaw;
        return;
    }
    const CVector3 heading = Triggered_PathDirection(path, segmentNode, targetNode, ahead);
    path->pathDirection = heading;
    const f32 speed = Triggered_PathSpeed(path, segmentNode);
    path->movementSpeed = speed;
    pathState->previousPosition.x = (f32) (path->position0.x + heading.x * speed * g_frameElapsedTime);
    pathState->previousPosition.y = (f32) (path->position0.y + heading.y * speed * g_frameElapsedTime);
    pathState->previousPosition.z = (f32) (path->position0.z + heading.z * speed * g_frameElapsedTime);
    Triggered_OrientOnPath(actor, pathState, segmentNode);
}

/* Picks the motion sound from the behavior record's platform phase and, at rest, its action state. */
s32 Triggered_SelectMotionSound(struct LevelActor *context, Dest *option) {
    (void)context;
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
        default:
            break;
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
    SharedPlayer *actor = (SharedPlayer *)object;
    Dest *motionState = state;
    f32 k;
    f32 value;
    f32 scaled;
    ActorMotionResource *motionResource;
    ActorMotionDefinition *motionDefinition;

    motionResource = ((ActorMotionResource *)(actor->actor.definition));
#line 560
    k = k_triggeredInitialMotionScale;
    ((motionState->table) = (g_triggeredMotionDispatchTable));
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
    if (((u32)motionResource->motion.flags & 4U) != 0U) {
        actor->actor.flags = (s32)((u32)actor->actor.flags & ~0x2000U);
    }
}

void Triggered_ResetMotionState(struct LevelActor *object, struct Dest *state) {
    SharedPlayer *player = (SharedPlayer *)object;
    Dest *motionState = state;
    motionState->state = 0;
    Actor_RequestActorState(player, motionState, 0);
    if (motionState->routeCursor.state == 1) {
        motionState->routeCursor.previous = motionState->routeCursor.frame;
        Actor_RequestActorState(player, motionState, 4);
    }
    if (Rumble_TestActorStateBit(&g_world, player) == 0) {
        player->actor.flags = (s32)((u32)player->actor.flags & ~0x100U);
    }
}

/* ROM-grounded data: src/k_triggeredFullTurnFloatUsRev1.c */
const float k_triggeredUpdatetriggeredmotionFloatConstantWords[1] = {
    6.283186f,
};
#if defined(__has_include)
#endif
/* end of guest layout checks */
