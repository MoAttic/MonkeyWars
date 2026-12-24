#include "PORT/GAME_AUDIO.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WORLD.H"
#include <math.h>
#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/SHARED_PARTICLEINSTANCE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/TRIPLE.H"
#include "particle/PARTICLE_UPDATETYPEDMOTION.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "COMMON/APPROACHLOCATION.H"
#include "COMMON/GAME_SESSION.H"

/* 8027A0F4.CPP */
static inline void makeImpulse(CVector3 *input,f32 scale,CVector3 *out){Graphu64_ScaleVector(out,input,scale);}
static inline void addImpulse(CVector3 *v,CVector3 *impulse){Graphu64_AddVec3(v,v,impulse);}
void Particle_SteerSoundTrackingParticle(void *particle) {
    Shared_Particle *steeringParticle = particle;
    CVector3 targetPosition;
    CVector3 offsetToTarget;
    CVector3 basisPoint;
    CQuatern currentDirectionQuaternion;
    CQuatern wantedDirectionQuaternion;
    CQuatern steeredDirectionQuaternion;
    Matrix steeringMatrix;
    CVector3 impulseVector;
    CVector3 accelerationDirection;
    CVector3 *acceleratedVelocity;
    CVector3 *direction;
    CVector3 *unusedPointer;
    f32 initialVelocityZ;
    f32 acceleratedVelocityZ;
    f32 acceleratedSpeed;
    f32 initialVelocityY;
    f32 initialSpeed;
    f32 scale;
    f32 acceleratedVelocityY;
    f32 speedLimit;
    f32 initialVelocityX;
    f32 attractionDistanceOffset;
    f32 acceleratedVelocityX;
    f32 amount;

    s32 unusedValue;s32 id;
    CVector3 *unusedPointer1;
    LevelActor *target;
    CVector3 *steeredDirection;
    SteeringSound *sound;
    SteeringSettings *motion;

    if (steeringParticle->flags & 0x10000) {
        if (((uintptr_t)(steeringParticle->sound))!= 0) {
            G_SoundStop((uint32_t)(uintptr_t)(((void *)(steeringParticle->sound))));
            ((steeringParticle->sound) = (void *)(0));
        }
    } else {
        id=1840;sound = ((SteeringSound *)(steeringParticle->sound));
        if (sound != 0) {
            if ((sound->id != id) || (sound->handle == -1)) {
                Particle_StopSound(steeringParticle);
                goto block_7;
            }
        } else {
block_7:
            ((steeringParticle->sound) = ((void *)(uintptr_t)G_SoundAt(1840, steeringParticle->inst.pos, -1)));
        }
        target = ((LevelActor *)(steeringParticle->target));
        if ((target != 0) && (steeringParticle->time > g_particleAttractionDelay)) {
            direction = &steeringParticle->direction;
            currentDirectionQuaternion = Graphu64_BuildDirectionQuaternion(direction);
            initialVelocityX = steeringParticle->inst.velocity.x;
            initialVelocityY = steeringParticle->inst.velocity.y;
            initialVelocityZ = steeringParticle->inst.velocity.z;
            initialSpeed = sqrtf((initialVelocityX * initialVelocityX) + (initialVelocityY * initialVelocityY) + (initialVelocityZ * initialVelocityZ));

            targetPosition = target->behavior.attachmentPosition;
            Graphu64_SubtractVectors(&offsetToTarget, &targetPosition, &steeringParticle->inst.pos);
            amount = sqrtf((offsetToTarget.x * offsetToTarget.x) + (offsetToTarget.y * offsetToTarget.y) + (offsetToTarget.z * offsetToTarget.z));
            if (amount < g_particleAttractionMinimumDistance) {
                steeredDirectionQuaternion = Graphu64_BuildDirectionQuaternion(&offsetToTarget);
                MatrixFromQuaternion(&steeredDirectionQuaternion.x, steeringMatrix.m);
                basisPoint.x = 0;
                basisPoint.y = 0;
                basisPoint.z = g_particleAttractionBasisZ;
                Graphu64_TransformPoint(&steeringMatrix, &basisPoint, direction);
                Graphu64_ScaleVector(&steeringParticle->inst.velocity, direction, initialSpeed);
                return;
            }
            if (g_particleAttractionFarDistance < amount) {
                targetPosition.y += g_particleAttractionMinimumDistance;
                Graphu64_SubtractVectors(&offsetToTarget, &targetPosition, &steeringParticle->inst.pos);
                amount = sqrtf((offsetToTarget.x * offsetToTarget.x) + (offsetToTarget.y * offsetToTarget.y) + (offsetToTarget.z * offsetToTarget.z));
            }
            Graphu64_NormalizeVec3(&offsetToTarget.x);
            wantedDirectionQuaternion = Graphu64_BuildDirectionQuaternion(&offsetToTarget);
            if (amount < g_particleAttractionNearDistance) {
                attractionDistanceOffset = amount - g_particleAttractionDistanceOffset;
                if (attractionDistanceOffset < 0.0f) {
                    amount = 0.0f;
                } else {
                    amount = attractionDistanceOffset * g_particleAttractionDistanceScale;
                }
                amount = g_particleAttractionFalloffBase - (amount * g_particleAttractionFalloffScale);
            } else {
                amount = g_particleAttractionMaximumStrength;
            }
            Graphu64_NormalizeQuaternion(&wantedDirectionQuaternion.x);
            Graphu64_NormalizeQuaternion(&currentDirectionQuaternion.x);
            Graphu64_InterpolateQuaternionWithLinearFallback(&steeredDirectionQuaternion, amount, &currentDirectionQuaternion, &wantedDirectionQuaternion);
            MatrixFromQuaternion(&steeredDirectionQuaternion.x, steeringMatrix.m);
            steeredDirection = &steeringParticle->direction;
            basisPoint.x = 0;
            basisPoint.y = 0;
            basisPoint.z = g_particleAttractionDirectionZ;
            Graphu64_TransformPoint(&steeringMatrix, &basisPoint, steeredDirection);
            Graphu64_ScaleVector(&steeringParticle->inst.velocity, steeredDirection, initialSpeed);
            goto block_21;
        }
block_21:
        motion = (SteeringSettings *)Effect_PackRef(g_world.batchSlotPool.resource, ((EffectEntry *)steeringParticle->desc)->physicsRef);
        scale = Menu_ExpandFloatHighWord((s32)motion->acceleration);
        if (scale != 0.0f) {
            accelerationDirection = steeringParticle->direction;
            makeImpulse(&accelerationDirection,scale,&impulseVector);
            addImpulse(&steeringParticle->inst.velocity,&impulseVector);
            acceleratedVelocity=&steeringParticle->inst.velocity;
            acceleratedVelocityX = steeringParticle->inst.velocity.x;
            acceleratedVelocityY = steeringParticle->inst.velocity.y;
            acceleratedVelocityZ = steeringParticle->inst.velocity.z;
            acceleratedSpeed = sqrtf((acceleratedVelocityX * acceleratedVelocityX) + (acceleratedVelocityY * acceleratedVelocityY) + (acceleratedVelocityZ * acceleratedVelocityZ));
            speedLimit = Menu_ExpandFloatHighWord((s32)motion->speed);
            if (scale > 0.0f) {if (!(speedLimit < acceleratedSpeed)) goto after_clamp;} else {if (!(acceleratedSpeed < speedLimit)) goto after_clamp;}
            Graphu64_ScaleVector(acceleratedVelocity, &accelerationDirection, speedLimit);
            after_clamp:;
        }
        Particle_UpdateSineMotion(steeringParticle, 1.0f);
    }
}

extern void Player_TransformPointByViewOrOwnerMatrix(void *, CVector3 *);
extern void Particle_DispatchActorContactEvents(void *);
extern void Particle_Release(void *, void *);
/* Steers a homing particle (sound 0x8AC) at its target, or straight ahead when it has none: keeps its loop
 * sound alive, drops the target after g_homingParticleSteeringStartTime seconds, ends the particle when it gets close enough,
 * otherwise turns the direction toward the target by a blend rate chosen from the turn angle and age,
 * resets the velocity along the new direction and applies the descriptor's acceleration (clamped to its
 * top speed). */
void Particle_SteerHoming(void *particle) {
    Shared_Particle *homing = particle;
    CVector3 v18;
    CVector3 v28;
    CVector3 v38;
    CQuatern v48;
    CVector3 v58;
    CVector3 v68;
    CQuatern q78;
    CQuatern q88;
    CQuatern q98;
    Matrix mA8;
    CVector3 vE8;
    CVector3 vF8;
    CVector3 *direction;
    void *owner;
    f32 speed;
    f32 distance;
    f32 angle;
    f32 rate;
    f32 accel;
    f32 limit;
    f32 speed2;
    s32 id;
    CVector3 *velocity;
    SteeringSound *sound;
    SteeringSettings *motion;
    q78 = Graphu64_BuildDirectionQuaternion(&homing->direction);
    speed = sqrtf(homing->inst.velocity.x * homing->inst.velocity.x + homing->inst.velocity.y * homing->inst.velocity.y +
                             homing->inst.velocity.z * homing->inst.velocity.z);
    owner = ((LevelActor *)(homing->owner))->behavior.animation;
    id = 2220;
    sound = ((SteeringSound *)(homing->sound));
    if (sound != 0) {
        if ((sound->id != id) || (sound->handle == -1)) {
            Particle_StopSound(homing);
            goto create_sound;
        }
    } else {
create_sound:
        ((homing->sound) = ((void *)(uintptr_t)G_SoundAt(2220, homing->inst.pos, -1)));
    }
    if (homing->target != 0) {
        if (homing->time >= g_homingParticleSteeringStartTime) {
            homing->target = NULL;
        }
    }
    if (homing->target == 0) {
        v58.x = 0;
        v58.y = 0;
        v58.z = g_homingParticleForwardZ;
        Player_TransformPointByViewOrOwnerMatrix(owner, &v58);
        Graphu64_SubtractVectors(&v68, &v58, &homing->inst.pos);
        distance = sqrtf(v68.x * v68.x + v68.y * v68.y + v68.z * v68.z);
        if (distance < g_homingParticleNearTargetDistance && homing->time > g_homingParticleNearTargetDelay) {
            Particle_DispatchActorContactEvents(homing);
            Particle_Release(&g_world.batchSlotPool, homing);
            Particle_StopSound(homing);
            return;
        }
    } else {
        v18 = ((LevelActor *)(homing->target))->position0;
        v18.y += Gobjinst_GetActorHeight(homing->target) * g_homingParticleTargetHeightScale;
        Graphu64_SubtractVectors(&v68, &v18, &homing->inst.pos);
    }
    v28 = v68;
    Graphu64_NormalizeVec3(&v28);
    q88 = Graphu64_BuildDirectionQuaternion(&v28);
    Graphu64_NormalizeQuaternion(&q88);
    Graphu64_NormalizeQuaternion(&q78);
    Graphu64_NormalizeVec3(&v28);
    v38 = homing->direction;
    Graphu64_NormalizeVec3(&v38);
    angle = Graphu64_ArcCos(v28.x * v38.x + v28.y * v38.y + v28.z * v38.z);
    rate = 0.0f;
    if (!(homing->time < g_homingParticleTrackingDelay)) {
        rate = g_homingParticleAcquiredTurnRate;
        if ((angle < g_homingParticleSteeringAngleThreshold && g_homingParticleAcquisitionDelay < homing->time) || homing->target != 0) {
            rate = g_homingParticleDefaultTurnRate;
        }
    }
    Graphu64_InterpolateQuaternionWithLinearFallback(&q98, rate, &q78, &q88);
    MatrixFromQuaternion(&q98, mA8.m);
    direction = &homing->direction;
    v48.x = 0;
    v48.y = 0;
    v48.z = g_homingParticleSteeringBasisZ;
    Graphu64_TransformPoint(&mA8, &v48, direction);
    velocity = &homing->inst.velocity;
    Graphu64_ScaleVector(velocity, direction, speed);
    if (homing->time >= g_homingParticleMotionStartTime) {
        homing->mode1 = 0;
        homing->mode2 = 0;
    }
    motion = (SteeringSettings *)Effect_PackRef(g_world.batchSlotPool.resource, ((EffectEntry *)homing->desc)->physicsRef);
    accel = Menu_ExpandFloatHighWord((s32)motion->acceleration);
    if (accel != 0.0f) {
        vF8 = homing->direction;
        makeImpulse(&vF8, accel, &vE8);
        addImpulse(velocity, &vE8);
        speed2 = sqrtf(homing->inst.velocity.x * homing->inst.velocity.x + homing->inst.velocity.y * homing->inst.velocity.y +
                                  homing->inst.velocity.z * homing->inst.velocity.z);
        limit = Menu_ExpandFloatHighWord((s32)motion->speed);
        if (accel > 0.0f) {
            if (!(limit < speed2)) goto after_clamp;
        } else {
            if (!(speed2 < limit)) goto after_clamp;
        }
        Graphu64_ScaleVector(velocity, &vF8, limit);
    after_clamp:;
    }
    Particle_UpdateSineMotion(homing, 1.0f);
}

/* Steers a homing particle toward goal: snaps onto it within 51.2 units, otherwise turns its heading
   toward it (harder as it closes in), keeps its speed along the new heading and applies its acceleration
   up to the speed limit before moving it. */
void Particle_SteerToward(Shared_Particle *particle, CVector3 *goal) {
    CVector3 offset;
    CVector3 forward;
    CQuatern current;
    CQuatern wanted;
    CQuatern turned;
    f32 rotation[16];
    CVector3 impulse;
    CVector3 heading;
    f32 distance;
    f32 speed;
    f32 blend;
    f32 acceleration;
    f32 newSpeed;
    f32 limit;
    CVector3 *vel;
    AccelSteeringParams *params;

    Graphu64_SubtractVectors(&offset, goal, &particle->inst.pos);
    distance = sqrtf((offset.x * offset.x) + (offset.y * offset.y) + (offset.z * offset.z));
    if (distance <= 51.199997f) {
        particle->inst.pos = *goal;
        return;
    }
    Graphu64_NormalizeVec3(&offset.x);
    wanted = Graphu64_BuildDirectionQuaternion(&offset.x);
    current = Graphu64_BuildDirectionQuaternion(&particle->direction.x);
    speed = sqrtf((particle->inst.velocity.x * particle->inst.velocity.x) + (particle->inst.velocity.y * particle->inst.velocity.y) + (particle->inst.velocity.z * particle->inst.velocity.z));
    if (distance < 1024.0f) {
        blend = distance - 204.79999f;
        if (blend < 0.0f) {
            blend = 0.0f;
        } else {
            blend = blend * 0.0012207031f;
        }
        blend = 0.9f - (blend * 0.85999995f);
    } else {
        blend = 0.04f;
    }
    Graphu64_InterpolateQuaternionWithLinearFallback(&turned, blend, &current, &wanted);
    MatrixFromQuaternion(&turned.x, rotation);
    forward.x = 0.0f;
    forward.y = 0.0f;
    forward.z = 1.0f;
    Graphu64_TransformPoint(rotation, &forward, &particle->direction);
    Graphu64_ScaleVector(&particle->inst.velocity, &particle->direction, speed);
    params = (AccelSteeringParams *)Effect_PackRef(g_world.batchSlotPool.resource, ((EffectEntry *)particle->desc)->physicsRef);
    acceleration = Menu_ExpandFloatHighWord(params->accel);
    vel = &particle->inst.velocity;
    if (acceleration != 0.0f) {
        heading = particle->direction;
        makeImpulse(&heading, acceleration, &impulse);
        addImpulse(vel, &impulse);
        newSpeed = sqrtf((particle->inst.velocity.x * particle->inst.velocity.x) + (particle->inst.velocity.y * particle->inst.velocity.y) + (particle->inst.velocity.z * particle->inst.velocity.z));
        limit = Menu_ExpandFloatHighWord(params->limit);
        if (acceleration > 0.0f) {
            if (!(limit < newSpeed)) goto skip;
        } else if (!(newSpeed < limit)) goto skip;
        Graphu64_ScaleVector(vel, &heading, limit);
    skip:;
    }
    Particle_UpdateSineMotion(particle, 1.0f);
}

/* 8027A0F4_2.CPP */
/* Reports an actor to the active collision state g_currentActorInstance when that state is of kind 1: an actor whose owner is a kind 1 object flagged 0x300000 is reported with bit 8, 4 or 0x10 for each of three type groups its type belongs to, and otherwise an actor whose descriptor is of kind 1 or 4 is reported with bit 0x80, 0x40 or 0x100 for the same groups, each through Link_DispatchActorLinks. */


extern void Link_DispatchActorLinks(LevelActor *state, s32 bits, Shared_Particle *actor);

static inline s32 is_group_a(Shared_Particle *actor) {
    switch (actor->inst.type) {
        case 2:
        case 86:
        case 273:
        case 294:
            return 1;
    }
    return 0;
}

static inline s32 is_group_b(Shared_Particle *actor) {
    switch (actor->inst.type) {
        case 5:
        case 6:
        case 7:
        case 9:
        case 17:
        case 19:
        case 26:
        case 257:
        case 272:
            return 1;
    }
    return 0;
}

static inline s32 is_group_c(Shared_Particle *actor) {
    switch (actor->inst.type) {
        case 8:
        case 13:
        case 18:
            return 1;
    }
    return 0;
}

void Particle_UpdateTargetedAcceleration(Shared_Particle *particle) {
    CVector3 delta, direction;
    CVector3 *velocity;
    f32 accel, length, limit;
    AccelSteeringParams *params;

    if (((uintptr_t)(particle->target))!= 0 && particle->time > 1.0f) {
        Particle_SteerToward(particle, &((LevelActor *)(particle->target))->position0);
        return;
    }
    params = (AccelSteeringParams *)Effect_PackRef(g_world.batchSlotPool.resource, ((EffectEntry *)particle->desc)->physicsRef);
    accel = Menu_ExpandFloatHighWord(params->accel);
    if (accel != 0.0f) {
        do {
            direction = particle->direction;
            Graphu64_ScaleVector(&delta, &direction, accel);
            velocity = &particle->inst.velocity;
            Graphu64_AddVec3(velocity, velocity, &delta);
        } while (0);
        length = sqrtf(particle->inst.velocity.x * particle->inst.velocity.x + particle->inst.velocity.y * particle->inst.velocity.y + particle->inst.velocity.z * particle->inst.velocity.z);
        limit = Menu_ExpandFloatHighWord(params->limit);
        if (accel > 0.0f) {
            if (!(limit < length)) goto done;
        } else {
            if (!(length < limit)) goto done;
        }
        Graphu64_ScaleVector(velocity, &direction, limit);
done:;
    }
    Particle_UpdateSineMotion(particle, 1.0f);
}

void Particle_UpdateTypedMotion(Shared_Particle *particle)
{
  CVector3 offsetToTarget;
  CVector3 targetPosition;
  CVector3 currentDirection;
  CVector3 directionToTarget;
  CVector3 basisPoint;
  CQuatern currentDirectionQuaternion;
  CQuatern wantedDirectionQuaternion;
  CQuatern steeredDirectionQuaternion;
  Matrix steeringMatrix;
  CVector3 motionVectorStorage;

  CVector3 directionCopy;
  CVector3 *nearby_position;
  CVector3 *steeringDirection;
  f32 unusedFloat;
  f32 acceleratedVelocityY;
  CVector3 *transformedDirection;
  f32 acceleratedSpeedLimit;
  f32 attractionTargetHeight;
  f32 targetMotionSpeed;
  f32 specialVelocityY;
  f32 specialSpeedLimit;
  f32 targetBaseOffset;
  f32 steeringVelocityY;
  f32 steeringAngle;
  f32 ballisticMotionSpeed;
  f32 specialVelocityZ;
  f32 steeringVelocityZ;
  f32 acceleratedVelocityZ;
  f32 specialVelocityX;
  f32 unusedFloat1;
  f32 steeringVelocityX;
  f32 steeringAngleLimit;
  f32 acceleratedVelocityX;
  f32 neighborInfluence;
  f32 nearby_height;
  f32 nearby_scale;
  f32 nearby_random_max;
  f32 tracking_min;
  f32 tracking_max;
  f32 specialSpeed;
  f32 steeringSpeed;
  f32 acceleratedSpeed;
  f32 steeringBlend;
  s32 particleType;
  void *particleDescriptor;
  LevelActor *attractionTarget;
  void *motionVector;
  LevelActor *targetValue;
  void *unusedPointer2;
  void *velocity;
  void *nearbyActorCursor;
  SharedPlayer *nearbyActor;
  particleType = particle->inst.type;
  if (particleType == 295)
  {
    goto block_26;
  }
  if (particleType < 296)
  {
    if (particleType == 46)
    {
      goto block_46;
    }
    if (particleType < 47)
    {
      if (particleType == 11)
      {
        goto block_24;
      }
      if (particleType == 14)
      {
        goto block_26;
      }
      goto block_common;
    }
    if (particleType >= 97)
    {
      goto block_common;
    }
    if (particleType >= 95)
    {
      goto block_26;
    }
    goto block_common;
  }
  if (particleType == 1044)
  {
    goto block_540;
  }
  if (particleType < 1045)
  {
    if (particleType == 297)
    {
      goto block_24;
    }
    if (particleType == 1004)
    {
      goto block_26;
    }
    goto block_common;
  }
  if (particleType == 1069)
  {
    goto block_540;
  }
  if (particleType == 1204)
  {
    goto block_26;
  }
  goto block_common;
  block_46:
  nearbyActorCursor = ((void *)(g_transientPlayerList));
#line 520

  if (nearbyActorCursor != ((void *) 0))
  {
    nearby_position = &targetPosition;
    velocity = (void *) (&particle->inst.velocity.x);
    do {
      nearby_scale = g_particleNeighborScale;
      nearby_random_max = g_particleNeighborRandomMaximum;
    } while (0);
    nearbyActor = nearbyActorCursor;
    do
    {
      nearby_height = nearbyActor->actor.eyeHeight;
      targetPosition = nearbyActor->actor.position0;
      targetPosition.y += nearby_height;
      targetPosition.y += Gobjinst_GetActorHeight(nearbyActorCursor) * nearby_scale;
      Graphu64_SubtractVectors(&offsetToTarget, nearby_position, &particle->inst.pos);
      neighborInfluence = sqrtf(((offsetToTarget.x * offsetToTarget.x) + (offsetToTarget.y * offsetToTarget.y)) + (offsetToTarget.z * offsetToTarget.z));
      if (neighborInfluence < g_particleNeighborInfluenceThreshold)
      {
        neighborInfluence = g_particleNeighborInfluenceBase - (neighborInfluence * g_particleNeighborInfluenceScale);
        offsetToTarget.x *= neighborInfluence * Graphu64_RandomBetween(nearby_scale, nearby_random_max);
        offsetToTarget.y *= neighborInfluence * Graphu64_RandomBetween(nearby_scale, nearby_random_max);
        offsetToTarget.z *= neighborInfluence * Graphu64_RandomBetween(nearby_scale, nearby_random_max);
        Graphu64_SubtractVectors(velocity, velocity, &offsetToTarget);
      }
      nearbyActorCursor = ((void *)(nearbyActor->next));
#line 547
      nearbyActor = nearbyActorCursor;
    }
    while (nearbyActorCursor != ((void *) 0));
  }
  attractionTarget = ((LevelActor *)(particle->target));
#line 552
  attractionTargetHeight = InstHdr_GetActorBaseOffset(attractionTarget);
  targetPosition = attractionTarget->position0;
  targetPosition.y += attractionTargetHeight;
  Graphu64_SubtractVectors(&offsetToTarget, &targetPosition, &particle->inst.pos);
  tracking_min = g_particleTrackingMinimum;
  tracking_max = g_particleTrackingMaximum;
  offsetToTarget.x *= Graphu64_RandomBetween(tracking_min, tracking_max);
  offsetToTarget.y *= Graphu64_RandomBetween(tracking_min, tracking_max);
  offsetToTarget.z *= Graphu64_RandomBetween(tracking_min, tracking_max);
  motionVector = (void *) (&particle->inst.velocity.x);
  Graphu64_AddVec3(motionVector, motionVector, &offsetToTarget);
  Graphu64_ClampMotionLength(motionVector, Menu_ExpandFloatHighWord((s32) ((BallisticParams *)(Effect_PackRef(g_world.batchSlotPool.resource, ((EffectEntry *)particle->desc)->physicsRef)))->speedLimitHi));
  return;
  block_24:
  Particle_SteerSoundTrackingParticle(particle);

  return;
  block_540:
  Particle_SteerHoming(particle);

  return;
  block_26:
  Playerai_ApplyPlayerForces(&g_gameSession.menu[0], particle);

  targetMotionSpeed = Menu_ExpandFloatHighWord((s32) ((BallisticParams *)(Effect_PackRef(g_world.batchSlotPool.resource, ((EffectEntry *)particle->desc)->physicsRef)))->motionSpeedHi);
  if (targetMotionSpeed != 0.0f)
  {
    motionVector = &motionVectorStorage;
    directionCopy = particle->direction;
    Graphu64_ScaleVector(motionVector, &directionCopy, targetMotionSpeed);
    motionVector = (void *) (&particle->inst.velocity.x);
    Graphu64_AddVec3(motionVector, motionVector, &motionVectorStorage);
    specialVelocityX = particle->inst.velocity.x;
    specialVelocityY = particle->inst.velocity.y;
    specialVelocityZ = particle->inst.velocity.z;
    specialSpeed = sqrtf(((specialVelocityX * specialVelocityX) + (specialVelocityY * specialVelocityY)) + (specialVelocityZ * specialVelocityZ));
    specialSpeedLimit = Menu_ExpandFloatHighWord((s32) ((BallisticParams *)(Effect_PackRef(g_world.batchSlotPool.resource, ((EffectEntry *)particle->desc)->physicsRef)))->speedLimitHi);
    if (targetMotionSpeed > 0.0f)
    {
      if (!(specialSpeedLimit < specialSpeed))
      {
        goto after_special_clamp;
      }
    }
    else
      if (!(specialSpeed < specialSpeedLimit))
    {
      goto after_special_clamp;
    }
    Graphu64_ScaleVector(motionVector, &directionCopy, specialSpeedLimit);
    after_special_clamp:
    ;

    ;
  }
  Particle_UpdateSineMotion(particle, 1.0f);
  return;
  block_common:
  targetValue = ((LevelActor *)(particle->target));

  particleDescriptor = ((void *)(particle->desc));
  if (((targetValue != ((void *) 0)) && (((EffectEntry *)(particle->desc))->flags & 0x40000)) && (((EffectEntry *)(particle->desc))->steeringAngleLimit != 0))
  {
    targetBaseOffset = InstHdr_GetActorBaseOffset(targetValue);
    targetPosition = targetValue->position0;
    targetPosition.y += targetBaseOffset;
    targetPosition.y += Gobjinst_GetActorHeight(targetValue) * g_particleTrackingTargetHeightScale;
    Graphu64_SubtractVectors(&directionToTarget, &targetPosition, &particle->inst.pos);
    Graphu64_NormalizeVec3(&directionToTarget);
    wantedDirectionQuaternion = Graphu64_BuildDirectionQuaternion(&directionToTarget);
    steeringDirection = &particle->direction;
    currentDirectionQuaternion = Graphu64_BuildDirectionQuaternion(steeringDirection);
    currentDirection = particle->direction;
    Graphu64_NormalizeVec3(&currentDirection);
    steeringVelocityX = particle->inst.velocity.x;
    steeringVelocityY = particle->inst.velocity.y;
    steeringVelocityZ = particle->inst.velocity.z;
    steeringSpeed = sqrtf(((steeringVelocityX * steeringVelocityX) + (steeringVelocityY * steeringVelocityY)) + (steeringVelocityZ * steeringVelocityZ));
    steeringAngle = Graphu64_ArcCos(((currentDirection.x * directionToTarget.x) + (currentDirection.y * directionToTarget.y)) + (currentDirection.z * directionToTarget.z));
    steeringAngleLimit = ((f32) ((EffectEntry *)(particle->desc))->steeringAngleLimit) * g_particleBallisticParameterScale;
    steeringBlend = g_particleBallisticDefaultValue;
    if (steeringAngleLimit < steeringAngle)
    {
      steeringBlend = steeringAngleLimit / steeringAngle;
    }
    Graphu64_InterpolateQuaternionWithLinearFallback(&steeredDirectionQuaternion, steeringBlend, &currentDirectionQuaternion, &wantedDirectionQuaternion);
    MatrixFromQuaternion(&steeredDirectionQuaternion, &steeringMatrix);
    basisPoint.x = 0;
    basisPoint.y = 0;
    basisPoint.z = g_particleBallisticBasisZ;
    transformedDirection = steeringDirection;
    Graphu64_TransformPoint(&steeringMatrix, &basisPoint, transformedDirection);
    Graphu64_ScaleVector(&particle->inst.velocity.x, transformedDirection, steeringSpeed);
  }
  if (!(particle->flags & 0x70000))
  {
    ballisticMotionSpeed = Menu_ExpandFloatHighWord((s32) ((BallisticParams *)(Effect_PackRef(g_world.batchSlotPool.resource, ((EffectEntry *)particle->desc)->physicsRef)))->motionSpeedHi);
    if (ballisticMotionSpeed != 0.0f)
    {
      motionVector = &motionVectorStorage;
    directionCopy = particle->direction;
      Graphu64_ScaleVector(motionVector, &directionCopy, ballisticMotionSpeed);
      motionVector = (void *) (&particle->inst.velocity.x);
      Graphu64_AddVec3(motionVector, motionVector, &motionVectorStorage);
      acceleratedVelocityX = particle->inst.velocity.x;
      acceleratedVelocityY = particle->inst.velocity.y;
      acceleratedVelocityZ = particle->inst.velocity.z;
      acceleratedSpeed = sqrtf(((acceleratedVelocityX * acceleratedVelocityX) + (acceleratedVelocityY * acceleratedVelocityY)) + (acceleratedVelocityZ * acceleratedVelocityZ));
      acceleratedSpeedLimit = Menu_ExpandFloatHighWord((s32) ((BallisticParams *)(Effect_PackRef(g_world.batchSlotPool.resource, ((EffectEntry *)particle->desc)->physicsRef)))->speedLimitHi);
      if (ballisticMotionSpeed > 0.0f)
      {
        if (!(acceleratedSpeedLimit < acceleratedSpeed))
        {
          goto after_normal_clamp;
        }
      }
      else
        if (!(acceleratedSpeed < acceleratedSpeedLimit))
      {
        goto after_normal_clamp;
      }
      Graphu64_ScaleVector(motionVector, &directionCopy, acceleratedSpeedLimit);
      after_normal_clamp:
      ;

      ;
    }
  }
  if (!(particle->flags & 0x30000))
  {
    Particle_UpdateSineMotion(particle, 1.0f);
  }
}

void Particle_DispatchOwnerContactLinks(Shared_Particle *actor) {
    LevelActor *owner;

    if (((LevelActor *)(g_currentActorInstance.actor)) == 0 || ((LevelActor *)(g_currentActorInstance.actor))->kind != 1) {
        return;
    }
    owner = ((LevelActor *)(actor->owner));
    if (owner != 0 && owner->kind == 1 && (owner->flags & 0x300000)) {
        if (is_group_a(actor)) {
            Link_DispatchActorLinks(((LevelActor *)(g_currentActorInstance.actor)), 8, actor);
        }
        if (is_group_b(actor)) {
            Link_DispatchActorLinks(((LevelActor *)(g_currentActorInstance.actor)), 4, actor);
        }
        if (is_group_c(actor)) {
            Link_DispatchActorLinks(((LevelActor *)(g_currentActorInstance.actor)), 16, actor);
        }
    } else if (actor->inst.definition != NULL && (((struct MemoryUsageStats *)(actor->inst.definition))->value == 1 || ((struct MemoryUsageStats *)(actor->inst.definition))->value == 4)) {
#line 724
        if (is_group_a(actor)) {
            Link_DispatchActorLinks(((LevelActor *)(g_currentActorInstance.actor)), 128, actor);
        }
        if (is_group_b(actor)) {
            Link_DispatchActorLinks(((LevelActor *)(g_currentActorInstance.actor)), 64, actor);
        }
        if (is_group_c(actor)) {
            Link_DispatchActorLinks(((LevelActor *)(g_currentActorInstance.actor)), 0x100, actor);
        }
    }
}
