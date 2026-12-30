#ifndef AI_PLAYER_UPDATEPLAYERCAMERA_PLAYER_UPDATEPLAYERCAMERA_H
#define AI_PLAYER_UPDATEPLAYERCAMERA_PLAYER_UPDATEPLAYERCAMERA_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"

typedef struct ViewTuning {
    f32 yawScale;
    f32 yawRate;
    f32 pitchRate;
    f32 pitchScale;
    f32 downScale;
    f32 upScale;
} ViewTuning;

void Player_DrawHeadsUpDisplay(SharedPlayer *player, GameplayCamera *view);
f32 Player_TurnForAnimation(SharedPlayer *player, f32 heading);
void Player_UpdateBodyMovementAndActions(SharedPlayer *player);
void Player_UpdateFlyingThrustAndBoost(SharedPlayer *player, LevelActor *body, Tuning *movementProfile, f32 frameStep);
void Player_UpdateViewAngles(SharedPlayer *player, LevelActor *body, ViewTuning *tuning, f32 frameStep);
void Player_UpdateWeaponSwayAndBob(SharedPlayer *player, LevelActor *camera, f32 frameStep);
s32 Player_AddAmmo(void *player, s32 slot, s32 amount);
s32 Player_IsAmmoPickupBelowCapacity(void *context, s32 pickupType);
static void Player_UpdateHealthRegeneration(SharedPlayer *p, f32 frameStep);
void Player_UpdatePlayerCamera(SharedPlayer *player, LevelActor *body);
#endif
