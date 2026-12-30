#include <math.h>
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/MENU_MATCH_GLOBALS.H"
#include "COMMON/WORLD.H"
#include "TYPES.H"
#include "COMMON/CHANNEL.H"
#include "AI/PLAYER/PLAYER_FLY_AND_STANDING_STATES.H"
#include "qcommon/com_opaque.h"



extern void Graphu64_EaseValueToward(f32 *value, f32 target, f32 rate, f32 frameStep);

extern void Graphu64_ScaleVector(CVector3 *, CVector3 *, f32);

extern void Graphu64_AddVec3(CVector3 *, CVector3 *, CVector3 *);

/* Runs a player's standing and walking state for its body: settles the weapon sway through
   Player_UpdateWeaponSwayAndBob, turns the view through Player_UpdateViewAngles with the crouching tuning g_playerGroundViewAngleParameters while the
   crouch at 0x718 is past 5.12 or the standing tuning g_playerAirViewAngleParameters otherwise, and unless a jump releases
   the player into mode 5 it hands strafing at 0x6A4 or lifting at 0x6A8 (outside zoom mode 2) to mode
   3; then, unless an unfinished pickup, reload or wave animation is playing, it picks the animation at
   0x86C: for the idle character g_fragTagModelId the fidget animations 1 and 2 alternate after 12 and 21 time
   units at 0x104, and otherwise the turning animations follow the heading change this frame (0xA28
   while the body is falling, with a separate set for the character g_playerSpecialAnimationTable). */













extern void Player_UpdateWeaponSwayAndBob(SharedPlayer *, LevelActor *, f32);

extern void Player_UpdateViewAngles(SharedPlayer *, LevelActor *, char *, f32);

static inline s32 try_jump(SharedPlayer *player, LevelActor *body) {
    if (player->zoomed == 0 && !(11.25f < player->jumpDelay) && !((u32)body->motionState & 0xC0000u)
        && ((u32)((ActorDefinitionHeader *)(body->definition))->flags & 2u) && ((u32)player->actionFlags & 0x10u) && player->jumpCooldown <= 0.0f) {
        Player_SetPlayerState(player, body, 5);
        return 1;
    }
    return 0;
}

void Player_UpdateFlyMode(struct SharedPlayer *player, struct LevelActor *bodyActor, f32 frameStep) {
    LevelActor *body = bodyActor;
    CVector3 direction;
    f32 held;
    f32 value;
    s32 flags;
    void *result;
    void *data;

    if (((SharedPlayer *)player)->actionState == 0 &&
        !((u32)((SharedPlayer *)player)->inputFlags & 0xE000u)) {
        ((SharedPlayer *)player)->actionState = 1;
    }
    ((SharedPlayer *)player)->strideRoll = 0;

    held = g_playerFlyYawInputScale[1];
    Graphu64_EaseValueToward(&body->yaw,
                  body->yaw +
                      (f32)((ControllerProfile *)((SharedPlayer *)player)->controller)->previousStickX * g_playerFlyYawInputScale[0],
                  held, frameStep);
    Graphu64_EaseValueToward(&((SharedPlayer *)(player))->pitch,
                  ((SharedPlayer *)player)->pitch +
                      (f32)-((ControllerProfile *)((SharedPlayer *)player)->controller)->previousStickY * g_playerFlyPitchInputScale[0],
#line 77
                  held, frameStep);

    value = ((SharedPlayer *)player)->liftInput;
    if (value != 0.0f) {
        f32 step;
        f32 limit;
        step = value * g_playerFlyPitchInputScale[1];
        if (value < 0.0f) {
            limit = -value * g_playerFlyReverseSpeedScale;
        } else {
            limit = value * g_playerFlyForwardSpeedScale;
        }
        ((SharedPlayer *)player)->movementSpeed =
            Graphu64_IntegrateBoundedValue(((SharedPlayer *)player)->movementSpeed, step, limit, frameStep);
    } else {
        ((SharedPlayer *)player)->movementSpeed =
            Graphu64_DecayToZero(((SharedPlayer *)player)->movementSpeed, g_playerFlyForwardSpeedDecay, frameStep);
    }

    value = ((SharedPlayer *)player)->strafe;
    if (value != 0.0f) {
        f32 step;
        f32 limit;
        step = value * g_playerFlyStrafeAcceleration;
        if (value < 0.0f) {
            limit = -value * g_playerFlyLeftSpeedScale;
        } else {
            limit = value * g_playerFlyRightSpeedScale;
        }
        ((SharedPlayer *)player)->sideSpeed =
            Graphu64_IntegrateBoundedValue(((SharedPlayer *)player)->sideSpeed, step, limit, frameStep);
    } else {
        ((SharedPlayer *)player)->sideSpeed =
            Graphu64_DecayToZero(((SharedPlayer *)player)->sideSpeed, g_playerFlyStrafeSpeedDecay, frameStep);
    }

    flags = ((SharedPlayer *)player)->inputFlags;
    if ((u32)flags & 0x10u) {
        body->position1.y =
            Graphu64_IntegrateBoundedValue(body->position1.y, g_playerFlyRiseAcceleration, 71.68f, frameStep);
    } else if ((u32)flags & 0x2020u) {
        body->position1.y =
            Graphu64_IntegrateBoundedValue(body->position1.y, g_playerFlyFallAcceleration, 71.68f, frameStep);
    } else {
        body->position1.y =
            Graphu64_DecayToZero(body->position1.y, g_playerFlyVerticalSpeedDecay, frameStep);
    }

    {
        f32 angle;
        angle = body->yaw;
        angle += (held = g_playerFlyPositiveYawPeriod);
        direction.x = ((SharedPlayer *)player)->movementSpeed * sinf(angle);
    }
    direction.y = body->position1.y;
    direction.z = ((SharedPlayer *)player)->movementSpeed *
                  cosf(body->yaw + held);
    held = g_playerFlyNegativeYawPeriod;
    direction.x += ((SharedPlayer *)player)->sideSpeed *
                   sinf(body->yaw - held);
    direction.z += ((SharedPlayer *)player)->sideSpeed *
                   cosf(body->yaw - held);

    Graphu64_ScaleVector(&direction, &direction, frameStep);
    Graphu64_AddVec3(&((SharedPlayer *)(player))->movementPosition,
                  &((SharedPlayer *)(player))->movementPosition, &direction);
    result = Scene_FindFloorPolygon(&g_world, &body->position0);
    if (result != 0) {
        body->model = result;
    }

    if (((SharedPlayer *)player)->actionState == 1 &&
        ((u32)((SharedPlayer *)player)->inputFlags & 0xE000u) == 0xE000u &&
        ((u32)((SharedPlayer *)player)->actionFlags & 0xE000u)) {
        Player_SetPlayerState(player, bodyActor, 2);
        data = ((void *)(((SharedPlayer *)player)->view));
#line 153
        if (data != 0) {
            Camera_PostScreenMessage(g_gameSession.players, data, Com_Opaque(s_flyModeOffText));
        }
    }
}

/* The turn the animation switch sees: a smoothed, capped turn with hysteresis for a PC mouse player, the raw heading change for
   every other player (AI/PLAYER_UPDATEPLAYERCAMERA). */
extern f32 Player_TurnForAnimation(SharedPlayer *player, f32 heading);

void Player_UpdateStandingState(SharedPlayer *player, LevelActor *body, f32 frameStep) {
    f32 heading;
    s32 crouching;
    s32 animate;

    Player_UpdateWeaponSwayAndBob(player, body, frameStep);
    heading = body->yaw;
    crouching = 5.12f < player->crouch;
    if (crouching) {
        Player_UpdateViewAngles(player, body, &g_playerGroundViewAngleParameters, frameStep);
    } else {
        Player_UpdateViewAngles(player, body, &g_playerAirViewAngleParameters, frameStep);
    }
    heading = body->yaw - heading;
    heading = Player_TurnForAnimation(player, heading);    if (try_jump(player, body)) {
        return;
    }
    if (player->strafe != 0.0f || (player->zoomed != 2 && player->liftInput != 0.0f)) {
        Player_SetPlayerState(player, body, 3);
    }
    animate = 1;
    if ((player->animationId == 4400 || player->animationId == 4405) && player->actor.currentTrack.blending == 0) {
        animate = 0;
    }
    if ((player->animationId == 24150 || player->animationId == 24158) && player->actor.currentTrack.blending == 0) {
        animate = 0;
    }
    if ((player->animationId == 4000 || player->animationId == 4100) && player->actor.currentTrack.blending == 0) {
        animate = 0;
    }
    if (animate) {
        if (player->actor.type == g_fragTagModelId) {
            if (player->animationId == 1 && 12.0f <= player->actor.currentTrack.time) {
                player->animationId = 2;
            } else if ((player->animationId == 2 && 21.0f <= player->actor.currentTrack.time)
                       || (u32) (player->animationId - 1) >= 2) {
                player->animationId = 1;
            }
        } else if ((u32)body->motionState & 0xC0000u) {
            player->animationId = 2600;
        } else if (player->character == g_playerSpecialAnimationTable) {
            if (0.017453294f < heading) {
                player->animationId = 24102;
            } else if (heading < -0.017453294f) {
                player->animationId = 24101;
            } else {
                player->animationId = 24100;
            }
        } else {
            if (0.017453294f < heading) {
                player->animationId = 2910;
            } else if (heading < -0.017453294f) {
                player->animationId = 2900;
            } else {
                player->animationId = 1;
            }
        }
    }
}
