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
#include "COMMON/FIXED_STEP.H"

/* 8027A0F4.CPP */
static inline void makeImpulse(CVector3 *input,f32 scale,CVector3 *out){Graphu64_ScaleVector(out,input,scale);}
static inline void addImpulse(CVector3 *v,CVector3 *impulse){Graphu64_AddVec3(v,v,impulse);}
static inline f32 length_of(const CVector3 *v){return sqrtf((v->x * v->x) + (v->y * v->y) + (v->z * v->z));}

/* Adds the acceleration of the effect along the direction of a particle and holds the speed to the limit of the effect.
 * One that speeds up is held from above and one that brakes is held from below. */
static void accelerate(Shared_Particle *particle, f32 frameStep) {
    const SteeringSettings *motion = Effect_PackRef(g_world.batchSlotPool.resource, ((EffectEntry *)particle->desc)->physicsRef);
    const f32 acceleration = Menu_ExpandFloatHighWord((s32)motion->acceleration) * Game_StepScale(frameStep);
    CVector3 *velocity = &particle->inst.velocity;
    CVector3 direction;
    CVector3 impulse;

    if (acceleration == 0.0f) {
        return;
    }
    direction = particle->direction;
    makeImpulse(&direction, acceleration, &impulse);
    addImpulse(velocity, &impulse);
    const f32 speed = length_of(velocity);
    const f32 limit = Menu_ExpandFloatHighWord((s32)motion->speed);
    bool past = speed < limit;
    if (acceleration > 0.0f) {
        past = limit < speed;
    }
    if (past) {
        Graphu64_ScaleVector(velocity, &direction, limit);
    }
}

void Particle_SteerSoundTrackingParticle(void *particle, f32 frameStep) {
    Shared_Particle *steeringParticle = particle;
    CVector3 targetPosition;
    CVector3 offsetToTarget;
    CVector3 basisPoint;
    CQuatern currentDirectionQuaternion;
    CQuatern wantedDirectionQuaternion;
    CQuatern steeredDirectionQuaternion;
    Matrix steeringMatrix;
    CVector3 *direction;
    f32 initialSpeed;
    f32 attractionDistanceOffset;
    f32 amount;
    LevelActor *target;

    if ((u32)steeringParticle->flags & 0x10000U) {
        Particle_StopSound(steeringParticle);
    } else {
        /* No edition's sound bank holds id 1840, so the cartridge asks for this loop and plays nothing. */
        Particle_PlayAttachedSound(steeringParticle, 1840);
        target = ((LevelActor *)(steeringParticle->target));
        if ((target != 0) && (steeringParticle->time > g_particleAttractionDelay)) {
            direction = &steeringParticle->direction;
            currentDirectionQuaternion = Graphu64_BuildDirectionQuaternion(&direction->x);
            initialSpeed = length_of(&steeringParticle->inst.velocity);

            targetPosition = target->behavior.attachmentPosition;
            Graphu64_SubtractVectors(&offsetToTarget, &targetPosition, &steeringParticle->inst.pos);
            amount = sqrtf((offsetToTarget.x * offsetToTarget.x) + (offsetToTarget.y * offsetToTarget.y) + (offsetToTarget.z * offsetToTarget.z));
            if (amount < g_particleAttractionMinimumDistance) {
                steeredDirectionQuaternion = Graphu64_BuildDirectionQuaternion(&offsetToTarget.x);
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
            wantedDirectionQuaternion = Graphu64_BuildDirectionQuaternion(&offsetToTarget.x);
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
            Graphu64_InterpolateQuaternionWithLinearFallback(&steeredDirectionQuaternion, Game_StepBlend(amount, frameStep), &currentDirectionQuaternion, &wantedDirectionQuaternion);
            MatrixFromQuaternion(&steeredDirectionQuaternion.x, steeringMatrix.m);
            basisPoint.x = 0;
            basisPoint.y = 0;
            basisPoint.z = g_particleAttractionDirectionZ;
            Graphu64_TransformPoint(&steeringMatrix, &basisPoint, direction);
            Graphu64_ScaleVector(&steeringParticle->inst.velocity, direction, initialSpeed);
        }
        accelerate(steeringParticle, frameStep);
        Particle_UpdateSineMotion(steeringParticle, 1.0f, frameStep);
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
void Particle_SteerHoming(void *particle, f32 frameStep) {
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
    CVector3 *direction;
    void *owner;
    f32 speed;
    f32 distance;
    f32 angle;
    f32 rate;
    CVector3 *velocity;
    q78 = Graphu64_BuildDirectionQuaternion(&homing->direction.x);
    speed = sqrtf(homing->inst.velocity.x * homing->inst.velocity.x + homing->inst.velocity.y * homing->inst.velocity.y +
                             homing->inst.velocity.z * homing->inst.velocity.z);
    owner = ((LevelActor *)(homing->owner))->behavior.animation;
    Particle_PlayAttachedSound(homing, 2220);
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
    Graphu64_NormalizeVec3(&v28.x);
    q88 = Graphu64_BuildDirectionQuaternion(&v28.x);
    Graphu64_NormalizeQuaternion(&q88.x);
    Graphu64_NormalizeQuaternion(&q78.x);
    Graphu64_NormalizeVec3(&v28.x);
    v38 = homing->direction;
    Graphu64_NormalizeVec3(&v38.x);
    angle = Graphu64_ArcCos(v28.x * v38.x + v28.y * v38.y + v28.z * v38.z);
    rate = 0.0f;
    if (!(homing->time < g_homingParticleTrackingDelay)) {
        rate = g_homingParticleAcquiredTurnRate;
        const bool acquired = angle < g_homingParticleSteeringAngleThreshold && g_homingParticleAcquisitionDelay < homing->time;
        if (acquired || homing->target != 0) {
            rate = g_homingParticleDefaultTurnRate;
        }
    }
    Graphu64_InterpolateQuaternionWithLinearFallback(&q98, Game_StepBlend(rate, frameStep), &q78, &q88);
    MatrixFromQuaternion(&q98.x, mA8.m);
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
    accelerate(homing, frameStep);
    Particle_UpdateSineMotion(homing, 1.0f, frameStep);
}

/* Steers a homing particle toward goal: snaps onto it within 51.2 units, otherwise turns its heading
   toward it (harder as it closes in), keeps its speed along the new heading and applies its acceleration
   up to the speed limit before moving it. */
void Particle_SteerToward(Shared_Particle *particle, CVector3 *goal, f32 frameStep) {
    CVector3 offset;
    CVector3 forward;
    CQuatern current;
    CQuatern wanted;
    CQuatern turned;
    f32 rotation[16];
    f32 distance;
    f32 speed;
    f32 blend;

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
    Graphu64_InterpolateQuaternionWithLinearFallback(&turned, Game_StepBlend(blend, frameStep), &current, &wanted);
    MatrixFromQuaternion(&turned.x, rotation);
    forward.x = 0.0f;
    forward.y = 0.0f;
    forward.z = 1.0f;
    Graphu64_TransformPoint(rotation, &forward, &particle->direction);
    Graphu64_ScaleVector(&particle->inst.velocity, &particle->direction, speed);
    accelerate(particle, frameStep);
    Particle_UpdateSineMotion(particle, 1.0f, frameStep);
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
    default:
        break;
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
    default:
        break;
    }
    return 0;
}

static inline s32 is_group_c(Shared_Particle *actor) {
    switch (actor->inst.type) {
        case 8:
        case 13:
        case 18:
            return 1;
    default:
        break;
    }
    return 0;
}

void Particle_UpdateTargetedAcceleration(Shared_Particle *particle, f32 frameStep) {
    if (((uintptr_t)(particle->target))!= 0 && particle->time > 1.0f) {
        Particle_SteerToward(particle, &((LevelActor *)(particle->target))->position0, frameStep);
        return;
    }
    accelerate(particle, frameStep);
    Particle_UpdateSineMotion(particle, 1.0f, frameStep);
}

/* Pushes a swarm particle away from the players near it, harder the nearer they are, by a random share on each axis. */
static void avoid_players(Shared_Particle *particle, f32 frameStep) {
    const f32 scale = g_particleNeighborScale;
    const f32 randomMaximum = g_particleNeighborRandomMaximum;
    CVector3 targetPosition;
    CVector3 offset;
    f32 influence;

    for (SharedPlayer *player = (SharedPlayer *)g_transientPlayerList; player != NULL; player = (SharedPlayer *)player->next) {
        const f32 eyeHeight = player->actor.eyeHeight;
        targetPosition = player->actor.position0;
        targetPosition.y += eyeHeight;
        targetPosition.y += Gobjinst_GetActorHeight(player) * scale;
        Graphu64_SubtractVectors(&offset, &targetPosition, &particle->inst.pos);
        influence = length_of(&offset);
        if (influence < g_particleNeighborInfluenceThreshold) {
            influence = g_particleNeighborInfluenceBase - (influence * g_particleNeighborInfluenceScale);
            offset.x *= influence * Graphu64_RandomBetween(scale, randomMaximum);
            offset.y *= influence * Graphu64_RandomBetween(scale, randomMaximum);
            offset.z *= influence * Graphu64_RandomBetween(scale, randomMaximum);
            Graphu64_ScaleVector(&offset, &offset, Game_StepScale(frameStep));
            Graphu64_SubtractVectors(&particle->inst.velocity, &particle->inst.velocity, &offset);
        }
    }
}

/* Moves a swarm particle: away from the players, toward its target and no faster than its effect allows. */
static void update_swarm(Shared_Particle *particle, f32 frameStep) {
    LevelActor *target;
    CVector3 targetPosition;
    CVector3 offset;

    avoid_players(particle, frameStep);
    target = (LevelActor *)particle->target;
    if (target != NULL) {
        const f32 targetHeight = InstHdr_GetActorBaseOffset(target);
        const f32 minimum = g_particleTrackingMinimum;
        const f32 maximum = g_particleTrackingMaximum;
        targetPosition = target->position0;
        targetPosition.y += targetHeight;
        Graphu64_SubtractVectors(&offset, &targetPosition, &particle->inst.pos);
        offset.x *= Graphu64_RandomBetween(minimum, maximum);
        offset.y *= Graphu64_RandomBetween(minimum, maximum);
        offset.z *= Graphu64_RandomBetween(minimum, maximum);
        Graphu64_ScaleVector(&offset, &offset, Game_StepScale(frameStep));
        Graphu64_AddVec3(&particle->inst.velocity, &particle->inst.velocity, &offset);
    }
    Graphu64_ClampMotionLength(&particle->inst.velocity, Menu_ExpandFloatHighWord((s32) ((BallisticParams *)(Effect_PackRef(g_world.batchSlotPool.resource, ((EffectEntry *)particle->desc)->physicsRef)))->speedLimitHi));
}

/* Turns a particle toward its target by no more than the angle its effect allows in one step. It keeps its speed. */
static void turn_to_target(Shared_Particle *particle, LevelActor *target, f32 frameStep) {
    CVector3 targetPosition;
    CVector3 currentDirection;
    CVector3 directionToTarget;
    CVector3 basisPoint;
    CQuatern currentDirectionQuaternion;
    CQuatern wantedDirectionQuaternion;
    CQuatern steeredDirectionQuaternion;
    Matrix steeringMatrix;
    const f32 baseOffset = InstHdr_GetActorBaseOffset(target);
    f32 speed;
    f32 angle;
    f32 angleLimit;
    f32 blend;

    targetPosition = target->position0;
    targetPosition.y += baseOffset;
    targetPosition.y += Gobjinst_GetActorHeight(target) * g_particleTrackingTargetHeightScale;
    Graphu64_SubtractVectors(&directionToTarget, &targetPosition, &particle->inst.pos);
    Graphu64_NormalizeVec3(&directionToTarget.x);
    wantedDirectionQuaternion = Graphu64_BuildDirectionQuaternion(&directionToTarget.x);
    currentDirectionQuaternion = Graphu64_BuildDirectionQuaternion(&particle->direction.x);
    currentDirection = particle->direction;
    Graphu64_NormalizeVec3(&currentDirection.x);
    speed = length_of(&particle->inst.velocity);
    angle = Graphu64_ArcCos(((currentDirection.x * directionToTarget.x) + (currentDirection.y * directionToTarget.y)) + (currentDirection.z * directionToTarget.z));
    angleLimit = ((f32) ((EffectEntry *)(particle->desc))->steeringAngleLimit) * g_particleBallisticParameterScale * Game_StepScale(frameStep);
    blend = g_particleBallisticDefaultValue;
    if (angleLimit < angle) {
        blend = angleLimit / angle;
    }
    Graphu64_InterpolateQuaternionWithLinearFallback(&steeredDirectionQuaternion, blend, &currentDirectionQuaternion, &wantedDirectionQuaternion);
    MatrixFromQuaternion(&steeredDirectionQuaternion.x, (f32 *)&steeringMatrix);
    basisPoint.x = 0;
    basisPoint.y = 0;
    basisPoint.z = g_particleBallisticBasisZ;
    Graphu64_TransformPoint(&steeringMatrix, &basisPoint, &particle->direction);
    Graphu64_ScaleVector(&particle->inst.velocity, &particle->direction, speed);
}

/* Moves a particle whose type has no motion of its own. One that sticks somewhere neither speeds up nor sways. */
static void update_common_motion(Shared_Particle *particle, f32 frameStep) {
    LevelActor *target = (LevelActor *)particle->target;
    const EffectEntry *desc = (const EffectEntry *)particle->desc;

    if (target != NULL && ((u32)desc->flags & 0x40000U) && desc->steeringAngleLimit != 0) {
        turn_to_target(particle, target, frameStep);
    }
    if (!((u32)particle->flags & 0x70000U)) {
        accelerate(particle, frameStep);
    }
    if (!((u32)particle->flags & 0x30000U)) {
        Particle_UpdateSineMotion(particle, 1.0f, frameStep);
    }
}

void Particle_UpdateTypedMotion(Shared_Particle *particle, f32 frameStep)
{
    switch (particle->inst.type) {
        case 46:
            update_swarm(particle, frameStep);
            break;
        case 11:
        case 297:
            Particle_SteerSoundTrackingParticle(particle, frameStep);
            break;
        case 1044:
        case 1069:
            Particle_SteerHoming(particle, frameStep);
            break;
        case 14:
        case 95:
        case 96:
        case 295:
        case 1004:
        case 1204:
            Playerai_ApplyPlayerForces(&g_gameSession.menu[0], particle, frameStep);
            accelerate(particle, frameStep);
            Particle_UpdateSineMotion(particle, 1.0f, frameStep);
            break;
        default:
            update_common_motion(particle, frameStep);
            break;
    }
}

/* Whether the definition of a particle is of a kind that links the actor it strikes. */
static bool links_by_definition(const Shared_Particle *particle) {
    const struct MemoryUsageStats *definition = (const struct MemoryUsageStats *)(particle->inst.definition);
    if (definition == NULL) {
        return false;
    }
    return definition->value == 1 || definition->value == 4;
}

void Particle_DispatchOwnerContactLinks(Shared_Particle *actor) {
    LevelActor *owner;

    if (((LevelActor *)(g_currentActorInstance.actor)) == 0 || ((LevelActor *)(g_currentActorInstance.actor))->kind != 1) {
        return;
    }
    owner = ((LevelActor *)(actor->owner));
    if (owner != 0 && owner->kind == 1 && ((u32)owner->flags & 0x300000U)) {
        if (is_group_a(actor)) {
            Link_DispatchActorLinks(((LevelActor *)(g_currentActorInstance.actor)), 8, actor);
        }
        if (is_group_b(actor)) {
            Link_DispatchActorLinks(((LevelActor *)(g_currentActorInstance.actor)), 4, actor);
        }
        if (is_group_c(actor)) {
            Link_DispatchActorLinks(((LevelActor *)(g_currentActorInstance.actor)), 16, actor);
        }
    } else if (links_by_definition(actor)) {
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
