#include "PORT/GAME_AUDIO.H"
#include <math.h>
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "TYPES.H"

/* Runs a player's wading state for its body: sets the movement mode at 0x650 to 9 when still and 10
   when moving, settles the roll kick at 0x72C, turns the view and moves the body through Player_UpdateViewAngles
   and Player_UpdateGroundThrustAndBoost with tunings g_playerAirViewAngleParameters and g_playerClimbMovementParameters, and leaves the state (clearing the strokes
   at 0x938, release mode 3) once the body loses surface flag 0x2000; otherwise looking down past 40
   degrees while lifting at 0x6A8 lowers the eye height at 0x6EC and sets flag 0x100000 of g_globalGameplayFlags
   (cleared otherwise), the weapon sways on three sine waves of the state time at 0x658, a jump input
   0x10 in shallow enough ground that allows it releases the player into mode 5, and otherwise the
   animation at 0x86C follows the vertical speed and a moving player plays the tuning's step sound
   whenever the step timer at 0x11C4 passes 11.25. Adapted from Player_UpdateFloatingState with the jump check as
   an inline function and the g_globalGameplayFlags flags read as an array. */










extern s32 g_globalGameplayFlags[];
extern void Graphu64_EaseValueToward(f32 *value, f32 target, f32 rate);
extern void Player_UpdateViewAngles(SharedPlayer *, BodyPlayerUpdateWadingState *, char *);

extern void TeamSelect_EmptyWeaponWheelHook(void);
/* The body holds its x, y and z as three f32 bit words: the callee takes them as one CVector3 in XMM registers. */
static CVector3 soundPositionFromWords(const s32 *words) {
    CVector3 position;
    __builtin_memcpy(&position, words, sizeof(position));
    return position;
}
#line 33

static inline s32 try_jump(SharedPlayer *player, BodyPlayerUpdateWadingState *body) {
    if (player->zoomed == 0 && !(11.25f < player->jumpDelay) && !(body->flags & 0xC0000)
        && (((LinkedWorldFlagsView *)(body->surface))->flags & 2) && (player->actionFlags & 0x10) && player->jumpCooldown <= 0.0f) {
#line 37
        Player_SetPlayerState(player, body, 5);
        return 1;
    }
    return 0;
}

void Player_UpdateWadingState(SharedPlayer *player, BodyPlayerUpdateWadingState *body) {
    s32 idle;

    if (player->verticalSpeed == 0.0f) {
        player->actionState = 9;
    } else {
        player->actionState = 10;
    }
    Graphu64_EaseValueToward(&player->strideRoll, 0.0f, 0.25f);
    Player_UpdateViewAngles(player, body, &g_playerAirViewAngleParameters);
    Player_UpdateGroundThrustAndBoost(player, body, &g_playerClimbMovementParameters);
    if (!(body->flags & 0x2000)) {
        TeamSelect_EmptyWeaponWheelHook();
        Player_SetPlayerState(player, body, 3);
        return;
    }
    if (player->pitch * 57.295776f < -40.0f && player->liftInput > 0.0f) {
        player->movementPosition.y -= 10.24f;
        g_globalGameplayFlags[0] |= 0x100000;
    } else {
        g_globalGameplayFlags[0] &= ~0x100000;
    }
    player->sway[0] = sinf(player->stateTime * 0.06981318f) * 0.043633237f;
    player->sway[1] = sinf(player->stateTime * 0.08726647496f) * 0.043633237f;
    player->sway[2] = sinf(player->stateTime * 0.10471976548f) * 0.043633237f;
    if (!try_jump(player, body)) {
        idle = 0;
        if (player->animationId == 4420) {
            idle = player->actor.currentTrack.blending == 0;
        }
        if (player->actor.type == g_fragTagModelId) {
            player->animationId = 2210;
        } else if (!idle) {
            if (1.024f <= player->movementSpeed) {
                player->animationId = 2210;
            } else if (player->movementSpeed <= -1.024f) {
                player->animationId = 2215;
            } else {
                player->animationId = 20;
            }
        }
        player->soundTime += g_frameElapsedTime;
        if (5.12f < player->verticalSpeed && 11.25f < player->soundTime) {
            player->soundTime = 0.0f;
            G_SoundAt(g_playerClimbMovementParameters.strokeSound, soundPositionFromWords(&body->x), -1);
#line 88
        }
    }
}
