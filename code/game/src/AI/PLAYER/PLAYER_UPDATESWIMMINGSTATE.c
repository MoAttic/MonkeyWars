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
/* Updates swimming turn, pitch, stride motion, sounds, and animation. */
void Player_UpdateSwimmingState(SharedPlayer *player, struct LevelActor *bodyActor, f32 frameStep) {
    SharedPlayer *body = (SharedPlayer *)bodyActor;
    Shared_Game *game;
    f32 detachDistance;
    f32 jumpHeadingOffset;
    f32 previousClimbSpeed;
    f32 strafeHeadingOffset;
    f32 motionSine;
    f32 motionIntermediate;
    f32 jumpedHeading;
    f32 releaseTurn;
    f32 movementHeading;
    f32 jumpTurn;
    f32 strideRoll;
    f32 climbInput;
    f32 strafeInput;
    f32 rollInput;
    f32 strideTime;
    f32 climbAcceleration;
    f32 strafeAcceleration;
    f32 pitchLimit;
    f32 adjustedJumpHeading;
    f32 climbSpeedLimit;
    f32 strafeSpeedLimit;
    f32 turnLimit;
    f32 targetPitch;
    s32 surfaceFlagsOrActorKind;
    s32 jumpStarted;
    s32 descending;
    f32 *eyex;
    f32 *eyey;
    f32 *eyez;
    s32 actorKindOrAnimation;
    s32 ascending;

    if (!((u32)body->actor.motionState & 0x100u)) {
        player->pitch = 0.0f;
        player->turnAccumulator = 0.0f;
        if (InstHdr_GetActorMotionState(body) == 0) {
            detachDistance = g_playerSwimConstants[0];
            player->movementPosition.x -= sinf(body->actor.yaw) * detachDistance;
            player->movementPosition.z -= cosf(body->actor.yaw) * detachDistance;
        }
        Player_SetPlayerState(player, body, 5);
        return;
    }
    motionIntermediate = player->stick;
    if ((g_playerClimbTurnZero < motionIntermediate) || (motionIntermediate < g_playerClimbTurnZero)) {
        player->turnAccumulator += motionIntermediate * (g_playerClimbTurnInputScale * Game_StepScale(g_frameElapsedTime));
    }
    motionIntermediate = player->turnAccumulator;
    turnLimit = g_playerClimbTurnMaximum;
    if (turnLimit < motionIntermediate) player->turnAccumulator = turnLimit;
    else if (motionIntermediate < g_playerClimbTurnMinimum) player->turnAccumulator=g_playerClimbTurnMinimum;
    Graphu64_EaseValueToward(&player->kickPitch, player->turnAccumulator * g_playerClimbYawSwayScale, 0.5f, frameStep);
    targetPitch = -player->pitchInput * g_playerClimbPitchInputScale;
    pitchLimit = g_playerClimbPitchMinimum;
    if (targetPitch < pitchLimit) {
        targetPitch = pitchLimit;
    } else if (g_playerClimbPitchMaximum < targetPitch) {
        targetPitch = g_playerClimbPitchMaximum;
    }
    Graphu64_EaseValueToward(&player->pitch, targetPitch * g_playerClimbPitchScale, 0.0625f, frameStep);
    if ((player->zoomed == 0) && !(player->jumpDelay > g_playerClimbJumpDelayLimit) && !((u32)body->actor.motionState & 0xC0000u) && ((u32)((struct Model *)(body->actor.definition))->flags & 2u) && ((u32)player->actionFlags & 0x10u) && (player->jumpCooldown <= 0.0f)) { Player_SetPlayerState(player, body, 5); jumpStarted = 1; } else jumpStarted = 0;
#line 76
    if (jumpStarted != 0) {
        jumpedHeading = body->actor.yaw + player->kickPitch;
        body->actor.yaw = jumpedHeading;
        jumpTurn = player->kickPitch;
        if (g_playerClimbJumpPositiveWrapThreshold <= jumpTurn) {
            adjustedJumpHeading = jumpedHeading + g_playerClimbJumpPositiveYawPeriod;
            goto block_25;
        }
        if (jumpTurn <= g_playerClimbJumpNegativeWrapThreshold) {
            adjustedJumpHeading = jumpedHeading - g_playerClimbJumpNegativeYawPeriod;
block_25:
            body->actor.yaw = adjustedJumpHeading;
        }
        movementHeading = body->actor.yaw;
        jumpHeadingOffset = g_playerClimbJumpHeadingOffset;
        motionSine = sinf(movementHeading + jumpHeadingOffset);
        motionIntermediate = cosf(body->actor.yaw + jumpHeadingOffset);
        body->actor.position1.x += motionSine * g_playerClimbJumpDisplacementScale;
        body->actor.position1.z += motionIntermediate * g_playerClimbJumpDisplacementScale;
        releaseTurn = player->kickPitch;
        if (g_playerClimbReleasePositiveWrapThreshold <= releaseTurn) {
            body->actor.yaw += g_playerClimbReleasePositiveYawPeriod;
        } else if (releaseTurn <= g_playerClimbReleaseNegativeWrapThreshold) {
            body->actor.yaw -= g_playerClimbReleaseNegativeYawPeriod;
        }
        player->kickPitch = 0.0f;
        player->turnAccumulator = 0.0f;
        return;
    }
    strideRoll = player->strideSign * player->movementSpeed * sinf(player->stateTime * g_playerClimbStrideFrequency);
    rollInput = player->liftInput;
    if (rollInput > 0.0f || rollInput < 0.0f)
        Graphu64_EaseValueToward(&player->strideRoll, strideRoll, 0.25f, frameStep);
    else Graphu64_EaseValueToward(&player->strideRoll, 0.0f, 0.9f, frameStep);
    climbInput = player->liftInput;
    ascending = climbInput > 0.0f;
    descending = climbInput < 0.0f;
    previousClimbSpeed = player->movementSpeed;
    if ((ascending != 0) || (descending != 0)) {
        climbAcceleration = climbInput * g_playerClimbAcceleration;
        if (climbInput < 0.0f) {
            climbSpeedLimit = -climbInput * g_playerClimbReverseSpeedScale;
        } else {
            climbSpeedLimit = climbInput * g_playerClimbForwardSpeedScale;
        }
        player->movementSpeed = Graphu64_IntegrateBoundedValue(player->movementSpeed, climbAcceleration, climbSpeedLimit, frameStep);
    } else {
        player->movementSpeed = Graphu64_DecayToZero(previousClimbSpeed, g_playerClimbForwardSpeedDecay, frameStep);
    }
    strafeInput = player->strafe;
    if (strafeInput != 0.0f) {
        strafeAcceleration = strafeInput * g_playerClimbStrafeAcceleration;
        if (strafeInput < 0.0f) {
            strafeSpeedLimit = -strafeInput * g_playerClimbLeftSpeedScale;
        } else {
            strafeSpeedLimit = strafeInput * g_playerClimbRightSpeedScale;
        }
        player->sideSpeed = Graphu64_IntegrateBoundedValue(player->sideSpeed, strafeAcceleration, strafeSpeedLimit, frameStep);
    } else {
        player->sideSpeed = Graphu64_DecayToZero(player->sideSpeed, g_playerClimbStrafeSpeedDecay, frameStep);
    }
    if ((player->movementSpeed == 0.0f) && (player->sideSpeed == 0.0f)) {
        player->stateTime = 0.0f;
        if (previousClimbSpeed != 0.0f) {
            player->strideSign = -player->strideSign;
        }
    } else {
        strideTime = player->stateTime;
        if (g_playerClimbStridePeriod < strideTime) {
            player->strideSign = -player->strideSign;
            player->stateTime = strideTime - g_playerClimbStridePeriod;
            player->movementSpeed *= g_playerClimbSpeedDamping;
            player->sideSpeed *= g_playerClimbSpeedDamping;
            game = &g_gameSettings;
            if ((game->local != 0) && !G_IsMonkey(player->record)) {
#line 151
                surfaceFlagsOrActorKind = player->actor.motionState;
                if ((u32)surfaceFlagsOrActorKind & 0x200u) {
                    G_SoundAt((uint32_t)strideSound(PLAYER_CLIMB_STEP_SOUND_ENTRY), body->actor.position0, -1);
                } else if ((u32)surfaceFlagsOrActorKind & 0x400u) {
                    G_SoundAt((uint32_t)strideSound(PLAYER_CLIMB_RELEASE_SOUND_ENTRY), body->actor.position0, -1);
                } else if ((u32)surfaceFlagsOrActorKind & 0x800u) {
                    G_SoundAt((uint32_t)strideSound(PLAYER_CLIMB_JUMP_SOUND_ENTRY), body->actor.position0, -1);
                } else {
                    G_SoundAt((uint32_t)strideSound(player->slot), body->actor.position0, -1);
                }
            }
        }
    }
    eyex = &player->movementPosition.x;
    eyey = &player->movementPosition.y;
    eyez = &player->movementPosition.z;
    movementHeading = body->actor.yaw;
    strafeHeadingOffset = g_playerClimbStrafeHeadingOffset;
    motionSine = sinf(movementHeading - strafeHeadingOffset);
    motionIntermediate = cosf(body->actor.yaw - strafeHeadingOffset);
    {
    f32 horizontal = *eyex + motionSine * player->sideSpeed * player->movementTimeScale;
    f32 coefficient = k_playerSwimmingVerticalMotionScale;
    f32 frameDelta = frameStep;
    *eyex = horizontal;
    *eyez += motionIntermediate * player->sideSpeed * player->movementTimeScale;
    motionIntermediate = *eyey + player->movementSpeed * (frameDelta * coefficient);
    *eyey = motionIntermediate;
    actorKindOrAnimation = g_fragTagModelId;
    surfaceFlagsOrActorKind = player->actor.type;
    if (surfaceFlagsOrActorKind != actorKindOrAnimation) { if (player->movementSpeed > 0.0f) { if (player->character != g_playerSpecialAnimationTable) player->animationId = 2630; else player->animationId = 24104; } else { if (player->character != g_playerSpecialAnimationTable) player->animationId = 2620; else player->animationId = 24103; } } else { actorKindOrAnimation = 2630; player->animationId = actorKindOrAnimation; }
#line 182
}}
