#include "COMMON/WORLD.H"
#include "PORT/GAME_AUDIO.H"
#include "PORT/FRAGTAG_CALL.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/ANIMATIONTRIGGERDEFINITION.H"
#include "COMMON/PROBE.H"
#include "COMMON/TRIPLE.H"
#include "TYPES.H"
#include "COMMON/FIXED_STEP.H"
#include "COMMON/RUNTIME_GLOBALS.H"
extern s32 Player_SetPlayerState(void *, void *, s32);
extern void Player_UpdateGroundThrustAndBoost(void *, void *, void *, f32);
extern void Player_UpdateViewAngles(void *, void *, void *, f32);
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"

/* Runs a player's grounded movement state: updates it through Player_EaseOwnerHeightEffect_PlayerJumpAndLeapStates, eases the value at
   0x72C to zero by a quarter, applies the movement tables g_playerGroundViewAngleParameters and g_playerGroundMovementParameters, then leaves for
   state 2 when not on the ground (animation 0x5E24 for the g_playerSpecialAnimationTable state table, otherwise 1), or
   picks the animation from the stick at 0x6C0 and 0x6C4: 0xA64 at rest, 0xA67 or 0xA66 when the
   second axis dominates and 0xA65 or 0xA68 otherwise, by the sign of the dominant axis. */

extern void Player_EaseOwnerHeightEffect(void *, f32);







extern u8 *InstHdr_GetEnabledItemValue(void *item);

extern void InstHdr_GetActorTargetOffset(u8 *player, CVector3 *vector);

/* Phase1 source candidate; contract holds and immutable inputs in per-function JSON. */



extern s32 InstHdr_GetActorMotionState(void *levelActor);

extern f32 InstHdr_GetShadowGroundHeight(void *object, s32 mode);




extern int g_globalGameplayFlags;

void Player_StartMovingOnStickInput(struct SharedPlayer *player, struct LevelActor *bodyActor) {
    if ((player->movementSpeed != 0.0f) || (player->sideSpeed != 0.0f)) {
        Player_SetPlayerState(player, bodyActor, 3);
    }
}

void Player_EmptyHandlerAfterStartMovingOnStickInput_de(struct SharedPlayer *unusedSharedPlayer,
                                                        struct LevelActor *unusedBodyActor) {
}

void Player_EmptyHandlerBeforeUpdateGroundMoveState_de(struct SharedPlayer *unusedSharedPlayer,
                                                       struct LevelActor *unusedBodyActor) {
}

void Player_UpdateGroundMoveState(struct SharedPlayer *player, struct LevelActor *bodyActor, f32 frameStep) {
    f32 x;
    f32 y;
    f32 zero;

    Player_EaseOwnerHeightEffect(player, frameStep);
    zero = 0.0f;
    Graphu64_EaseValueToward(&player->strideRoll, zero, 0.25f, frameStep);
    Player_UpdateViewAngles(player, bodyActor, &g_playerGroundViewAngleParameters, frameStep);
    Player_UpdateGroundThrustAndBoost(player, bodyActor, &g_playerGroundMovementParameters, frameStep);
    if (!((u32)player->inputFlags & 0x10u)) {
        Player_SetPlayerState(player, bodyActor, 2);
        if (((s32 *)(player->character))== &g_playerSpecialAnimationTable) {
#line 78
            player->animationId = 24100;
        } else {
            player->animationId = 1;
        }
    } else {
        x = player->movementSpeed;
        if (x != zero || player->sideSpeed != zero) {
            y = player->sideSpeed;
            if (x < y) {
                if (zero < y) {
                    player->animationId = 2663;
                } else {
                    player->animationId = 2662;
                }
            } else if (zero < x) {
                player->animationId = 2661;
            } else {
                player->animationId = 2664;
            }
        } else {
            player->animationId = 2660;
        }
    }
}

void Player_BeginJump(SharedPlayer *player, struct LevelActor *bodyActor) {
    CVector3 vector;
    f32 scale;
    u8 *result;
    u8 state;

    scale = g_playerJumpInitialSpeedScale;
    if (g_world.selectionValues[0] == 7601) {
        scale = g_playerJumpInitialSpeedScaleSpecial;
    }
    ((LevelActor *)bodyActor)->position1.y =
        scale * (((Resource_u1 *)(((LevelActor *)bodyActor)->definition)))->value20;
#line 117
    result = InstHdr_GetEnabledItemValue(bodyActor);
    if (result != 0) {
        InstHdr_GetActorTargetOffset(result, &vector);
        Graphu64_AddVec3(&((LevelActor *)bodyActor)->position1,
                      &((LevelActor *)bodyActor)->position1, &vector);
    }

    state = ((Shared_PlayerSettingsRecord *)(player->record))->fragTagEnabled;
#line 125
    if (state == 1 && g_gameSettings.counters.m_bFragTagOn != 0) {
        FragTag_Call(player);
    }
}

/**
 * Tells whether a step of a player's state ends an authored frame of that state. A rise that is held sets its speed back
 * once in each, so gravity takes as much between two of them at any tick rate. They count from the start of the state, so
 * the moment of the press does not matter.
 * @param player The player, whose state time already holds this step.
 * @param frameStep Step of the player in game time units.
 * @return True on every step as long as an authored frame or longer.
 */
static bool stateAuthoredFrameDue(const SharedPlayer *player, f32 frameStep) {
    static const f32 slack = 0.001f; /* a sum of steps can round to just short of a frame */
    const f32 share = Game_StepScale(g_frameElapsedTime);
    if (share >= 1.0f) {
        return true;
    }
    const f32 steps = roundf(player->stateTime / frameStep);
    return floorf(steps * share + slack) > floorf((steps - 1.0f) * share + slack);
}

void Player_UpdateJumpAscent(struct SharedPlayer *player, LevelActor *actor, f32 frameStep) {
    f32 scale;

    scale = g_playerJumpAscentSpeedScale;
    if (g_world.selectionValues[0] == 7601) {
        scale = g_playerJumpAscentSpeedScaleSpecial;
    }
    if (((SharedPlayer *)player)->computerControlled != 0) {
        f32 current;

        current = ((SharedPlayer *)player)->stateTime;
        if (g_playerBotJumpAscentLimit <= current) {
            goto transition;
        }
        goto scale_value;
    }
    if (!((u32)((SharedPlayer *)player)->inputFlags & 0x10u)) {
        goto transition;
    } else {
        f32 current;

        current = ((SharedPlayer *)player)->stateTime;
        if (!(g_playerHumanJumpAscentLimit <= current)) {
            goto scale_value;
        }
    }
transition:
    Player_SetPlayerState(player, actor, 6);
    goto finish;
scale_value:
    if (stateAuthoredFrameDue(player, frameStep)) {
        actor->position1.y =
            scale * (((Resource_u1 *)(actor->definition)))->value20;
    }
#line 182
finish:
    Player_UpdateJumpAirMotion(player, actor, frameStep);
}

void Player_UpdateJumpAirMotion(struct SharedPlayer *player, struct LevelActor *body, f32 frameStep) {
    s32 value;

    Graphu64_EaseValueToward(&((SharedPlayer *)player)->strideRoll, 0.0f, 0.25f, frameStep);
    Player_UpdateViewAngles(player, body, &g_playerAirViewAngleParameters, frameStep);
    if (!((u32)((SharedPlayer *)player)->previousTimer & 0x8000u)) {
        Player_UpdateGroundThrustAndBoost(player, body, &g_playerJumpMovementParameters, frameStep);
    }
    if (((LevelActor *)body)->position1.y <= 0.0f) {
        if (InstHdr_GetActorMotionState(body) != 0) {
            Player_SetPlayerState(player, body, 2);
        }
    }
    if (((LevelActor *)body)->position1.y <= 0.0f) {
        if (InstHdr_GetShadowGroundHeight(body, 0) < 0.0f) {
            if (-InstHdr_GetShadowGroundHeight(body, 0) < g_playerJumpLandingHeightLimits[0]) {
                goto set_value;
            }
        } else if (InstHdr_GetShadowGroundHeight(body, 0) < g_playerJumpLandingHeightLimits[1]) {
set_value:
            if (((s32 *)(((SharedPlayer *)player)->character))== &g_playerSpecialAnimationTable) {
#line 207
                ((SharedPlayer *)player)->animationId = 24110;
            } else {
                ((SharedPlayer *)player)->animationId = 2040;
            }
        }
    }
}

void Player_BeginLateralLeap(struct SharedPlayer *movementState, LevelActor *actorMotion) {
    if ((((SharedPlayer *) movementState)->strafe) < 0.0f) {
        (((SharedPlayer *) movementState)->sideSpeed) = (f32) g_playerLateralLeapNegativeInputSpeed;
    } else {
        (((SharedPlayer *) movementState)->sideSpeed) = (f32) g_playerLateralLeapPositiveInputSpeed;
    }
    actorMotion->position1.y = (f32) g_playerLateralLeapInitialVerticalSpeed;
}

void Player_UpdateLateralLeap(struct SharedPlayer *player, LevelActor *actor, f32 frameStep) {
    f32 currentLateralSpeed;

    currentLateralSpeed = ((SharedPlayer *)player)->sideSpeed;
    if ((currentLateralSpeed < 0.0f && ((SharedPlayer *)player)->strafe >= 0.0f) ||
        (currentLateralSpeed > 0.0f && ((SharedPlayer *)player)->strafe <= 0.0f) ||
        (((SharedPlayer *)player)->stateTime >= g_playerLateralLeapDuration)) {
        Player_SetPlayerState(player, actor, 8);
    } else if (stateAuthoredFrameDue(player, frameStep)) {
        actor->position1.y = g_playerLateralLeapVerticalSpeed;
    }
    Player_UpdateLeapMotion(player, actor, frameStep);
#line 236
}

void Player_UpdateLeapMotion(struct SharedPlayer *player, struct LevelActor *body, f32 frameStep) {
    Graphu64_EaseValueToward(&((SharedPlayer *)player)->strideRoll, 0.0f, 0.25f, frameStep);
#line 240
    Player_UpdateViewAngles(player, body, &g_playerAirViewAngleParameters, frameStep);
    Player_UpdateGroundThrustAndBoost(player, body, &g_playerLeapMovementParameters, frameStep);
    if ((((LevelActor *)(body)))->position1.y <= 0.0f) {
        if (InstHdr_GetActorMotionState(body) != 0) {
            Player_SetPlayerState(player, body, 2);
#line 245
        }
    }
}

void Player_ClearGlobalFlagBit(struct SharedPlayer *unusedSharedPlayer, struct LevelActor *unusedBodyActor) {
    int *p = &g_globalGameplayFlags;
    *p = (int)((u32)*p & 0xFFEFFFFFu);
}
