#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "PORT/STORAGE_VIEW.H"
#include "input/in_look.h"
#include "TYPES.H"
#include "COMMON/LONE/PARTICLE_COLLISION_PROBE_RESULT.H"
#include "COMMON/VECTOR4F.H"
#include "stddef.h"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"

#include "WEAPONS/AIM_TYPES.H"






extern const f32 g_playerAimSpringAcceleration;
extern const f32 g_playerAimSpringDamping;
extern const f32 g_playerAimProbeDistance;
extern const f32 g_playerAimLockProbeDistance;
extern const f32 g_playerAimLockDelay;
extern const f32 g_playerAimProbeRadius;
extern const f32 g_playerAimTargetSpringScale;
extern const f32 g_playerAimTargetHeightScale;
extern float g_frameElapsedTime;
extern void *g_collisionCurrentActor;
extern unsigned char g_playerCollisionProbe[];
#define g_playerCollisionProbe STORAGE_VIEW(g_playerCollisionProbe, char)
extern void *g_weaponInfoByType[];
extern void CopyMatrix(void *, void *);
void Player_BuildPlayerViewTransform(void *, f32 *);
void Player_GetPlayerViewTranslation(void *, f32 *);
s32 CCollision_SweepPoint(char *, CVector3, CVector3, void *);
void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);
void Graphu64_AddVec3(CVector3 *, CVector3 *, CVector3 *);
void Graphu64_ScaleVector(CVector3 *, CVector3 *, f32);
f32 R_Sqrtf(f32);
void Player_BuildAimMarkerMatrices(struct SharedPlayer *, CVector3 *, CVector3 *);
CQuatern Playerai_ComputeAimRotation(void *, AimActor **, void *);
CQuatern Gobjinst_BuildActorAimQuaternion(char *);
typedef struct TargetLockAttackerView TargetLockAttackerView;
typedef struct TargetLockTargetView TargetLockTargetView;
s32 Playerai_CanLockTarget(TargetLockAttackerView *, TargetLockTargetView *);
f32 Gobjinst_GetActorHeight(void *);
void Playerai_UpdateAimAndLockMarker(AimPlayer *player) {
    AimOutput aimResult;
    CVector3 localForward;
    CVector3 smoothOffset;
    CVector3 desired;
    f32 matrix[16];
    CVector3 current;
    CQuatern aimRotation;
    struct AimIcons { void *name; s16 fields[5], idle, locked; } *weapon;
    AimOutput probeLow;
    CQuatern probeHigh;
    CVector3 direction;
    AimActor *lockedTarget, *probeTarget;
    CVector3 *aimOffsetOutput, *smoothPosition, *outputPosition, *unusedAimOffset, *smoothVelocity, *outputVelocity;
    f32 smoothingFactor, springAcceleration, springDamping, hitDistance, lockElapsed, targetSwitchDelay, initialLockDelay;
    s16 selectedWeapon, unusedWeaponVariant;
    s32 aimIcon;
    s32 unusedWeaponFlags, allowFallbackLock, lockedIcon;
    AimActor *rayHitActor, *target;
    GameplayCamera *view;
    lockedTarget = NULL;
    Shared_ActorView *actor = (Shared_ActorView *)player;
    view = actor->message;
#line 64
    springAcceleration = g_playerAimSpringAcceleration;
    springDamping = g_playerAimSpringDamping;
    if (view) { switch (view->bobSuppressed) { case 1: Player_BuildPlayerViewTransform(player, matrix); Player_GetPlayerViewTranslation(player, &current.x); break; default: CopyMatrix(matrix, view->viewOrient); current = view->position; break; } } else { Player_BuildPlayerViewTransform(player, matrix); Player_GetPlayerViewTranslation(player, &current.x); }
    localForward.x = 0.0f;
    localForward.y = 0;
    localForward.z = g_playerAimProbeDistance;
    Graphu64_TransformPoint(matrix, &localForward, &desired);
    if (CCollision_SweepPoint((char *)player, current, desired, &g_particleCollisionProbeResult) != 0) {
#line 72
        actor->aimPoint = ((AimHit *)(g_collisionCurrentActor))->point;
        actor->aimNormal = ((AimHit *)(g_collisionCurrentActor))->normal;
        actor->aimTarget = ((AimHit *)(g_collisionCurrentActor))->actor;
    } else {
        actor->aimPoint = desired;
        ((actor->aimTarget) = (void *)(0));
#line 78
    }
    localForward.x = 0.0f;
    localForward.y = 0;
    localForward.z = g_playerAimLockProbeDistance;
    Graphu64_TransformPoint(matrix, &localForward, &desired);
    if (actor->targeting != 0) {
        if ((CCollision_SweepPoint((char *)player, current, desired, &g_playerCollisionProbe) != 0) && (rayHitActor = ((AimActor *)(((AimHit *)(g_collisionCurrentActor))->actor)), (rayHitActor != NULL))) {
#line 85
            if (rayHitActor->kind == 1) {
                if (((LevelActor *)rayHitActor)->flags & 0x300000) {
                    Graphu64_SubtractVectors((CVector3 *)&aimRotation, &rayHitActor->pos, &actor->position.vector);
                    hitDistance = R_Sqrtf((aimRotation.x * aimRotation.x) + (aimRotation.y * aimRotation.y) + (aimRotation.z * aimRotation.z));
                    direction = localForward;
                    Graphu64_NormalizeVec3(&direction);
                    Graphu64_ScaleVector(&probeLow.xyz, &direction, hitDistance);
                    Graphu64_TransformPoint(matrix, &probeLow.xyz, (CVector3 *)&probeHigh);
                    actor->aimPoint2 = (*(CVector3 *)&probeHigh);
                    Player_BuildAimMarkerMatrices((void *)player, (CVector3 *)&probeHigh, &((AimHit *)(g_collisionCurrentActor))->normal);
                } else {
                    goto block_14;
                }
            } else {
                goto block_15;
            }
        } else {
block_14:
block_15:
            actor->aimPoint2 = actor->aimPoint;
            Player_BuildAimMarkerMatrices((void *)player, &actor->aimPoint, &((AimHit *)(g_collisionCurrentActor))->normal);
        }
    } else {
        actor->aimPoint2 = desired;
    }
    if (actor->selectedAction == 1 && actor->weapon.gear == 2) {
        aimIcon = 710;
    } else {
        weapon=((void *)(g_weaponInfoByType[actor->selectedAction])); aimIcon=weapon->idle;
    }
    selectedWeapon = actor->selectedAction;
    lockedIcon = aimIcon + 100;
    allowFallbackLock = 1;
    if ((selectedWeapon == 1) || (selectedWeapon == 18)) {
        targetSwitchDelay = g_playerAimLockDelay;
        initialLockDelay = targetSwitchDelay;
    } else {
        targetSwitchDelay = 0.0f;
        initialLockDelay = 0.0f;
    }
    switch (actor->selectedAction) {
    case 7:
        if (actor->unk_0x07E8 != 0) {
            aimIcon = 740;
            lockedIcon = -1;
        }
        break;
    case 2:
        if (actor->unk_0x07E8 != 0) {
            aimIcon = 700;
            lockedIcon = -1;
        }
        break;
    case 1:
    case 18:
        aimRotation = Playerai_ComputeAimRotation(player, &lockedTarget, &aimResult.words);
        allowFallbackLock = 0;
        break;
    default:
        lockedIcon = -1;
        break;
    }
    aimRotation = Gobjinst_BuildActorAimQuaternion((char *)player);
    actor->aimRotation = aimRotation;
    probeLow.xyz = actor->aimPoint;
    probeLow.xyz.x -= g_playerAimProbeRadius;
    (*(CVector3 *)&probeHigh) = actor->aimPoint;
    (*(CVector3 *)&probeHigh).x += g_playerAimProbeRadius;
    probeLow.xyz = actor->aimPoint;
    probeLow.xyz.z -= g_playerAimProbeRadius;
    (*(CVector3 *)&probeHigh) = actor->aimPoint;
    (*(CVector3 *)&probeHigh).z += g_playerAimProbeRadius;
    probeLow.xyz = actor->aimPoint;
    probeLow.xyz.y -= g_playerAimProbeRadius;
    (*(CVector3 *)&probeHigh) = actor->aimPoint;
    (*(CVector3 *)&probeHigh).y += g_playerAimProbeRadius;
    if (lockedTarget == NULL) {
        aimResult.xyz = desired;
        if ((((AimController *)(actor->controls))->active != 0) && (allowFallbackLock != 0)) {
#line 164
            probeHigh = Playerai_ComputeAimRotation(player, &probeTarget, &probeLow.words);
            if (probeTarget != NULL) {
                actor->aimRotation = probeHigh;
            }
        }
        if (lockedTarget == NULL) {
            ((actor->controllerOwner) = (void *)(0));
#line 171
        }
    }
    if (aimIcon == -1) {
        actor->controllerMode = 0;
    } else if (actor->controllerMode == 0) {
        actor->controllerMode = 1;
        actor->out = desired;
        actor->velocity.x = 0;
        actor->velocity.y = 0;
        actor->velocity.z = 0;
        actor->smooth = desired;
        actor->smoothVelocity.x = 0;
        actor->smoothVelocity.y = 0;
        actor->smoothVelocity.z = 0;
    }
    smoothPosition = &actor->smooth;
    smoothingFactor = g_playerAimTargetSpringScale;
    Graphu64_SubtractVectors(&smoothOffset, &aimResult.xyz, smoothPosition);
    Graphu64_ScaleVector(&smoothOffset, &smoothOffset, springAcceleration * smoothingFactor * IN_TurnSpringScaleNow());
    smoothVelocity = &actor->smoothVelocity;
    Graphu64_AddVec3(smoothVelocity, smoothVelocity, &smoothOffset);
    Graphu64_AddVec3(smoothPosition, smoothPosition, smoothVelocity);
    Graphu64_ScaleVector(smoothVelocity, smoothVelocity, springDamping * smoothingFactor);
    if (lockedTarget != NULL) {
        weapon=((void *)(g_weaponInfoByType[actor->selectedAction])); actor->lockedAimModelResource=weapon->locked+100;
    } else {
        actor->lockedAimModelResource = lockedIcon;
    }
    switch (actor->controllerMode) {
    case 1:
        if ((lockedTarget == NULL) || (((AimActor *)(actor->controllerOwner))!= lockedTarget)) {
#line 202
            ((actor->controllerOwner) = (lockedTarget));
#line 203
            actor->controllerTimer = 0.0f;
        }
        lockElapsed = actor->controllerTimer + g_frameElapsedTime;
        actor->controllerTimer = lockElapsed;
        if (initialLockDelay <= lockElapsed) {
            actor->controllerMode = 2;
            actor->controllerTimer = 0.0f;
        }
        goto reset_position;
    case 2:
            if (((AimActor *)(actor->candidateTarget))!= lockedTarget) {
#line 214
                ((actor->candidateTarget) = (lockedTarget));
#line 215
                actor->controllerTimer = 0.0f;
            } else {
                actor->controllerTimer += g_frameElapsedTime;
            }
            if ((lockedTarget != NULL) && (((AimActor *)(actor->controllerOwner))!= lockedTarget) && (targetSwitchDelay <= actor->controllerTimer)) {
#line 220
                ((actor->controllerOwner) = (lockedTarget));
#line 221
                actor->controllerTimer = 0.0f;
            }
            target = ((AimActor *)(actor->controllerOwner));
#line 224
            lockedTarget = target;
            if (target != NULL) {
                if (Playerai_CanLockTarget((void *)player, (void *)target) == 0) {
                    actor->controllerMode = 1;
                    actor->controllerTimer = 0.0f;
                }
                if (actor->selectedAction == 18) {
                    aimResult.xyz = lockedTarget->focus;
                } else {
                    aimResult.xyz = lockedTarget->pos;
                    aimResult.xyz.y = aimResult.xyz.y + lockedTarget->height;
                    aimResult.xyz.y += Gobjinst_GetActorHeight(lockedTarget) * g_playerAimTargetHeightScale;
                }
                if (actor->selectedAction == 1 && actor->weapon.gear == 2) {
                    aimIcon = 711;
                } else {
                    weapon=((void *)(g_weaponInfoByType[actor->selectedAction])); aimIcon=weapon->locked;
                }
            } else {
                goto reset_position;
            }
        break;
    case 0:
reset_position:
        aimResult.xyz = desired;
        break;
    default:
        break;
    }
    aimOffsetOutput = &smoothOffset;
    outputPosition = &actor->out;
    Graphu64_SubtractVectors(aimOffsetOutput, &aimResult.xyz, outputPosition);
    Graphu64_ScaleVector(&smoothOffset, &smoothOffset, springAcceleration);
    outputVelocity = &actor->velocity;
    Graphu64_AddVec3(outputVelocity, outputVelocity, &smoothOffset);
    Graphu64_AddVec3(outputPosition, outputPosition, outputVelocity);
    Graphu64_ScaleVector(outputVelocity, outputVelocity, springDamping);
    actor->aimModelResource = (s32) aimIcon;
}
