#include "PORT/STORAGE_VIEW.H"
#include "input/native_look.h"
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
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_collisionCurrentActor;
#else
#line 24
extern GUEST_PTR_FIELD(void *) g_collisionCurrentActor;
#define g_collisionCurrentActor STORAGE_VIEW(g_collisionCurrentActor, AimHit *)
#endif
extern unsigned char g_playerCollisionProbe[];
#define g_playerCollisionProbe STORAGE_VIEW(g_playerCollisionProbe, char)
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_weaponInfoByType[];
#else
#line 26
extern void *g_weaponInfoByType[];
#endif
extern void CopyMatrix(void *, void *);
void Player_BuildPlayerViewTransform(void *, f32 *);
void Player_GetPlayerViewTranslation(void *, f32 *);
s32 CCollision_SweepPoint(char *, CVector3, CVector3, void *);
void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);
void Graphu64_AddVec3(CVector3 *, CVector3 *, CVector3 *);
void Graphu64_ScaleVector(CVector3 *, CVector3 *, f32);
f32 Gu_Sqrtf(f32);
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
    AimWeapon *weapon;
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
    AimView *view;
    lockedTarget = NULL;
#if __SIZEOF_POINTER__ > 4
    view = GUEST_GET(player->view, AimView *);
#else
#line 63
    view = player->view;
#endif
#line 64
    springAcceleration = g_playerAimSpringAcceleration;
    springDamping = g_playerAimSpringDamping;
    if (view) { switch (view->mode) { case 1: Player_BuildPlayerViewTransform(player, matrix); Player_GetPlayerViewTranslation(player, &current.x); break; default: CopyMatrix(matrix, view->matrix); current = view->origin; break; } } else { Player_BuildPlayerViewTransform(player, matrix); Player_GetPlayerViewTranslation(player, &current.x); }
    localForward.x = 0.0f;
    localForward.y = 0;
    localForward.z = g_playerAimProbeDistance;
    Graphu64_TransformPoint(matrix, &localForward, &desired);
    if (CCollision_SweepPoint((char *)player, current, desired, &g_particleCollisionProbeResult) != 0) {
#line 72
#if __SIZEOF_POINTER__ > 4
        player->aim = GUEST_GET(g_collisionCurrentActor, AimHit *)->point;
#else
#line 72
        player->aim = g_collisionCurrentActor->point;
#endif
#if __SIZEOF_POINTER__ > 4
        player->normal = GUEST_GET(g_collisionCurrentActor, AimHit *)->normal;
#else
#line 73
        player->normal = g_collisionCurrentActor->normal;
#endif
#if __SIZEOF_POINTER__ > 4
        player->target = GUEST_GET(g_collisionCurrentActor, AimHit *)->actor;
#else
#line 74
        player->target = g_collisionCurrentActor->actor;
#endif
    } else {
        player->aim = desired;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(player->target, 0);
#else
#line 77
        player->target = NULL;
#endif
#line 78
    }
    localForward.x = 0.0f;
    localForward.y = 0;
    localForward.z = g_playerAimLockProbeDistance;
    Graphu64_TransformPoint(matrix, &localForward, &desired);
    if (player->enabled != 0) {
#if __SIZEOF_POINTER__ > 4
        if ((CCollision_SweepPoint((char *)player, current, desired, &g_playerCollisionProbe) != 0) && (rayHitActor = GUEST_GET(GUEST_GET(g_collisionCurrentActor, AimHit *)->actor, AimActor *), (rayHitActor != NULL))) {
#else
#line 84
        if ((CCollision_SweepPoint((char *)player, current, desired, &g_playerCollisionProbe) != 0) && (rayHitActor = g_collisionCurrentActor->actor, (rayHitActor != NULL))) {
#endif
#line 85
            if (rayHitActor->kind == 1) {
                if (rayHitActor->flags & 0x300000) {
                    Graphu64_SubtractVectors((CVector3 *)&aimRotation, &rayHitActor->pos, &player->worldPosition);
                    hitDistance = Gu_Sqrtf((aimRotation.x * aimRotation.x) + (aimRotation.y * aimRotation.y) + (aimRotation.z * aimRotation.z));
                    direction = localForward;
                    Graphu64_NormalizeVec3(&direction);
                    Graphu64_ScaleVector(&probeLow.xyz, &direction, hitDistance);
                    Graphu64_TransformPoint(matrix, &probeLow.xyz, (CVector3 *)&probeHigh);
                    player->aim2 = (*(CVector3 *)&probeHigh);
#if __SIZEOF_POINTER__ > 4
                    Player_BuildAimMarkerMatrices((void *)player, (CVector3 *)&probeHigh, &GUEST_GET(g_collisionCurrentActor, AimHit *)->normal);
#else
#line 94
                    Player_BuildAimMarkerMatrices((void *)player, (CVector3 *)&probeHigh, &g_collisionCurrentActor->normal);
#endif
                } else {
                    goto block_14;
                }
            } else {
                goto block_15;
            }
        } else {
block_14:
block_15:
            player->aim2 = player->aim;
#if __SIZEOF_POINTER__ > 4
            Player_BuildAimMarkerMatrices((void *)player, &player->aim, &GUEST_GET(g_collisionCurrentActor, AimHit *)->normal);
#else
#line 105
            Player_BuildAimMarkerMatrices((void *)player, &player->aim, &g_collisionCurrentActor->normal);
#endif
        }
    } else {
        player->aim2 = desired;
    }
    if (player->selectedWeapon == 1 && player->weaponActionMode == 2) {
        aimIcon = 710;
    } else {
#if __SIZEOF_POINTER__ > 4
        weapon=GUEST_GET(g_weaponInfoByType[player->selectedWeapon], void *); aimIcon=weapon->idle;
#else
#line 113
        weapon=g_weaponInfoByType[player->selectedWeapon]; aimIcon=weapon->idle;
#endif
    }
    selectedWeapon = player->selectedWeapon;
    lockedIcon = aimIcon + 100;
    allowFallbackLock = 1;
    if ((selectedWeapon == 1) || (selectedWeapon == 18)) {
        targetSwitchDelay = g_playerAimLockDelay;
        initialLockDelay = targetSwitchDelay;
    } else {
        targetSwitchDelay = 0.0f;
        initialLockDelay = 0.0f;
    }
    switch (player->selectedWeapon) {
    case 7:
        if (player->alternateAimMode != 0) {
            aimIcon = 740;
            lockedIcon = -1;
        }
        break;
    case 2:
        if (player->alternateAimMode != 0) {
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
    player->rotation = aimRotation;
    probeLow.xyz = player->aim;
    probeLow.xyz.x -= g_playerAimProbeRadius;
    (*(CVector3 *)&probeHigh) = player->aim;
    (*(CVector3 *)&probeHigh).x += g_playerAimProbeRadius;
    probeLow.xyz = player->aim;
    probeLow.xyz.z -= g_playerAimProbeRadius;
    (*(CVector3 *)&probeHigh) = player->aim;
    (*(CVector3 *)&probeHigh).z += g_playerAimProbeRadius;
    probeLow.xyz = player->aim;
    probeLow.xyz.y -= g_playerAimProbeRadius;
    (*(CVector3 *)&probeHigh) = player->aim;
    (*(CVector3 *)&probeHigh).y += g_playerAimProbeRadius;
    if (lockedTarget == NULL) {
        aimResult.xyz = desired;
#if __SIZEOF_POINTER__ > 4
        if ((GUEST_GET(player->controller, AimController *)->active != 0) && (allowFallbackLock != 0)) {
#else
#line 163
        if ((player->controller->active != 0) && (allowFallbackLock != 0)) {
#endif
#line 164
            probeHigh = Playerai_ComputeAimRotation(player, &probeTarget, &probeLow.words);
            if (probeTarget != NULL) {
                player->rotation = probeHigh;
            }
        }
        if (lockedTarget == NULL) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(player->lockedTarget, 0);
#else
#line 170
            player->lockedTarget = NULL;
#endif
#line 171
        }
    }
    if (aimIcon == -1) {
        player->lockState = 0;
    } else if (player->lockState == 0) {
        player->lockState = 1;
        player->out = desired;
        player->velocity.x = 0;
        player->velocity.y = 0;
        player->velocity.z = 0;
        player->smooth = desired;
        player->smoothVelocity.x = 0;
        player->smoothVelocity.y = 0;
        player->smoothVelocity.z = 0;
    }
    smoothPosition = &player->smooth;
    smoothingFactor = g_playerAimTargetSpringScale;
    Graphu64_SubtractVectors(&smoothOffset, &aimResult.xyz, smoothPosition);
    Graphu64_ScaleVector(&smoothOffset, &smoothOffset, springAcceleration * smoothingFactor * native_turn_spring_scale_now());
    smoothVelocity = &player->smoothVelocity;
    Graphu64_AddVec3(smoothVelocity, smoothVelocity, &smoothOffset);
    Graphu64_AddVec3(smoothPosition, smoothPosition, smoothVelocity);
    Graphu64_ScaleVector(smoothVelocity, smoothVelocity, springDamping * smoothingFactor);
    if (lockedTarget != NULL) {
#if __SIZEOF_POINTER__ > 4
        weapon=GUEST_GET(g_weaponInfoByType[player->selectedWeapon], void *); player->lockedAimModelResource=weapon->locked+100;
#else
#line 195
        weapon=g_weaponInfoByType[player->selectedWeapon]; player->lockedAimModelResource=weapon->locked+100;
#endif
    } else {
        player->lockedAimModelResource = lockedIcon;
    }
    switch (player->lockState) {
    case 1:
#if __SIZEOF_POINTER__ > 4
        if ((lockedTarget == NULL) || (GUEST_GET(player->lockedTarget, AimActor *)!= lockedTarget)) {
#else
#line 201
        if ((lockedTarget == NULL) || (player->lockedTarget != lockedTarget)) {
#endif
#line 202
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(player->lockedTarget, lockedTarget);
#else
#line 202
            player->lockedTarget = lockedTarget;
#endif
#line 203
            player->lockTimer = 0.0f;
        }
        lockElapsed = player->lockTimer + g_frameElapsedTime;
        player->lockTimer = lockElapsed;
        if (initialLockDelay <= lockElapsed) {
            player->lockState = 2;
            player->lockTimer = 0.0f;
        }
        goto reset_position;
    case 2:
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(player->candidateTarget, AimActor *)!= lockedTarget) {
#else
#line 213
            if (player->candidateTarget != lockedTarget) {
#endif
#line 214
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(player->candidateTarget, lockedTarget);
#else
#line 214
                player->candidateTarget = lockedTarget;
#endif
#line 215
                player->lockTimer = 0.0f;
            } else {
                player->lockTimer += g_frameElapsedTime;
            }
#if __SIZEOF_POINTER__ > 4
            if ((lockedTarget != NULL) && (GUEST_GET(player->lockedTarget, AimActor *)!= lockedTarget) && (targetSwitchDelay <= player->lockTimer)) {
#else
#line 219
            if ((lockedTarget != NULL) && (player->lockedTarget != lockedTarget) && (targetSwitchDelay <= player->lockTimer)) {
#endif
#line 220
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(player->lockedTarget, lockedTarget);
#else
#line 220
                player->lockedTarget = lockedTarget;
#endif
#line 221
                player->lockTimer = 0.0f;
            }
#if __SIZEOF_POINTER__ > 4
            target = GUEST_GET(player->lockedTarget, AimActor *);
#else
#line 223
            target = player->lockedTarget;
#endif
#line 224
            lockedTarget = target;
            if (target != NULL) {
                if (Playerai_CanLockTarget((void *)player, (void *)target) == 0) {
                    player->lockState = 1;
                    player->lockTimer = 0.0f;
                }
                if (player->selectedWeapon == 18) {
                    aimResult.xyz = lockedTarget->focus;
                } else {
                    aimResult.xyz = lockedTarget->pos;
                    aimResult.xyz.y = aimResult.xyz.y + lockedTarget->height;
                    aimResult.xyz.y += Gobjinst_GetActorHeight(lockedTarget) * g_playerAimTargetHeightScale;
                }
                if (player->selectedWeapon == 1 && player->weaponActionMode == 2) {
                    aimIcon = 711;
                } else {
#if __SIZEOF_POINTER__ > 4
                    weapon=GUEST_GET(g_weaponInfoByType[player->selectedWeapon], void *); aimIcon=weapon->locked;
#else
#line 240
                    weapon=g_weaponInfoByType[player->selectedWeapon]; aimIcon=weapon->locked;
#endif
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
    outputPosition = &player->out;
    Graphu64_SubtractVectors(aimOffsetOutput, &aimResult.xyz, outputPosition);
    Graphu64_ScaleVector(&smoothOffset, &smoothOffset, springAcceleration);
    outputVelocity = &player->velocity;
    Graphu64_AddVec3(outputVelocity, outputVelocity, &smoothOffset);
    Graphu64_AddVec3(outputPosition, outputPosition, outputVelocity);
    Graphu64_ScaleVector(outputVelocity, outputVelocity, springDamping);
    player->aimModelResource = (s32) aimIcon;
}
