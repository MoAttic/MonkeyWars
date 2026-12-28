#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "SOUND/EXTERNS.H"
#include "TYPES.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/RENDERCOUNTERS.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/OBJB.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
extern void Player_ReleaseObjectHandles(SharedPlayer *object);


/* Resets an actor's motion state, advances its wait timer, and fires action 0x13 or 0x14 once the timer passes its limit or the game mode allows it. */




extern f32 g_playerRoundEndWaitConstants[];



extern void Player_UpdateViewAngles(void *, void *, void *, f32);




extern void ContPad_ClearControllerInput(void *object);

s32 CCinema_RequestTrackWithCallbacks(s32, void *, s32 *);




void Playerai_BeginRoundEndWait(SharedPlayer *widget, struct LevelActor *unusedBodyActor) {
    s32 clearedActorFlags;

    widget->roundEndWait = 0;
    Player_ReleaseObjectHandles(widget);
#line 43
    clearedActorFlags = (s32)((u32)widget->actor.flags & 0xFF7FFFFFu);
    widget->actor.flags = clearedActorFlags;
    widget->actor.position1.x = 0;
    widget->actor.position1.y = 0;
    widget->actor.position1.z = 0;
    widget->jumpCooldown = 0.0f;
    widget->zoom = 0;
    widget->actor.flags = (s32)((u32)clearedActorFlags | 0x01000000u);
    if (((s32 *)(widget->character))== &g_playerSpecialAnimationTable) {
#line 53
        widget->animationId = 24100;
    } else {
        widget->animationId = 1;
    }
}

void Playerai_UpdateRoundEndWait(SharedPlayer *player, struct LevelActor *unusedBodyActor, f32 frameStep) {
    f32 wait;
    f32 waitLimit;
    CGameStatus *mode;

    player->actor.flags = (s32)((u32)player->actor.flags & 0xFF7FFFFFu);
    player->actor.position1.x = 0;
    player->actor.position1.y = 0;
    player->actor.position1.z = 0;
    player->jumpCooldown = 0.0f;
    player->zoom = 0;
    player->actor.flags = (s32)((u32)player->actor.flags | 0x01000000u);
    if (((s32 *)(player->character))== &g_playerSpecialAnimationTable) {
#line 72
        player->animationId = 24100;
    } else {
        player->animationId = 1;
    }
    waitLimit = g_playerRoundEndWaitConstants[1];
    wait = ((SharedPlayer *)player)->roundEndWait + frameStep;
    ((SharedPlayer *)player)->roundEndWait = wait;
    mode = &g_gameSettings.counters;
    if (wait > waitLimit || (mode->round != 0 && mode->elapsed != 0)) {
        if (mode->round != 0 && mode->elapsed == 0) {
            Player_SetPlayerState(player, player, 20);
        } else {
            Player_SetPlayerState(player, player, 19);
        }
    }
}

void Playerai_NoopRoundEndWaitFirst_de(struct SharedPlayer *unusedSharedPlayer, struct LevelActor *unusedBodyActor) {
}

void Playerai_NoopRoundEndWaitSecond_de(struct SharedPlayer *unusedSharedPlayer, struct LevelActor *unusedBodyActor) {
}

void Playerai_UpdateRoundEndViewAngles(struct SharedPlayer *player, struct LevelActor *body, f32 frameStep) {
    Player_UpdateViewAngles(player, body, &g_playerAirViewAngleParameters, frameStep);
}

/** Perform no operation. */
void Playerai_NoopRoundEndViewAngles_de(struct SharedPlayer *unusedSharedPlayer, struct LevelActor *unusedBodyActor) {
}

void Playerai_UpdateShortSequenceWait(struct SharedPlayer *player, struct LevelActor *unusedBodyActor, f32 frameStep) {
    SharedPlayer *actor = player;
    if (actor->sequenceBusy == 0) {
        if (((u32)actor->stateTimer & 0x8000u) == 0) {
            Graphu64_EaseValueToward(&actor->strideRoll, 1.308997f, 0.25f, frameStep);
        }
        if (actor->stateTime > g_playerShortSequenceWaitLimit) {
            Player_UpdateRunEndPlayer(player);
        }
    }
}

void Playerai_NoopShortSequenceWaitFirst_de(struct SharedPlayer *unusedSharedPlayer,
                                            struct LevelActor *unusedBodyActor) {
}

void Playerai_NoopShortSequenceWaitSecond_de(struct SharedPlayer *unusedSharedPlayer,
                                             struct LevelActor *unusedBodyActor, f32 unusedFrameStep) {
}

/** Set bit 0x20 in the word at object offset 0x122C. */
void Playerai_SetRunEndFlag(struct SharedPlayer *player, struct LevelActor *unusedBodyActor) {
    player->fxFlags = (s32)((u32)player->fxFlags | 0x20u);
}

void Playerai_UpdateRunEndTransition(struct SharedPlayer *runEndPlayer, struct LevelActor *unusedBodyActor, f32 unusedFrameStep)
{
  f32 elapsedTime;
  elapsedTime = ((SharedPlayer *)(runEndPlayer))->stateTime;
  if (g_playerRunEndTransitionDelay < elapsedTime)
  {
    ((SharedPlayer *)(runEndPlayer))->roundResetWordB = 1;
    ((SharedPlayer *)(runEndPlayer))->fxStage = -1;
    ((SharedPlayer *)(runEndPlayer))->fxTime = 0;
    ((SharedPlayer *)(runEndPlayer))->fxFlags = (s32)((u32)((SharedPlayer *)(runEndPlayer))->fxFlags & ~0x20u);
    Player_UpdateRunEndPlayer(runEndPlayer);
    ((SharedPlayer *)(runEndPlayer))->actor.scale.x = g_playerRunEndModelScale;
    ((SharedPlayer *)(runEndPlayer))->actor.scale.y = g_playerRunEndModelScale;
    ((SharedPlayer *)(runEndPlayer))->actor.scale.z = g_playerRunEndModelScale;
    return;
  }
  ContPad_ClearControllerInput(((SharedPlayer *)runEndPlayer)->tuning);
  ((AiController *)(((SharedPlayer *) runEndPlayer)->aiController))->fireRequested = 0;
#line 148
  ((AiController *)(((SharedPlayer *) runEndPlayer)->aiController))->actionFlagFrames = 0;
#line 149
}

void Playerai_RequestTrackFifty(struct SharedPlayer *requestValue, struct LevelActor *unusedBodyActor) {
    g_playerTrackFiftyRequest = requestValue;
    CCinema_RequestTrackWithCallbacks(80, 0, &Playerai_UpdateStoredRunEndPlayer);
}

void Playerai_UpdateSequenceWait(void *player, f32 frameStep) {
    SharedPlayer *actor = player;
    f32 value;

    if (actor->sequenceBusy != 0) {
        return;
    }
    if (((u32)actor->stateTimer & 0x8000u) == 0) {
        Graphu64_EaseValueToward(&actor->strideRoll, 1.308997f, 0.25f, frameStep);
    }
    value = actor->stateTime;
    if (g_playerSequenceWaitLimit < value) {
        Player_UpdateRunEndPlayer(player);
    }
}

void Playerai_StartSequenceTen(struct SharedPlayer *a, struct LevelActor *b) { Playerai_TryStartPlayerSequence(a, b, 10); }
