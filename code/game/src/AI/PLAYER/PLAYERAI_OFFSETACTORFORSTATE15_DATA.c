#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/INTEGERSTATE244.H"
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
extern void Player_ReleaseObjectHandles(ResourceHandleOwner *object);


/* Resets an actor's motion state, advances its wait timer, and fires action 0x13 or 0x14 once the timer passes its limit or the game mode allows it. */




extern f32 g_playerRoundEndWaitConstants[];



extern void Player_UpdateViewAngles(void *, void *, void *);




extern void ContPad_ClearControllerInput(void *object);

s32 CCinema_RequestTrackWithCallbacks(s32, void *, s32 *);




void Playerai_BeginRoundEndWait(SharedPlayer *widget) {
    s32 clearedActorFlags;

    ((Shared_ActorView *)widget)->unk_0x0860 = 0;
    Player_ReleaseObjectHandles(((ResourceHandleOwner *)(((uintptr_t)(widget)))));
#line 43
    clearedActorFlags = widget->actor.flags & 0xFF7FFFFF;
    widget->actor.flags = clearedActorFlags;
    widget->actor.position1.x = 0;
    widget->actor.position1.y = 0;
    widget->actor.position1.z = 0;
    widget->jumpCooldown = 0.0f;
    widget->actor.flags = clearedActorFlags | 0x01000000;
    widget->zoom = 0;
    widget->actor.flags = clearedActorFlags | 0x01000000;
    if (((s32 *)(widget->character))== &g_playerSpecialAnimationTable) {
#line 53
        widget->animationId = 24100;
    } else {
        widget->animationId = 1;
    }
}

void Playerai_UpdateRoundEndWait(SharedPlayer *player) {
    f32 wait;
    f32 waitLimit;
    CGameStatus *mode;

    player->actor.flags &= 0xFF7FFFFF;
    player->actor.position1.x = 0;
    player->actor.position1.y = 0;
    player->actor.position1.z = 0;
    player->jumpCooldown = 0.0f;
    player->zoom = 0;
    player->actor.flags |= 0x01000000;
    if (((s32 *)(player->character))== &g_playerSpecialAnimationTable) {
#line 72
        player->animationId = 24100;
    } else {
        player->animationId = 1;
    }
    waitLimit = g_playerRoundEndWaitConstants[1];
    wait = *(f32 *) &((Shared_ActorView *)player)->unk_0x0860 + g_frameElapsedTime;
    *(f32 *) &((Shared_ActorView *)player)->unk_0x0860 = wait;
    if (wait > waitLimit) {
        goto fire;
    }
    if ((mode = &g_gameSettings.counters)->round != 0 && mode->elapsed != 0) {
        fire:
        if ((mode = &g_gameSettings.counters)->round != 0 && 0 == mode->elapsed) {
            Player_SetPlayerState(player, player, 20);
        } else {
            Player_SetPlayerState(player, player, 19);
        }

    }
}

void Playerai_NoopRoundEndWaitFirst_de(void) {
}

void Playerai_NoopRoundEndWaitSecond_de(void) {
}

void Playerai_UpdateRoundEndViewAngles(s32 player, s32 body) {
    Player_UpdateViewAngles(((void *)(player)), ((void *)(body)), &g_playerAirViewAngleParameters);
}

/** Perform no operation. */
void Playerai_NoopRoundEndViewAngles_de(void) {
}

void Playerai_UpdateShortSequenceWait(void *player) {
    SharedPlayer *actor = player;
    if (((Shared_ActorView *)actor)->unk_0x0850 == 0) {
        if ((actor->stateTimer & 0x8000) == 0) {
            Graphu64_EaseValueToward(&actor->strideRoll, 1.308997f, 0.25f);
        }
        if (actor->stateTime > g_playerShortSequenceWaitLimit) {
            Player_UpdateRunEndPlayer(player);
        }
    }
}

void Playerai_NoopShortSequenceWaitFirst_de(void) {
}

void Playerai_NoopShortSequenceWaitSecond_de(void) {
}

/** Set bit 0x20 in the word at object offset 0x122C. */
void Playerai_SetRunEndFlag(struct SharedPlayer *player) {
    player->fxFlags |= 0x20;
}

void Playerai_UpdateRunEndTransition(void *runEndPlayer)
{
  f32 elapsedTime;
  elapsedTime = ((PlayerSequenceRunEndActorView *)(runEndPlayer))->poseTimer;
  if (g_playerRunEndTransitionDelay < elapsedTime)
  {
    ((PlayerSequenceRunEndActorView *)(runEndPlayer))->overkill = 1;
    ((PlayerSequenceRunEndActorView *)(runEndPlayer))->tintMode = -1;
    ((PlayerSequenceRunEndActorView *)(runEndPlayer))->tintTime = 0;
    ((PlayerSequenceRunEndActorView *)(runEndPlayer))->reactionFlags = (((PlayerSequenceRunEndActorView *)(runEndPlayer))->reactionFlags) & (~0x20);
    Player_UpdateRunEndPlayer(runEndPlayer);
    ((PlayerSequenceRunEndActorView *)(runEndPlayer))->scaleX = g_playerRunEndModelScale;
    ((PlayerSequenceRunEndActorView *)(runEndPlayer))->scaleY = g_playerRunEndModelScale;
    ((PlayerSequenceRunEndActorView *)(runEndPlayer))->scaleZ = g_playerRunEndModelScale;
    return;
  }
  ContPad_ClearControllerInput(((SharedPlayer *)runEndPlayer)->tuning);
  ((struct PlayerSequenceRunEndStateView *) (((char *)(((PlayerSequenceRunEndActorView *) runEndPlayer)->controller))))->burstRequest = 0;
#line 148
  ((struct PlayerSequenceRunEndStateView *) (((char *)(((PlayerSequenceRunEndActorView *) runEndPlayer)->controller))))->actionFlagFrames = 0;
#line 149
}

void Playerai_RequestTrackFifty(s32 requestValue) {
    g_playerTrackFiftyRequest = requestValue;
    CCinema_RequestTrackWithCallbacks(80, 0, &Playerai_UpdateStoredRunEndPlayer);
}

void Playerai_UpdateSequenceWait(void *player) {
    SharedPlayer *actor = player;
    f32 value;

    if (((Shared_ActorView *)actor)->unk_0x0850 != 0) {
        return;
    }
    if ((actor->stateTimer & 0x8000) == 0) {
        Graphu64_EaseValueToward(&actor->strideRoll, 1.308997f, 0.25f);
    }
    value = actor->stateTime;
    if (g_playerSequenceWaitLimit < value) {
        Player_UpdateRunEndPlayer(player);
    }
}

void Playerai_StartSequenceTen(void *a, void *b) { Playerai_TryStartPlayerSequence(a, b, 10); }
