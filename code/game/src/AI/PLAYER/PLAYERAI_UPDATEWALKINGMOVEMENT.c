#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/VECTOR4F.H"
#include "PORT/FLYOVER.H"

extern void Graphu64_EaseValueToward(f32 *value, f32 target, f32 rate, f32 frameStep);
extern void Player_UpdateViewAngles(SharedPlayer *,LevelActor *,char *, f32);
extern f32 g_playerWalkingCrouchThreshold,g_playerWalkingCrouchReleaseThreshold,g_playerWalkingJumpDelayLimit,g_playerWalkingStepSpeedThreshold,g_playerWalkingStepInterval,g_playerWalkAnimationSwapTime,g_playerWalkFireFA0Duration,g_playerWalkFire1004Duration,g_playerWalkFire5E5BDuration,g_playerWalkFire5E56Duration,g_playerWalkFire5E5CDuration,g_playerWalkFire5E57Duration,g_playerWalkFire5E59Duration,g_playerWalkFire5E54Duration,g_playerWalkFire5E5ADuration,g_playerWalkFire5E55Duration;
/* Tells whether a walk ends. The cartridge swaps the walk and the stand on every step of a flyover. Each swap starts the
 * clip again, so at a higher step rate no one would be seen to run. The walk stays instead. */
static bool walk_ends(const SharedPlayer *player) {
    const bool still = player->movementSpeed == 0.0f && player->sideSpeed == 0.0f;
    return still && !Player_FlyoverRunsInPlace(player);
}

/* State callbacks receive an opaque actor context. */
void Playerai_UpdateWalkingMovement(struct SharedPlayer *playerContext, struct LevelActor *bodyContext, f32 frameStep) {
    SharedPlayer *player = playerContext;
    LevelActor *body = bodyContext;
    f32 strafeSpeed;
    f32 elapsedStepTime;
    f32 forwardSpeedMagnitude;
    s32 currentFireAnimation;
    s32 leftStrafeAnimation;
    s32 rightStrafeAnimation;
    s32 forwardAnimation;
    s32 backwardAnimation;
    s32 crouchingView;
    s32 crouchingMovement;
    s32 jumpStarted;
    s32 animationChoice;
    char *primaryFireMode;
    char *secondaryFireMode;
    u16 kind;
    s32 nextAnimation;

    Player_EaseOwnerHeightEffect(playerContext, frameStep);
    Graphu64_EaseValueToward(&player->strideRoll, 0.0f, 0.25f, frameStep);
    crouchingView = 1;
    if (!(player->crouch > g_playerWalkingCrouchThreshold)) {
        crouchingView = 0;
    }
    if (crouchingView != 0) {
        Player_UpdateViewAngles(player, body, &g_playerGroundViewAngleParameters, frameStep);
    } else {
        Player_UpdateViewAngles(player, body, &g_playerAirViewAngleParameters, frameStep);
    }
    crouchingMovement = 1;
    if (!(player->crouch > g_playerWalkingCrouchReleaseThreshold)) {
        crouchingMovement = 0;
    }
    if (crouchingMovement != 0) {
        Player_UpdateGroundThrustAndBoost(player, body, &g_playerGroundMovementParameters, frameStep);
    } else {
        Player_UpdateGroundThrustAndBoost(player, body, &g_playerJumpMovementParameters, frameStep);
    }
    if ((player->zoomed == 0) && !(player->jumpDelay > g_playerWalkingJumpDelayLimit) && !((u32)body->motionState & 0xC0000u) && ((u32)((struct Model *)(body->definition))->flags & 2u) && ((u32)player->actionFlags & 0x10u) && (player->jumpCooldown <= 0.0f)) { Player_SetPlayerState(player, body, 5); jumpStarted = 1; } else jumpStarted = 0;
    if (jumpStarted == 0) {
        if (walk_ends(player)) {
            Player_SetPlayerState(player, body, 2);
        }
        if ((((u32)body->motionState & 0x5000u) == 0x4000u) && (player->onGround != 0)) {
            elapsedStepTime = player->soundTime + frameStep;
            player->soundTime = elapsedStepTime;
            if ((player->verticalSpeed > g_playerWalkingStepSpeedThreshold) && (g_playerWalkingStepInterval <= elapsedStepTime)) {
                player->soundTime = (f32) (elapsedStepTime - g_playerWalkingStepInterval);
            }
        }
        kind = player->actor.type;
        if (kind == g_playerSpecialModelIds[2]) {
            if (player->animationId == 2010 && player->actor.currentTrack.time >= g_playerWalkAnimationSwapTime) player->animationId = 2011; else player->animationId = 2010;
            return;
        }
        if (kind == g_playerSpecialModelIds[0]) {
            currentFireAnimation = player->animationId;
            if (currentFireAnimation == 4000 && player->actor.currentTrack.time < g_playerWalkFireFA0Duration) return;
            if (currentFireAnimation == 4100 && player->actor.currentTrack.time < g_playerWalkFire1004Duration) return;
        }
        if ((u32)body->motionState & 0xC0000u) {
            if (player->movementSpeed >= 0.0f) player->animationId = 2610;
            else player->animationId = 2615;
            return;
        }
        forwardSpeedMagnitude = player->movementSpeed;
        if (forwardSpeedMagnitude < 0.0f) forwardSpeedMagnitude = -forwardSpeedMagnitude;
        strafeSpeed = player->sideSpeed;
        if (strafeSpeed < 0.0f) {
            if (forwardSpeedMagnitude < -strafeSpeed) goto sideways;
            goto forward;
        }
        if (forwardSpeedMagnitude < strafeSpeed) {
sideways:
            if (player->sideSpeed < 0.0f) {
                if (((char *)(player->character))!= &g_playerSpecialAnimationTable) { player->animationId = 2050; return; }
#line 90
                leftStrafeAnimation = player->animationId;
                if ((u32)(leftStrafeAnimation - 24150) < 7U) {
                    if (player->actor.currentTrack.time >= g_playerWalkFire5E5BDuration) player->animationId = 24107;
                    return;
                }
                if (leftStrafeAnimation == 24158) {
                    if (player->actor.currentTrack.time >= g_playerWalkFire5E56Duration) player->animationId = 24107;
                    return;
                }
                player->animationId = 24107;
            } else {
                if (((char *)(player->character))!= &g_playerSpecialAnimationTable) { player->animationId = 2060; return; }
#line 102
                rightStrafeAnimation = player->animationId;
                if ((u32)(rightStrafeAnimation - 24150) < 7U) {
                    if (player->actor.currentTrack.time >= g_playerWalkFire5E5CDuration) player->animationId = 24108;
                    return;
                }
                if (rightStrafeAnimation == 24158) {
                    if (player->actor.currentTrack.time >= g_playerWalkFire5E57Duration) player->animationId = 24108;
                    return;
                }
                player->animationId = 24108;
            }
        } else {
forward:
            if (player->movementSpeed >= 0.0f) {
                if (((char *)(player->character))!= &g_playerSpecialAnimationTable) { player->animationId = 2010; return; }
#line 117
                forwardAnimation = player->animationId;
                if ((u32)(forwardAnimation - 24150) < 9U) {
                    if (player->actor.currentTrack.time >= g_playerWalkFire5E59Duration) player->animationId = 24105;
                    return;
                }
                if (forwardAnimation == 24158) {
                    if (player->actor.currentTrack.time >= g_playerWalkFire5E54Duration) player->animationId = 24105;
                    return;
                }
                player->animationId = 24105;
            } else {
                if (((char *)(player->character))!= &g_playerSpecialAnimationTable) { player->animationId = 2015; return; }
#line 129
                backwardAnimation = player->animationId;
                if ((u32)(backwardAnimation - 24150) < 7U) {
                    if (player->actor.currentTrack.time >= g_playerWalkFire5E5ADuration) player->animationId = 24106;
                    return;
                }
                nextAnimation = 24158;
                if (backwardAnimation != nextAnimation) {
                    nextAnimation = 24106;
                    player->animationId = nextAnimation;
                } else {
                    nextAnimation = 24106;
                    if (player->actor.currentTrack.time >= g_playerWalkFire5E55Duration) player->animationId = nextAnimation;
                }
            }
        }
    }
}
