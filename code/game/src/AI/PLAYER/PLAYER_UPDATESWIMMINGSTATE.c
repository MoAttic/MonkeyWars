#include "PORT/GAME_AUDIO.H"
#include "PORT/MATCH_ROLES.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include <math.h>
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "TYPES.H"
#include "COMMON/MULTIPLAYEROPTIONS.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/GAMEPLAY_MOVEMENT.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "DATA/PLAYER_SWIMMING/PLAYER_SWIMMING_SOUND_IDS.H"
#include "WEAPONS/G_PLAYERSWIMCONSTANTS.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "AI/PLAYER/PLAYER_UPDATESWIMMINGSTATE.H"

s32 InstHdr_GetActorMotionState(void *);
extern void Graphu64_EaseValueToward(f32 *value, f32 target, f32 rate, f32 frameStep);

/* A player who left the wall falls, set back from it when nothing else holds them. */
static void let_go_of_wall(SharedPlayer *player, SharedPlayer *body) {
    player->pitch = 0.0f;
    player->turnAccumulator = 0.0f;
    if (InstHdr_GetActorMotionState(body) == 0) {
        const f32 detachDistance = g_playerSwimConstants[0];
        player->movementPosition.x -= sinf(body->actor.yaw) * detachDistance;
        player->movementPosition.z -= cosf(body->actor.yaw) * detachDistance;
    }
    Player_SetPlayerState(player, body, 5);
}

/* Turns and tilts the view of a climbing player by the pad. */
static void look_around(SharedPlayer *player, f32 frameStep) {
    const f32 stick = player->stick;

    if ((g_playerClimbTurnZero < stick) || (stick < g_playerClimbTurnZero)) {
        player->turnAccumulator += stick * (g_playerClimbTurnInputScale * Game_StepScale(g_frameElapsedTime));
    }
    if (g_playerClimbTurnMaximum < player->turnAccumulator) {
        player->turnAccumulator = g_playerClimbTurnMaximum;
    } else if (player->turnAccumulator < g_playerClimbTurnMinimum) {
        player->turnAccumulator = g_playerClimbTurnMinimum;
    }
    Graphu64_EaseValueToward(&player->kickPitch, player->turnAccumulator * g_playerClimbYawSwayScale, 0.5f, frameStep);
    f32 targetPitch = -player->pitchInput * g_playerClimbPitchInputScale;
    if (targetPitch < g_playerClimbPitchMinimum) {
        targetPitch = g_playerClimbPitchMinimum;
    } else if (g_playerClimbPitchMaximum < targetPitch) {
        targetPitch = g_playerClimbPitchMaximum;
    }
    Graphu64_EaseValueToward(&player->pitch, targetPitch * g_playerClimbPitchScale, 0.0625f, frameStep);
}

static bool jumps_off_wall(const SharedPlayer *player, const SharedPlayer *body) {
    if (player->zoomed != 0 || player->jumpDelay > g_playerClimbJumpDelayLimit) {
        return false;
    }
    if ((u32)body->actor.motionState & 0xC0000u) {
        return false;
    }
    const bool able = ((u32)((const struct Model *)(body->actor.definition))->flags & 2u) != 0U;
    return able && ((u32)player->actionFlags & 0x10u) && (player->jumpCooldown <= 0.0f);
}

/* Turns the body to where the player looks and pushes it off the wall that way. */
static void leap_off_wall(SharedPlayer *player, SharedPlayer *body) {
    body->actor.yaw += player->kickPitch;
    if (g_playerClimbJumpPositiveWrapThreshold <= player->kickPitch) {
        body->actor.yaw += g_playerClimbJumpPositiveYawPeriod;
    } else if (player->kickPitch <= g_playerClimbJumpNegativeWrapThreshold) {
        body->actor.yaw -= g_playerClimbJumpNegativeYawPeriod;
    }
    const f32 offset = g_playerClimbJumpHeadingOffset;
    body->actor.position1.x += sinf(body->actor.yaw + offset) * g_playerClimbJumpDisplacementScale;
    body->actor.position1.z += cosf(body->actor.yaw + offset) * g_playerClimbJumpDisplacementScale;
    if (g_playerClimbReleasePositiveWrapThreshold <= player->kickPitch) {
        body->actor.yaw += g_playerClimbReleasePositiveYawPeriod;
    } else if (player->kickPitch <= g_playerClimbReleaseNegativeWrapThreshold) {
        body->actor.yaw -= g_playerClimbReleaseNegativeYawPeriod;
    }
    player->kickPitch = 0.0f;
    player->turnAccumulator = 0.0f;
}

/* The speed along one axis of the wall: driven toward a limit while pushed, else falling off. */
static f32 climb_speed(f32 speed, bool pushed, f32 input, f32 step, f32 reverseScale, f32 forwardScale, f32 decay,
                       f32 frameStep) {
    if (!pushed) {
        return Graphu64_DecayToZero(speed, decay, frameStep);
    }
    const f32 limit = input < 0.0f ? -input * reverseScale : input * forwardScale;
    return Graphu64_IntegrateBoundedValue(speed, input * step, limit, frameStep);
}

/* The sound of one pull, by what the wall is made of. */
static void play_climb_sound(const SharedPlayer *player, const SharedPlayer *body) {
    const u32 surface = (u32)player->actor.motionState;
    s32 entry = player->slot;

    if (surface & 0x200u) {
        entry = PLAYER_CLIMB_STEP_SOUND_ENTRY;
    } else if (surface & 0x400u) {
        entry = PLAYER_CLIMB_RELEASE_SOUND_ENTRY;
    } else if (surface & 0x800u) {
        entry = PLAYER_CLIMB_JUMP_SOUND_ENTRY;
    }
    G_SoundAt((uint32_t)strideSound(entry), body->actor.position0, -1);
}

/* Counts the pulls of a climbing player. A still player starts over on the other hand. */
static void count_pull(SharedPlayer *player, const SharedPlayer *body, f32 previousClimbSpeed) {
    if ((player->movementSpeed == 0.0f) && (player->sideSpeed == 0.0f)) {
        player->stateTime = 0.0f;
        if (previousClimbSpeed != 0.0f) {
            player->strideSign = -player->strideSign;
        }
        return;
    }
    const f32 strideTime = player->stateTime;
    if (!(g_playerClimbStridePeriod < strideTime)) {
        return;
    }
    player->strideSign = -player->strideSign;
    player->stateTime = strideTime - g_playerClimbStridePeriod;
    player->movementSpeed *= g_playerClimbSpeedDamping;
    player->sideSpeed *= g_playerClimbSpeedDamping;
    if ((g_gameSettings.local != 0) && !G_IsMonkey(player->record)) {
        play_climb_sound(player, body);
    }
}

static void move_on_wall(SharedPlayer *player, const SharedPlayer *body, f32 frameStep) {
    const f32 heading = g_playerClimbStrafeHeadingOffset;
    const f32 sine = sinf(body->actor.yaw - heading);
    const f32 cosine = cosf(body->actor.yaw - heading);

    player->movementPosition.x += sine * player->sideSpeed * player->movementTimeScale;
    player->movementPosition.z += cosine * player->sideSpeed * player->movementTimeScale;
    player->movementPosition.y += player->movementSpeed * (frameStep * k_playerSwimmingVerticalMotionScale);
}

static void animate_climb(SharedPlayer *player) {
    if (player->actor.type == g_fragTagModelId) {
        player->animationId = 2630;
        return;
    }
    const bool special = player->character == g_playerSpecialAnimationTable;
    if (player->movementSpeed > 0.0f) {
        player->animationId = special ? 24104 : 2630;
    } else {
        player->animationId = special ? 24103 : 2620;
    }
}

/* Updates swimming turn, pitch, stride motion, sounds, and animation. */
void Player_UpdateSwimmingState(SharedPlayer *player, struct LevelActor *bodyActor, f32 frameStep) {
    SharedPlayer *body = (SharedPlayer *)bodyActor;

    if (!((u32)body->actor.motionState & 0x100u)) {
        let_go_of_wall(player, body);
        return;
    }
    look_around(player, frameStep);
    if (jumps_off_wall(player, body)) {
        Player_SetPlayerState(player, body, 5);
        leap_off_wall(player, body);
        return;
    }
    const f32 strideRoll = player->strideSign * player->movementSpeed * sinf(player->stateTime * g_playerClimbStrideFrequency);
    const f32 climbInput = player->liftInput;
    const bool climbing = climbInput > 0.0f || climbInput < 0.0f;
    if (climbing) {
        Graphu64_EaseValueToward(&player->strideRoll, strideRoll, 0.25f, frameStep);
    } else {
        Graphu64_EaseValueToward(&player->strideRoll, 0.0f, 0.9f, frameStep);
    }
    const f32 previousClimbSpeed = player->movementSpeed;
    player->movementSpeed = climb_speed(player->movementSpeed, climbing, climbInput, g_playerClimbAcceleration,
                                        g_playerClimbReverseSpeedScale, g_playerClimbForwardSpeedScale,
                                        g_playerClimbForwardSpeedDecay, frameStep);
    player->sideSpeed = climb_speed(player->sideSpeed, player->strafe != 0.0f, player->strafe,
                                    g_playerClimbStrafeAcceleration, g_playerClimbLeftSpeedScale,
                                    g_playerClimbRightSpeedScale, g_playerClimbStrafeSpeedDecay, frameStep);
    count_pull(player, body, previousClimbSpeed);
    move_on_wall(player, body, frameStep);
    animate_climb(player);
}
