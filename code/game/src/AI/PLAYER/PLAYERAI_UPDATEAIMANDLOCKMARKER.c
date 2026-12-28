#include "COMMON/RUNTIME_GLOBALS.H"
#include <math.h>
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "input/in_look.h"
#include "TYPES.H"
#include "COMMON/LONE/PARTICLE_COLLISION_PROBE_RESULT.H"
#include "COMMON/VECTOR4F.H"
#include "stddef.h"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "WEAPONS/WEAPON_RACK.H"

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
#include "COMMON/RESOURCELOADSTATE.H"
#include "PORT/QUICKMATCH.H"
extern void CopyMatrix(void *, void *);
void Player_BuildPlayerViewTransform(void *, f32 *);
void Player_GetPlayerViewTranslation(void *, f32 *);
s32 CCollision_SweepPoint(char *, CVector3, CVector3, void *);
void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);
void Graphu64_AddVec3(CVector3 *, CVector3 *, CVector3 *);
void Graphu64_ScaleVector(CVector3 *, CVector3 *, f32);
void Player_BuildAimMarkerMatrices(struct SharedPlayer *, CVector3 *, CVector3 *);
CQuatern Playerai_ComputeAimRotation(void *, LevelActor **, void *);
CQuatern Gobjinst_BuildActorAimQuaternion(char *);
s32 Playerai_CanLockTarget(SharedPlayer *, LevelActor *);
f32 Gobjinst_GetActorHeight(void *);
void Playerai_UpdateAimAndLockMarker(SharedPlayer *player) {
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
    LevelActor *lockedTarget, *probeTarget;
    CVector3 *aimOffsetOutput, *smoothPosition, *outputPosition, *unusedAimOffset, *smoothVelocity, *outputVelocity;
    f32 smoothingFactor, springAcceleration, springDamping, hitDistance, lockElapsed, targetSwitchDelay, initialLockDelay;
    s16 selectedWeapon, unusedWeaponVariant;
    s32 aimIcon;
    s32 unusedWeaponFlags, allowFallbackLock, lockedIcon;
    LevelActor *rayHitActor, *target;
    GameplayCamera *view;
    lockedTarget = NULL;
    SharedPlayer *actor = (SharedPlayer *)player;
    view = actor->view;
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
        actor->aimPoint = ((CollisionResult *)(g_collisionCurrentActor))->point;
        actor->aimNormal = ((CollisionResult *)(g_collisionCurrentActor))->normal;
        actor->aimTarget = ((CollisionResult *)(g_collisionCurrentActor))->actor;
    } else {
        actor->aimPoint = desired;
        ((actor->aimTarget) = (void *)(0));
#line 78
    }
    localForward.x = 0.0f;
    localForward.y = 0;
    localForward.z = g_playerAimLockProbeDistance;
    Graphu64_TransformPoint(matrix, &localForward, &desired);
    if (actor->marker != 0) {
        rayHitActor = NULL;
        if (CCollision_SweepPoint((char *)player, current, desired, &g_playerCollisionProbe) != 0) {
            rayHitActor = ((LevelActor *)(((CollisionResult *)(g_collisionCurrentActor))->actor));
        }
        if (rayHitActor != NULL) {
#line 85
            if (rayHitActor->kind == 1) {
                if ((u32)((LevelActor *)rayHitActor)->flags & 0x300000u) {
                    Graphu64_SubtractVectors((CVector3 *)&aimRotation, &rayHitActor->position0, &actor->actor.position0);
                    hitDistance = sqrtf((aimRotation.x * aimRotation.x) + (aimRotation.y * aimRotation.y) + (aimRotation.z * aimRotation.z));
                    direction = localForward;
                    Graphu64_NormalizeVec3(&direction);
                    Graphu64_ScaleVector(&probeLow.xyz, &direction, hitDistance);
                    Graphu64_TransformPoint(matrix, &probeLow.xyz, (CVector3 *)&probeHigh);
                    actor->aim = (*(CVector3 *)&probeHigh);
                    Player_BuildAimMarkerMatrices((void *)player, (CVector3 *)&probeHigh, &((CollisionResult *)(g_collisionCurrentActor))->normal);
                } else {
                    goto block_14;
                }
            } else {
                goto block_15;
            }
        } else {
block_14:
block_15:
            actor->aim = actor->aimPoint;
            Player_BuildAimMarkerMatrices((void *)player, &actor->aimPoint, &((CollisionResult *)(g_collisionCurrentActor))->normal);
        }
    } else {
        actor->aim = desired;
    }
    if (actor->selectedWeapon == 1 && actor->weapon.behavior.fireMode == 2) {
        aimIcon = 710;
    } else if (Weapon_Info(actor, actor->selectedWeapon) == NULL) {
        aimIcon = -1;
    } else {
        weapon=((void *)(Weapon_Info(actor, actor->selectedWeapon))); aimIcon=weapon->idle;
    }
    selectedWeapon = actor->selectedWeapon;
    lockedIcon = aimIcon + 100;
    allowFallbackLock = 1;
    if ((selectedWeapon == 1) || (selectedWeapon == 18)) {
        targetSwitchDelay = g_playerAimLockDelay;
        initialLockDelay = targetSwitchDelay;
    } else {
        targetSwitchDelay = 0.0f;
        initialLockDelay = 0.0f;
    }
    switch (actor->selectedWeapon) {
    case 7:
        if (actor->zoomed != 0) {
            aimIcon = 740;
            lockedIcon = -1;
        }
        break;
    case 2:
        if (actor->zoomed != 0) {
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
        if ((((Shared_PlayerSettingsRecord *)(actor->record))->aimActive != 0) && (allowFallbackLock != 0)) {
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
        actor->icons = 0;
    } else if (actor->icons == 0) {
        actor->icons = 1;
        actor->carriedPosition = desired;
        actor->carriedVelocity.x = 0;
        actor->carriedVelocity.y = 0;
        actor->carriedVelocity.z = 0;
        actor->targetPosition = desired;
        actor->smoothVelocity.x = 0;
        actor->smoothVelocity.y = 0;
        actor->smoothVelocity.z = 0;
    }
    smoothPosition = &actor->targetPosition;
    smoothingFactor = g_playerAimTargetSpringScale;
    Graphu64_SubtractVectors(&smoothOffset, &aimResult.xyz, smoothPosition);
    Graphu64_ScaleVector(&smoothOffset, &smoothOffset, springAcceleration * smoothingFactor * IN_TurnSpringScaleNow());
    smoothVelocity = &actor->smoothVelocity;
    Graphu64_AddVec3(smoothVelocity, smoothVelocity, &smoothOffset);
    Graphu64_AddVec3(smoothPosition, smoothPosition, smoothVelocity);
    Graphu64_ScaleVector(smoothVelocity, smoothVelocity, springDamping * smoothingFactor);
    if (lockedTarget != NULL) {
        weapon=((void *)(Weapon_Info(actor, actor->selectedWeapon))); actor->target=weapon->locked+100;
    } else {
        actor->target = lockedIcon;
    }
    switch (actor->icons) {
    case 1:
        if ((lockedTarget == NULL) || (((LevelActor *)(actor->controllerOwner))!= lockedTarget)) {
#line 202
            ((actor->controllerOwner) = (lockedTarget));
#line 203
            actor->controllerTimer = 0.0f;
        }
        lockElapsed = actor->controllerTimer + g_frameElapsedTime;
        actor->controllerTimer = lockElapsed;
        if (initialLockDelay <= lockElapsed) {
            actor->icons = 2;
            actor->controllerTimer = 0.0f;
        }
        goto reset_position;
    case 2:
            if (((LevelActor *)(actor->candidateTarget))!= lockedTarget) {
#line 214
                ((actor->candidateTarget) = (lockedTarget));
#line 215
                actor->controllerTimer = 0.0f;
            } else {
                actor->controllerTimer += g_frameElapsedTime;
            }
            if ((lockedTarget != NULL) && (((LevelActor *)(actor->controllerOwner))!= lockedTarget) && (targetSwitchDelay <= actor->controllerTimer)) {
#line 220
                ((actor->controllerOwner) = (lockedTarget));
#line 221
                actor->controllerTimer = 0.0f;
            }
            target = ((LevelActor *)(actor->controllerOwner));
#line 224
            lockedTarget = target;
            if (target != NULL) {
                if (Playerai_CanLockTarget(player, (LevelActor *)target) == 0) {
                    actor->icons = 1;
                    actor->controllerTimer = 0.0f;
                }
                if (actor->selectedWeapon == 18) {
                    aimResult.xyz = lockedTarget->behavior.attachmentPosition;
                } else {
                    aimResult.xyz = lockedTarget->position0;
                    aimResult.xyz.y = aimResult.xyz.y + lockedTarget->eyeHeight;
                    aimResult.xyz.y += Gobjinst_GetActorHeight(lockedTarget) * g_playerAimTargetHeightScale;
                }
                if (actor->selectedWeapon == 1 && actor->weapon.behavior.fireMode == 2) {
                    aimIcon = 711;
                } else {
                    weapon=((void *)(Weapon_Info(actor, actor->selectedWeapon))); aimIcon=weapon->locked;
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
    outputPosition = &actor->carriedPosition;
    Graphu64_SubtractVectors(aimOffsetOutput, &aimResult.xyz, outputPosition);
    Graphu64_ScaleVector(&smoothOffset, &smoothOffset, springAcceleration);
    outputVelocity = &actor->carriedVelocity;
    Graphu64_AddVec3(outputVelocity, outputVelocity, &smoothOffset);
    Graphu64_AddVec3(outputPosition, outputPosition, outputVelocity);
    Graphu64_ScaleVector(outputVelocity, outputVelocity, springDamping);
    actor->carried = (s32) aimIcon;
}
