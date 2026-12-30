#include <math.h>
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "include_asm.h"
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/APPROACHLOCATION.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/BALLISTICPARAMS.H"
#include "COMMON/OBJRECV5.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "GAME/BUILDDIRECTIONMATRIX.H"
#include "AI/PLAYER/PLAYERAI_ENTERMOVINGSEQUENCESTATE_DATA.H"
extern s32 Actor_RequestActorState(void *actor, void *stateController, s32 action);
extern void Graphu64_TransformPoint(void *matrix, void *inputPoint, void *transformedPoint);

#include "TYPES.H"
#include "WEAPONS/ACTOR_REQUESTACTORSTATE.H"
#include "particle/GRAPHU64_MATRIXFROMEULERXYZ.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/RUNTIME_GLOBALS.H"

extern f32 g_playerTravelPositiveYawPeriod, g_playerTravelNegativeYawPeriod, g_playerTravelYawRiseScale, g_playerTravelYawFallScale, g_playerTravelArcHeightScale;

extern void Player_UpdateViewAngles(void *, void *, void *, f32);

void Playerai_UpdateTravelSequence(SharedPlayer *player, struct LevelActor *body, f32 frameStep) {
    f32 yaw, targetYaw, alternate, duration, t;
    CVector3 pos;
    ModelBlend *travel;
    Player_UpdateViewAngles(player, body, &g_playerAirViewAngleParameters, frameStep);
    travel = (ModelBlend *)player->effectModel;
    if (travel != 0) {
        player->modelState += frameStep;
        yaw = player->actor.yaw;
        targetYaw = player->modelDistance;
        if (targetYaw != yaw) {
            Graphu64_WrapPeriodicValue(&yaw);
            Graphu64_WrapPeriodicValue(&targetYaw);
            if (yaw > targetYaw) {
                alternate = targetYaw + g_playerTravelPositiveYawPeriod;
                if (alternate - yaw < yaw - targetYaw) targetYaw = alternate;
            } else {
                alternate = targetYaw - g_playerTravelNegativeYawPeriod;
                if (yaw - alternate < targetYaw - yaw) targetYaw = alternate;
            }
            if (targetYaw > yaw) {
                yaw += (targetYaw - yaw) * g_playerTravelYawRiseScale;
                if (targetYaw < yaw) yaw = targetYaw;
            } else {
                yaw -= (yaw - targetYaw) * g_playerTravelYawFallScale;
                if (yaw < targetYaw) yaw = targetYaw;
            }
            Graphu64_WrapPeriodicValue(&yaw);
        }
        player->weapon.yaw = yaw;
        player->actor.yaw = yaw;
        duration = (f32)(travel->travelDuration * 15);
        if (player->modelState < duration) {
            t = player->modelState / duration;
            pos.x = player->effectPosition.x + (travel->effectOffset.x - player->effectPosition.x) * t;
            pos.z = player->effectPosition.z + (travel->effectOffset.z - player->effectPosition.z) * t;
            pos.y = player->effectPosition.y + (travel->effectOffset.y - player->effectPosition.y) * t + travel->travelArcHeight * ((t - t * t) * g_playerTravelArcHeightScale);
            player->movementPosition = pos;
            return;
        }
    }
    Player_SetPlayerState(player, body, 2);
}

extern void Player_UpdateViewAngles(void *,void *,void *, f32);
extern void Graphu64_EaseValueToward(f32 *value, f32 target, f32 rate, f32 frameStep);
extern f32 g_playerRideInitialSpeedHalf;
extern f32 g_playerRideBumpThreshold;
extern Triple g_playerRideBaseOffset;
extern f32 g_playerRideWaveFrequency,g_playerRideWaveInputOffset,g_playerRideWaveInputScale,g_playerRideWaveOutputOffset,g_playerRideWaveOutputScale,g_playerRideYawScale,g_playerRideSteeringScale,g_playerRideDefaultLift,g_playerRideSpeedDamping,g_playerRideReverseShakeScale,g_playerRideForwardShakeScale,g_playerRideShakeMaximum,g_playerRideShakeDuration,g_playerRideReverseLiftThreshold,g_playerRideForwardLiftThreshold,g_playerRideRaisedLift;
void Playerai_UpdateMountedMovement(SharedPlayer *player,LevelActor *body, f32 frameStep) {
    Matrix rotation;
    LevelActor *mount;
    CVector3 *offset;
    f32 wave,yaw,unit,forward,side,bump,result,force,absolute,sway,rawForward,rawSide,time;
    mount=player->mount;
#line 82
    wave=cosf(player->rideTime*g_playerRideWaveFrequency);
    wave=(((wave+g_playerRideWaveInputOffset)*g_playerRideWaveInputScale+g_playerRideWaveOutputOffset)*g_playerRideWaveOutputScale);
    time=player->rideTime;
    sway=player->stick; sway*=wave;
    time+=frameStep;player->rideTime=time;
    unit=g_playerRideYawScale;
    yaw=body->yaw;
    sway*=unit;force=yaw+sway;
    Graphu64_EaseValueToward(&body->yaw,force,0.9f, frameStep);
    yaw=((yaw-body->yaw)+player->stick*g_playerRideSteeringScale)*unit;
    Graphu64_EaseValueToward(&player->strideRoll,yaw,0.1f, frameStep);
    Player_UpdateViewAngles(player,body,&g_playerRideViewAngleParameters, frameStep);
    offset=0;
    if((u32)player->heldInput&8u) {
        Actor_RequestActorState(mount,&mount->behavior,46);
        player->lift=g_playerRideDefaultLift;
        player->movementSpeed=g_playerRideInitialSpeedHalf+g_playerRideInitialSpeedHalf;
    }
    absolute=player->movementSpeed;
    bump=player->bump;
    if(absolute<0.0f)absolute=-absolute;
    side=2.0f*player->sideSpeed;
    const f32 stepScale=Game_StepScale(g_frameElapsedTime);
    if(side<0.0f ? -side<absolute : side<absolute) {
        rawForward=player->movementSpeed;
        if(rawForward<0.0f)result=bump-rawForward*stepScale;
        else result=bump+rawForward*stepScale;
    } else {
        rawSide=2.0f*player->sideSpeed;
        if(rawSide<0.0f)result=bump-rawSide*stepScale;
        else result=bump+rawSide*stepScale;
    }
    player->bump=result;
    if(g_playerRideBumpThreshold<result) {
        player->bump=result-g_playerRideBumpThreshold;
        if(mount->behavior.state!=46) {
            player->movementSpeed*=g_playerRideSpeedDamping;
            player->sideSpeed*=g_playerRideSpeedDamping;
        }
        forward=player->movementSpeed;
        if(forward<0.0f)force=-forward*g_playerRideReverseShakeScale;
        else force=forward*g_playerRideForwardShakeScale;
        if(g_playerRideShakeMaximum<force)force=g_playerRideShakeMaximum;
        if(((uintptr_t)(player->view)))Gsky_StartScaledShake(player->view,0.0f,force,0.0f,g_playerRideShakeDuration,1,body->position0);
#line 125
    }
    if(0.0f<player->movementSpeed)Player_UpdateGroundThrustAndBoost(player,body,&g_playerRideMovementParameters[0], frameStep);
    else Player_UpdateGroundThrustAndBoost(player,body,&g_playerRideMovementParameters[1], frameStep);
    forward=player->movementSpeed;
    if(forward<0.0f ? g_playerRideReverseLiftThreshold < -forward : g_playerRideForwardLiftThreshold < forward)player->lift=g_playerRideRaisedLift;
    if(player->mountKind==310) {
        offset=&g_playerRideOffset;
        player->mountOffset=g_playerRideBaseOffset;
    }
    if(offset) {
        BuildYawMatrix(&rotation,body->yaw);
        Graphu64_TransformPoint(&rotation,offset,&player->weaponOffset);
        Graphu64_ScaleVector(&player->weaponOffset,&player->weaponOffset,10.24f);
    }
}
#if defined(__has_include)
#endif
/* end of guest layout checks */
