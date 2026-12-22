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

extern float g_frameElapsedTime;


extern void Graphu64_EaseValueToward(f32 *value, f32 target, f32 rate);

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













extern void Player_UpdateWeaponSwayAndBob(SharedPlayer *, BodyPlayerUpdateStandingState *);

extern void Player_UpdateViewAngles(SharedPlayer *, BodyPlayerUpdateStandingState *, char *);

static inline s32 try_jump(SharedPlayer *player, BodyPlayerUpdateStandingState *body) {
    if (player->zoomed == 0 && !(11.25f < player->jumpDelay) && !(body->flags & 0xC0000)
        && (((LinkedWorldFlagsView *)(body->surface))->flags & 2) && (player->actionFlags & 0x10) && player->jumpCooldown <= 0.0f) {
#line 49
        Player_SetPlayerState(player, body, 5);
        return 1;
    }
    return 0;
}

void Player_UpdateFlyMode(void *player, void *bodyActor) {
    CVector3 direction;
    f32 held;
    f32 value;
    s32 flags;
    s32 result;
    void *data;

    if (((PlayerFlyModeView *)player)->action == 0 &&
        !(((PlayerFlyModeView *)player)->motionFlags & 0xE000)) {
        ((PlayerFlyModeView *)player)->action = 1;
    }
    ((PlayerFlyModeView *)player)->lean = 0;

    held = g_playerFlyYawInputScale[1];
    Graphu64_EaseValueToward(&((PlayerFlyBodyView *)(bodyActor))->yaw,
                  ((PlayerFlyBodyView *)bodyActor)->yaw +
                      (f32)(((ControllerAxesView *)(((PlayerFlyModeView *)player)->controller)))->x * g_playerFlyYawInputScale[0],
#line 73
                  held);
    Graphu64_EaseValueToward(&((PlayerFlyModeView *)(player))->pitch,
                  ((PlayerFlyModeView *)player)->pitch +
                      (f32)-(((ControllerAxesView *)(((PlayerFlyModeView *)player)->controller)))->y * g_playerFlyPitchInputScale[0],
#line 77
                  held);

    value = ((PlayerFlyModeView *)player)->lateralInput;
    if (value != 0.0f) {
        f32 step;
        f32 limit;
        step = value * g_playerFlyPitchInputScale[1];
        if (value < 0.0f) {
            limit = -value * g_playerFlyReverseSpeedScale;
        } else {
            limit = value * g_playerFlyForwardSpeedScale;
        }
        ((PlayerFlyModeView *)player)->forwardSpeed =
            Graphu64_IntegrateBoundedValue(((PlayerFlyModeView *)player)->forwardSpeed, step, limit);
    } else {
        ((PlayerFlyModeView *)player)->forwardSpeed =
            Graphu64_DecayToZero(((PlayerFlyModeView *)player)->forwardSpeed, g_playerFlyForwardSpeedDecay);
    }

    value = ((PlayerFlyModeView *)player)->forwardInput;
    if (value != 0.0f) {
        f32 step;
        f32 limit;
        step = value * g_playerFlyStrafeAcceleration;
        if (value < 0.0f) {
            limit = -value * g_playerFlyLeftSpeedScale;
        } else {
            limit = value * g_playerFlyRightSpeedScale;
        }
        ((PlayerFlyModeView *)player)->lateralSpeed =
            Graphu64_IntegrateBoundedValue(((PlayerFlyModeView *)player)->lateralSpeed, step, limit);
    } else {
        ((PlayerFlyModeView *)player)->lateralSpeed =
            Graphu64_DecayToZero(((PlayerFlyModeView *)player)->lateralSpeed, g_playerFlyStrafeSpeedDecay);
    }

    flags = ((PlayerFlyModeView *)player)->motionFlags;
    if (flags & 0x10) {
        ((PlayerFlyBodyView *)bodyActor)->verticalSpeed =
            Graphu64_IntegrateBoundedValue(((PlayerFlyBodyView *)bodyActor)->verticalSpeed, g_playerFlyRiseAcceleration, 71.68f);
    } else if (flags & 0x2020) {
        ((PlayerFlyBodyView *)bodyActor)->verticalSpeed =
            Graphu64_IntegrateBoundedValue(((PlayerFlyBodyView *)bodyActor)->verticalSpeed, g_playerFlyFallAcceleration, 71.68f);
    } else {
        ((PlayerFlyBodyView *)bodyActor)->verticalSpeed =
            Graphu64_DecayToZero(((PlayerFlyBodyView *)bodyActor)->verticalSpeed, g_playerFlyVerticalSpeedDecay);
    }

    {
        f32 angle;
        angle = ((PlayerFlyBodyView *)bodyActor)->yaw;
        angle += (held = g_playerFlyPositiveYawPeriod);
        direction.x = ((PlayerFlyModeView *)player)->forwardSpeed * sinf(angle);
    }
    direction.y = ((PlayerFlyBodyView *)bodyActor)->verticalSpeed;
    direction.z = ((PlayerFlyModeView *)player)->forwardSpeed *
                  cosf(((PlayerFlyBodyView *)bodyActor)->yaw + held);
    held = g_playerFlyNegativeYawPeriod;
    direction.x += ((PlayerFlyModeView *)player)->lateralSpeed *
                   sinf(((PlayerFlyBodyView *)bodyActor)->yaw - held);
    direction.z += ((PlayerFlyModeView *)player)->lateralSpeed *
                   cosf(((PlayerFlyBodyView *)bodyActor)->yaw - held);

    Graphu64_ScaleVector(&direction, &direction, g_frameElapsedTime);
    Graphu64_AddVec3(&((PlayerFlyModeView *)(player))->previousPosition,
                  &((PlayerFlyModeView *)(player))->previousPosition, &direction);
    result = Scene_FindFloorPolygon(&g_world, &((PlayerFlyBodyView *)bodyActor)->position);
    if (result != 0) {
        ((PlayerFlyBodyView *)bodyActor)->model = result;
    }

    if (((PlayerFlyModeView *)player)->action == 1 &&
        (((PlayerFlyModeView *)player)->motionFlags & 0xE000) == 0xE000 &&
        (((PlayerFlyModeView *)player)->inputFlags & 0xE000)) {
        Player_SetPlayerState(player, bodyActor, 2);
        data = ((void *)(((PlayerFlyModeView *)player)->view));
#line 153
        if (data != 0) {
            Camera_PostScreenMessage(&g_frontendScreenStatus, data, &s_flyModeOffText);
        }
    }
}

/* The turn the animation switch sees: a smoothed, capped turn with hysteresis for a PC mouse player, the raw heading change for
   every other player (AI/PLAYER_UPDATEPLAYERCAMERA). */
extern f32 Player_TurnForAnimation(SharedPlayer *player, f32 heading);

void Player_UpdateStandingState(SharedPlayer *player, BodyPlayerUpdateStandingState *body) {
    f32 heading;
    s32 crouching;
    s32 animate;

    Player_UpdateWeaponSwayAndBob(player, body);
    heading = body->heading;
    crouching = 5.12f < player->crouch;
    if (crouching) {
        Player_UpdateViewAngles(player, body, &g_playerGroundViewAngleParameters);
    } else {
        Player_UpdateViewAngles(player, body, &g_playerAirViewAngleParameters);
    }
    heading = body->heading - heading;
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
            } else if (player->animationId == 2 && 21.0f <= player->actor.currentTrack.time) {
                player->animationId = 1;
            } else if ((u32) (player->animationId - 1) >= 2) {
                player->animationId = 1;
            }
        } else if (((char *)(player->character))== &g_playerSpecialAnimationTable) {
#line 199
            if (body->flags & 0xC0000) {
                player->animationId = 2600;
            } else if (0.017453294f < heading) {
                player->animationId = 24102;
            } else if (heading < -0.017453294f) {
                player->animationId = 24101;
            } else {
                player->animationId = 24100;
            }
        } else {
            if (body->flags & 0xC0000) {
                player->animationId = 2600;
            } else if (0.017453294f < heading) {
                player->animationId = 2910;
            } else if (heading < -0.017453294f) {
                player->animationId = 2900;
            } else {
                player->animationId = 1;
            }
        }
    }
}
