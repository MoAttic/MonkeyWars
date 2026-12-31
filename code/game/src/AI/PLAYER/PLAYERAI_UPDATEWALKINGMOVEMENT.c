#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/VECTOR4F.H"
#include "PORT/FLYOVER.H"
#include "AI/PLAYER/PLAYERAI_UPDATEWALKINGMOVEMENT.H"

extern void Graphu64_EaseValueToward(f32 *value, f32 target, f32 rate, f32 frameStep);
extern void Player_UpdateViewAngles(SharedPlayer *,LevelActor *,char *, f32);
extern f32 g_playerWalkingCrouchThreshold,g_playerWalkingCrouchReleaseThreshold,g_playerWalkingJumpDelayLimit,g_playerWalkingStepSpeedThreshold,g_playerWalkingStepInterval,g_playerWalkAnimationSwapTime,g_playerWalkFireFA0Duration,g_playerWalkFire1004Duration,g_playerWalkFire5E5BDuration,g_playerWalkFire5E56Duration,g_playerWalkFire5E5CDuration,g_playerWalkFire5E57Duration,g_playerWalkFire5E59Duration,g_playerWalkFire5E54Duration,g_playerWalkFire5E5ADuration,g_playerWalkFire5E55Duration;
/* Tells whether a walk ends. The cartridge swaps the walk and the stand on every step of a flyover. Each swap starts the
 * clip again, so at a higher step rate no one would be seen to run. The walk stays instead. */
static bool walk_ends(const SharedPlayer *player) {
    const bool still = player->movementSpeed == 0.0f && player->sideSpeed == 0.0f;
    return still && !Player_FlyoverRunsInPlace(player);
}

/* Whether a walking player jumps in this step: the button is held on a body that can jump, out of water and not zoomed
 * in, and the last jump is far enough back. */
static bool starts_jump(const SharedPlayer *player, const LevelActor *body) {
    if (player->zoomed != 0 || player->jumpDelay > g_playerWalkingJumpDelayLimit || ((u32)body->motionState & 0xC0000u)) {
        return false;
    }
    return ((u32)((struct Model *)(body->definition))->flags & 2u) && ((u32)player->actionFlags & 0x10u) && (player->jumpCooldown <= 0.0f);
}

/* Counts the time to the next step sound of a player on the ground and starts it over when the player is fast enough. */
static void count_step_time(SharedPlayer *player, const LevelActor *body, f32 frameStep) {
    f32 elapsedStepTime;
    if ((((u32)body->motionState & 0x5000u) != 0x4000u) || (player->onGround == 0)) {
        return;
    }
    elapsedStepTime = player->soundTime + frameStep;
    player->soundTime = elapsedStepTime;
    if ((player->verticalSpeed > g_playerWalkingStepSpeedThreshold) && (g_playerWalkingStepInterval <= elapsedStepTime)) {
        player->soundTime = (f32) (elapsedStepTime - g_playerWalkingStepInterval);
    }
}

/* The walks of one direction. A character with the special table takes over its walk only once a turn into it is done:
 * one of the count from 24150 lasts turnEnd and the one of 24158 lasts landingEnd. */
typedef struct WalkSet {
    s32 plain;
    s32 special;
    u32 turns;
    f32 turnEnd;
    f32 landingEnd;
} WalkSet;

/* Picks the walks for the way a player moves most. */
static WalkSet walk_set(const SharedPlayer *player) {
    f32 forward = player->movementSpeed;
    f32 sideways = player->sideSpeed;
    if (forward < 0.0f) {
        forward = -forward;
    }
    if (sideways < 0.0f) {
        sideways = -sideways;
    }
    if (forward < sideways) {
        if (player->sideSpeed < 0.0f) {
            return (WalkSet){2050, 24107, 7U, g_playerWalkFire5E5BDuration, g_playerWalkFire5E56Duration};
        }
        return (WalkSet){2060, 24108, 7U, g_playerWalkFire5E5CDuration, g_playerWalkFire5E57Duration};
    }
    if (player->movementSpeed >= 0.0f) {
        return (WalkSet){2010, 24105, 9U, g_playerWalkFire5E59Duration, g_playerWalkFire5E54Duration};
    }
    return (WalkSet){2015, 24106, 7U, g_playerWalkFire5E5ADuration, g_playerWalkFire5E55Duration};
}

/* Starts the walk of the way a player moves. */
static void start_walk(SharedPlayer *player) {
    const WalkSet set = walk_set(player);
    const s32 current = player->animationId;
    if ((char *)(player->character) != (char *)&g_playerSpecialAnimationTable) {
        player->animationId = set.plain;
        return;
    }
    if ((u32)(current - 24150) < set.turns) {
        if (!(player->actor.currentTrack.time >= set.turnEnd)) return;
    } else if (current == 24158) {
        if (!(player->actor.currentTrack.time >= set.landingEnd)) return;
    }
    player->animationId = set.special;
}

/* Whether a model of the first special kind still plays one of its two shots. */
static bool plays_shot(const SharedPlayer *player) {
    const bool first = player->animationId == 4000 && player->actor.currentTrack.time < g_playerWalkFireFA0Duration;
    const bool second = player->animationId == 4100 && player->actor.currentTrack.time < g_playerWalkFire1004Duration;
    return first || second;
}

/* Picks the animation of a player that walks, swims or wears a special model. */
static void animate_walk(SharedPlayer *player, const LevelActor *body) {
    const u16 kind = player->actor.type;
    if (kind == g_playerSpecialModelIds[2]) {
        if (player->animationId == 2010 && player->actor.currentTrack.time >= g_playerWalkAnimationSwapTime) player->animationId = 2011; else player->animationId = 2010;
        return;
    }
    if (kind == g_playerSpecialModelIds[0] && plays_shot(player)) {
        return;
    }
    if ((u32)body->motionState & 0xC0000u) {
        if (player->movementSpeed >= 0.0f) player->animationId = 2610;
        else player->animationId = 2615;
        return;
    }
    start_walk(player);
}

/* State callbacks receive an opaque actor context. */
void Playerai_UpdateWalkingMovement(struct SharedPlayer *playerContext, struct LevelActor *bodyContext, f32 frameStep) {
    SharedPlayer *player = playerContext;
    LevelActor *body = bodyContext;

    Player_EaseOwnerHeightEffect(playerContext, frameStep);
    Graphu64_EaseValueToward(&player->strideRoll, 0.0f, 0.25f, frameStep);
    if (player->crouch > g_playerWalkingCrouchThreshold) {
        Player_UpdateViewAngles(player, body, &g_playerGroundViewAngleParameters, frameStep);
    } else {
        Player_UpdateViewAngles(player, body, &g_playerAirViewAngleParameters, frameStep);
    }
    if (player->crouch > g_playerWalkingCrouchReleaseThreshold) {
        Player_UpdateGroundThrustAndBoost(player, body, &g_playerGroundMovementParameters, frameStep);
    } else {
        Player_UpdateGroundThrustAndBoost(player, body, &g_playerJumpMovementParameters, frameStep);
    }
    if (starts_jump(player, body)) {
        Player_SetPlayerState(player, body, 5);
        return;
    }
    if (walk_ends(player)) {
        Player_SetPlayerState(player, body, 2);
    }
    count_step_time(player, body, frameStep);
    animate_walk(player, body);
}
