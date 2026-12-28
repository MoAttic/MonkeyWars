#include "PORT/GAME_AUDIO.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_ROUND_RULES.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/VIEWFLAGS.H"
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "CAMERA/GSKY_RESETHEADBOB.H"
#include "FX/GRAPHU64_NORMALIZEVEC3.H"

extern const f32 g_playerImpactMinimumVerticalSpeed;

extern void TeamSelect_EmptyWeaponWheelHook(void);


/* Runs a player's landing state: sets state 0xD when the value at 0x6C8 is zero or 0xE otherwise,
   applies the movement tables g_playerFloatViewAngleParameters and g_playerFloatMovementParameters, picks animation 0x8A2 for the model
   g_fragTagModelId or, unless animation 0x1144 is still running with the byte at 0x10E clear, 0x8A2, 0x8A7
   or 0x14 by the stick at 0x6C0 against g_playerFloatForwardAnimationThreshold and g_playerFloatReverseAnimationThreshold, and switches to state 3 once the
   timer at 0x658 passes g_playerFloatPoseMinimumDuration without input bit 0x20000. */

extern void Player_UpdateViewAngles(void *, void *, void *, f32);

extern void Player_UpdateFlyingThrustAndBoost(void *, void *, void *, f32);




extern f32 g_playerRoundEndWaitConstants;

extern void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);


extern void Graphu64_ScaleVector(void *, void *, f32);

extern void Graphu64_AddVec3(CVector3 *, CVector3 *, CVector3 *);

extern void Player_ReleaseObjectHandles(SharedPlayer *player);

void Player_AbsorbImpact(struct SharedPlayer *player, LevelActor *actor) {
    f32 value;
    f32 minimum;
    ((SharedPlayer *)player)->movementSpeed *= g_playerImpactHorizontalDamping;
    ((SharedPlayer *)player)->sideSpeed *= g_playerImpactHorizontalDamping;

    value = actor->position1.y * g_playerImpactVerticalDamping;
    minimum = g_playerImpactMinimumVerticalSpeed;
    actor->position1.y = value;
    if (value < minimum) {
        actor->position1.y = minimum;
    }

    ((SharedPlayer *)player)->collisionState = 0;
    Gsky_ResetHeadBob(((struct GameplayCamera *)(((SharedPlayer *)player)->view)));
#line 60
    TeamSelect_EmptyWeaponWheelHook();

    if ((u32)actor->motionState & 0x8000u) {
        G_SoundAt(730, actor->position0, -1);
    } else {
        G_SoundAt(732, actor->position0, -1);
    }
}

/** Scales the floats at 0x6C0 and 0x6C4 of the first object and the float at 0x20 of the second by g_playerMotionDamping. */








void Player_DampMotion(struct SharedPlayer *actorState, struct LevelActor *levelActor) {
    SharedPlayer *actor = actorState;
    LevelActor *other = levelActor;
    actor->movementSpeed = actor->movementSpeed * (g_playerMotionDamping);
    actor->sideSpeed = actor->sideSpeed * (g_playerMotionDamping);
    other->position1.y = other->position1.y * (g_playerMotionDamping);
}

void Player_UpdateFloatPose(struct SharedPlayer *playerState, LevelActor *actor, f32 frameStep) {
    SharedPlayer *player;
    s32 busy;
    f32 x;

    player = playerState;
    if (player->verticalSpeed == 0.0f) {
        player->actionState = 13;
    } else {
        player->actionState = 14;
    }
    Player_UpdateViewAngles(player, actor, &g_playerFloatViewAngleParameters, frameStep);
    Player_UpdateFlyingThrustAndBoost(player, actor, &g_playerFloatMovementParameters, frameStep);
    busy = 0;
    if (player->animationId == 4420) {
        busy = player->actor.currentTrack.blending == 0;
    }
    if (player->actor.type == g_fragTagModelId) {
        player->animationId = 2210;
    } else if (!busy) {
        x = player->movementSpeed;
        if (g_playerFloatForwardAnimationThreshold <= x) {
            player->animationId = 2210;
        } else if (x <= g_playerFloatReverseAnimationThreshold) {
            player->animationId = 2215;
        } else {
            player->animationId = 20;
        }
    }
    if (!((u32)actor->motionState & 0x20000u) && player->stateTime > g_playerFloatPoseMinimumDuration) {
        Player_SetPlayerState(player, actor, 3);
    }
}

void Player_ResetMovementInput(struct SharedPlayer *motionPlayerState, LevelActor *actor)
{
  f32 roundEndMovementScale;
  f32 *movementScale;
  SharedPlayer *player;
  player = (SharedPlayer *) motionPlayerState;
  roundEndMovementScale = (f32) g_playerRoundEndWaitConstants;
  player->movementSpeed = 0;
  movementScale = &player->strideSign;
  player->sideSpeed = 0;
  *movementScale = roundEndMovementScale;
  actor->position1.x = 0;
  actor->position1.y = 0;
  actor->position1.z = 0;
}

void Player_ResetObjectVelocity(struct SharedPlayer *unused, struct LevelActor *object) {
    LevelActor *actor = object;
    actor->position1.x = 0.0f;
    actor->position1.y = 0.0f;
    actor->position1.z = 0.0f;
}

/** Perform no operation. */
void Player_EmptyHandlerAfterResetObjectVelocity_de(struct SharedPlayer *unusedSharedPlayer,
                                                    struct LevelActor *unusedBodyActor, f32 unusedFrameStep) {
}

/** Perform no operation. */
void Player_EmptyHandlerBeforeAimPreviousPositionAtReset_de(struct SharedPlayer *unusedSharedPlayer,
                                                            struct LevelActor *unusedBodyActor) {
}

void Player_AimPreviousPositionAtReset(struct SharedPlayer *aimPlayerState, struct LevelActor *unusedBodyActor, f32 unusedFrameStep) {
    CVector3 vector;
    CVector3 *weaponAimPositionPtr;

    weaponAimPositionPtr = &((SharedPlayer *)aimPlayerState)->weapon.behavior.initialPosition;
    Graphu64_SubtractVectors(&vector, &((SharedPlayer *)aimPlayerState)->resetPosition, weaponAimPositionPtr);
    Graphu64_NormalizeVec3(&vector);
    Graphu64_ScaleVector(&vector, &vector, 30.0f);
    Graphu64_AddVec3(&((SharedPlayer *)aimPlayerState)->movementPosition, weaponAimPositionPtr, &vector);
}

void Player_EmptyHandlerAfterAimPreviousPositionAtReset_de(struct SharedPlayer *unusedSharedPlayer,
                                                           struct LevelActor *unusedBodyActor, f32 unusedFrameStep) {
}

void Player_ResetStunAndReleaseHandles(struct SharedPlayer *widget, struct LevelActor *unusedBodyActor) {
    LevelActor *actor = widget;
    SharedPlayer *player = widget;
    actor->flags = (s32)((u32)actor->flags & 0xFF7FFFFFu);
    player->jumpCooldown = 0;
    player->zoom = 0.0f;
    actor->flags = (s32)((u32)actor->flags | 0x01000000u);
    Player_ReleaseObjectHandles(player);
#line 173
}

void Player_EmptyHandlerAfterResetStunAndReleaseHandles_de(void) {
}

/** Reset two object fields and replace the control word's mode bit. */
void Player_ResetStunFlags(struct SharedPlayer *actorState, struct LevelActor *unusedBodyActor) {
    SharedPlayer *actor = actorState;
    actor->actor.flags = (s32)((u32)actor->actor.flags & 0xFF7FFFFFu);
    actor->jumpCooldown = 0;
    actor->zoom = 0;
    actor->actor.flags = (s32)((u32)actor->actor.flags | 0x01000000u);
}

/** Perform the no-op callback at VRAM 0x8022D278. */
void Player_EmptyHandlerAfterResetStunFlags_de(struct SharedPlayer *unusedSharedPlayer,
                                               struct LevelActor *unusedBodyActor, f32 unusedFrameStep) {
}
