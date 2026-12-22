#include "PORT/GAME_AUDIO.H"
#include <math.h>
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "TYPES.H"

/* Runs a player's floating movement state for its body: sets the movement mode at 0x650 to 11 when
   still and 12 when moving (speed at 0x6C8), turns the view through Player_UpdateViewAngles with tuning
   g_playerSwimViewAngleParameters, sways the weapon on three sine waves of the state time at 0x658, moves the body through
   Player_UpdateFlyingThrustAndBoost with tuning g_playerSwimMovementParameters, and once the state time passes 2 without the body's flag
   0x1000 it ends the state: clears the strokes at 0x938 and the body's 0x20, plays sound 0x2DE, clears
   0x840 and hands the player to Player_SetPlayerState (mode 2 when body flags 3 are set, else 10); it then
   picks the animation at 0x86C from the vertical speed at 0x6C0 (kept while idle animation 0x1144
   plays) and, while moving faster than 5.12, plays the tuning's stroke sound and sound 0x2E0 whenever
   the sound timer at 0x11C4 passes 45, restarting it at a random value below 15. */








extern void Player_UpdateViewAngles(SharedPlayer *, BodyPlayerUpdateFloatingState *, char *);

extern void Player_UpdateFlyingThrustAndBoost(SharedPlayer *, BodyPlayerUpdateFloatingState *, Tuning *);
extern void TeamSelect_EmptyWeaponWheelHook(void);
/* The body holds its x, y and z as three f32 bit words: the callee takes them as one CVector3 in XMM registers. */
static CVector3 soundPositionFromWords(const s32 *words) {
    CVector3 position;
    __builtin_memcpy(&position, words, sizeof(position));
    return position;
}
#line 29


void Player_UpdateFloatingState(SharedPlayer *player, BodyPlayerUpdateFloatingState *body) {
    s32 idle;

    if (player->verticalSpeed == 0.0f) {
        player->actionState = 11;
    } else {
        player->actionState = 12;
    }
    Player_UpdateViewAngles(player, body, &g_playerSwimViewAngleParameters);
    player->sway[0] = 2.0f * sinf(player->stateTime * 0.06981318f) * 0.017453294f;
    player->sway[1] = 2.0f * sinf(player->stateTime * 0.08726647496f) * 0.017453294f;
    player->sway[2] = 2.0f * sinf(player->stateTime * 0.10471976548f) * 0.017453294f;
    Player_UpdateFlyingThrustAndBoost(player, body, &g_playerSwimMovementParameters);
    if (!(body->flags & 0x1000) && 2.0f < player->stateTime) {
        TeamSelect_EmptyWeaponWheelHook();
        body->stroke = 0;
        G_SoundAt(734, soundPositionFromWords(&body->x), -1);
#line 48
        player->surfaced = 0;
        if (body->flags & 3) {
            Player_SetPlayerState(player, body, 2);
        } else {
            Player_SetPlayerState(player, body, 10);
        }
    }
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
    if (5.12f < player->verticalSpeed && 45.0f < player->soundTime) {
        player->soundTime = Graphu64_RandomFloat(15.0f);
        G_SoundAt(g_playerSwimMovementParameters.strokeSound, soundPositionFromWords(&body->x), -1);
        G_SoundAt(736, soundPositionFromWords(&body->x), -1);
#line 75
    }
}
