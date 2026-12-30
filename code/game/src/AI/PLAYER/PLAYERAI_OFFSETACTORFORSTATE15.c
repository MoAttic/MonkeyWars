#include <math.h>
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/INTEGERSTATE244.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/LEVEL_ACTOR.H"
#include "COMMON/PLAYER_ACTION_AND_POSE_VIEWS.H"
#include "TYPES.H"
#include "SOUND/PLAYERAI_OFFSETACTORFORSTATE15.H"

extern void Playerai_UpdateSequenceWait(void *, f32);


extern void *InstHdr_FindActorModelEntry(void *);

extern void Graphu64_SubtractVectors(CVector3 *, CVector3 *, CVector3 *);

extern f32 Graphu64_GetHorizontalAngle(CVector3 *direction);

extern void Playerai_UpdateMountedMovement(void *, void *, f32);


void Playerai_UpdateSequence50Wait(struct SharedPlayer *sequencePlayer, struct LevelActor *unusedBodyActor, f32 frameStep) { (void)unusedBodyActor; Playerai_UpdateSequenceWait(sequencePlayer, frameStep); }

void Playerai_StartSequence50(struct SharedPlayer *player, struct LevelActor *sequenceActor) { Playerai_TryStartPlayerSequence(player, sequenceActor, 50); }

void Playerai_UpdateSequence30Wait(struct SharedPlayer *sequencePlayer, struct LevelActor *unusedBodyActor, f32 frameStep) { (void)unusedBodyActor; Playerai_UpdateSequenceWait(sequencePlayer, frameStep); }

void Playerai_StartSequence30(struct SharedPlayer *player, struct LevelActor *sequenceActor) { Playerai_TryStartPlayerSequence(player, sequenceActor, 30); }

void Playerai_UpdateSequence40Wait(struct SharedPlayer *sequencePlayer, struct LevelActor *unusedBodyActor, f32 frameStep) { (void)unusedBodyActor; Playerai_UpdateSequenceWait(sequencePlayer, frameStep); }

void Playerai_StartSequence40(struct SharedPlayer *player, struct LevelActor *sequenceActor) { Playerai_TryStartPlayerSequence(player, sequenceActor, 40); }

void Playerai_UpdateSequence11Wait(struct SharedPlayer *sequencePlayer, struct LevelActor *unusedBodyActor, f32 frameStep) { (void)unusedBodyActor; Playerai_UpdateSequenceWait(sequencePlayer, frameStep); }

void Playerai_StartSequence11(struct SharedPlayer *player, struct LevelActor *sequenceActor) { Playerai_TryStartPlayerSequence(player, sequenceActor, 11); }

void Playerai_UpdateSequence12Wait(struct SharedPlayer *sequencePlayer, struct LevelActor *unusedBodyActor, f32 frameStep) { (void)unusedBodyActor; Playerai_UpdateSequenceWait(sequencePlayer, frameStep); }

void Playerai_StartSequence12(struct SharedPlayer *player, struct LevelActor *sequenceActor) { Playerai_TryStartPlayerSequence(player, sequenceActor, 12); }

void Playerai_UpdateSequence13Wait(struct SharedPlayer *sequencePlayer, struct LevelActor *unusedBodyActor, f32 frameStep) { (void)unusedBodyActor; Playerai_UpdateSequenceWait(sequencePlayer, frameStep); }

void Playerai_StartSequence13(struct SharedPlayer *player, struct LevelActor *sequenceActor) { Playerai_TryStartPlayerSequence(player, sequenceActor, 13); }

void Playerai_UpdateSequence14Wait(struct SharedPlayer *sequencePlayer, struct LevelActor *unusedBodyActor, f32 frameStep) { (void)unusedBodyActor; Playerai_UpdateSequenceWait(sequencePlayer, frameStep); }

void Playerai_StartSequence14(struct SharedPlayer *player, struct LevelActor *sequenceActor) { Playerai_TryStartPlayerSequence(player, sequenceActor, 14); }

void Playerai_UpdateSequence15Wait(struct SharedPlayer *sequencePlayer, struct LevelActor *unusedBodyActor, f32 frameStep) { (void)unusedBodyActor; Playerai_UpdateSequenceWait(sequencePlayer, frameStep); }

void Playerai_StartSequence15(struct SharedPlayer *player, struct LevelActor *sequenceActor) { Playerai_TryStartPlayerSequence(player, sequenceActor, 15); }

void Playerai_UpdateSequence20Wait(struct SharedPlayer *sequencePlayer, struct LevelActor *unusedBodyActor, f32 frameStep) { (void)unusedBodyActor; Playerai_UpdateSequenceWait(sequencePlayer, frameStep); }

void Playerai_StartSequence20(struct SharedPlayer *player, struct LevelActor *sequenceActor) { Playerai_TryStartPlayerSequence(player, sequenceActor, 20); }

void Playerai_UpdateSequence70Wait(struct SharedPlayer *sequencePlayer, struct LevelActor *unusedBodyActor, f32 frameStep) { (void)unusedBodyActor; Playerai_UpdateSequenceWait(sequencePlayer, frameStep); }

void Playerai_StartSequence70(struct SharedPlayer *player, struct LevelActor *sequenceActor) { Playerai_TryStartPlayerSequence(player, sequenceActor, 70); }

void Playerai_UpdateSequence60Wait(struct SharedPlayer *sequencePlayer, struct LevelActor *unusedBodyActor, f32 frameStep) { (void)unusedBodyActor; Playerai_UpdateSequenceWait(sequencePlayer, frameStep); }

void Playerai_StartPlayerSequence60(struct SharedPlayer *player, struct LevelActor *sequenceActor) { Playerai_TryStartPlayerSequence(player, sequenceActor, 60); }

void Playerai_UpdateSequence60RunEndPose(struct SharedPlayer *sequencePlayer, struct LevelActor *unusedBodyActor, f32 frameStep) { (void)unusedBodyActor; Playerai_UpdateSequenceWait(sequencePlayer, frameStep); }

void Playerai_StartPlayerSequence71(struct SharedPlayer *player, struct LevelActor *sequenceActor) { Playerai_TryStartPlayerSequence(player, sequenceActor, 71); }

/** Thin wrapper around Playerai_UpdateSequenceWait. */
void Playerai_UpdateSequence71RunEndPose(struct SharedPlayer *sequencePlayer, struct LevelActor *unusedBodyActor, f32 frameStep) {
    (void)unusedBodyActor;
    Playerai_UpdateSequenceWait(sequencePlayer, frameStep);
}

/** Thin wrapper around Playerai_TryStartPlayerSequence with player fixed third argument. */
void Playerai_StartPlayerSequence72(struct SharedPlayer *player, struct LevelActor *sequenceActor) {
    Playerai_TryStartPlayerSequence(player, sequenceActor, 72);
}

/** Thin wrapper around Playerai_UpdateSequenceWait. */
void Playerai_UpdateSequence72RunEndPose(struct SharedPlayer *sequencePlayer, struct LevelActor *unusedBodyActor, f32 frameStep) {
    (void)unusedBodyActor;
    Playerai_UpdateSequenceWait(sequencePlayer, frameStep);
}

/** Thin wrapper around Playerai_TryStartPlayerSequence with player fixed third argument. */
void Playerai_StartPlayerSequence73(struct SharedPlayer *player, struct LevelActor *sequenceActor) {
    Playerai_TryStartPlayerSequence(player, sequenceActor, 73);
}

/** Thin wrapper around Playerai_UpdateSequenceWait. */
void Playerai_UpdateSequence73RunEndPose(struct SharedPlayer *sequencePlayer, struct LevelActor *unusedBodyActor, f32 frameStep) {
    (void)unusedBodyActor;
    Playerai_UpdateSequenceWait(sequencePlayer, frameStep);
}

/** Thin wrapper around Playerai_TryStartPlayerSequence with player fixed third argument. */
void Playerai_StartPlayerSequence74(struct SharedPlayer *player, struct LevelActor *sequenceActor) {
    Playerai_TryStartPlayerSequence(player, sequenceActor, 74);
}

/** Thin wrapper around Playerai_UpdateSequenceWait. */
void Playerai_UpdateSequence74RunEndPose(struct SharedPlayer *sequencePlayer, struct LevelActor *unusedBodyActor, f32 frameStep) {
    (void)unusedBodyActor;
    Playerai_UpdateSequenceWait(sequencePlayer, frameStep);
}

void Playerai_InitializeActorModelEffect(struct SharedPlayer *effectPlayerState, struct LevelActor *sourceActor) {
    char *o = (char *)effectPlayerState;
    char *a1 = (char *)sourceActor;
    void *actorModelEntry;
    CVector3 modelEffectOffset;
    CVector3 effectDisplacement;

    actorModelEntry = InstHdr_FindActorModelEntry(sourceActor);
    ((((SharedPlayer *)(void *)o)->effectModel) = (((void *)(actorModelEntry))));
#line 119
    if (actorModelEntry != 0) {
        ((SharedPlayer *)(void *)o)->modelState = 0.0f;
        ((SharedPlayer *)(void *)o)->effectPosition.x = ((LevelActor *)(void *)a1)->position0.x;
        ((SharedPlayer *)(void *)o)->effectPosition.y = ((LevelActor *)(void *)a1)->position0.y;
        ((SharedPlayer *)(void *)o)->effectPosition.z = ((LevelActor *)(void *)a1)->position0.z;
        modelEffectOffset.x = (((ModelBlend *)(actorModelEntry)))->effectOffset.x;
        modelEffectOffset.y = (((ModelBlend *)(actorModelEntry)))->effectOffset.y;
        modelEffectOffset.z = (((ModelBlend *)(actorModelEntry)))->effectOffset.z;
#line 127
        Graphu64_SubtractVectors(&effectDisplacement, &modelEffectOffset, &((SharedPlayer *)(void *)o)->effectPosition);
        effectDisplacement.y = 0.0f;
        ((SharedPlayer *)(void *)o)->modelDistance = Graphu64_GetHorizontalAngle(&effectDisplacement);
    }
}

void Playerai_ClearPlayerWeaponLock(struct SharedPlayer *lockedPlayerState, struct LevelActor *unusedBodyActor) {
    (void)unusedBodyActor;
    SharedPlayer *player = lockedPlayerState;
    player->locked = 0;
}

void Playerai_EnterMovingSequenceState(struct SharedPlayer *player, struct LevelActor *body, f32 frameStep) {
    struct SharedPlayer *a0 = player;
    void *a1 = body;

    Playerai_UpdateMountedMovement(player, body, frameStep);
    if (a0->movementSpeed != 0.0f) {
        Player_SetPlayerState(a0, a1, 37);
    }
}

void Playerai_ResetPlayerWeaponLock(struct SharedPlayer *lockedPlayerState, struct LevelActor *unusedBodyActor) {
    (void)unusedBodyActor;
    SharedPlayer *player = lockedPlayerState;
    player->locked = 0;
}

void Playerai_EnterStoppedSequenceState(struct SharedPlayer *player, struct LevelActor *body, f32 frameStep) {
    struct SharedPlayer *a0 = player;
    void *a1 = body;

    Playerai_UpdateMountedMovement(player, body, frameStep);
    if (a0->movementSpeed == 0.0f) {
        Player_SetPlayerState(a0, a1, 36);
    }
}

void Playerai_OffsetActorForState15(SharedPlayer *player, struct LevelActor *positionedObject) {
    struct LevelActor *object;
    f32 angle;
    f32 object_angle;
    f32 sine;
    f32 cosine;

    player->actor.flags = (s32)((u32)player->actor.flags | 0x800000u);
    player->actor.behavior.cueTimer = k_playerState15EffectValue;
    if (player->previousActionState == 15) {
        object = positionedObject;
        object_angle = object->yaw;
        angle = g_playerForceMarkerTilt;
        sine = sinf(object_angle + angle);
        cosine = cosf(object->yaw + angle);
        sine *= g_playerForceMarkerBasisScale;
        cosine *= g_playerForceMarkerBasisScale;
        object->position1.x += sine;
        object->position1.z += cosine;
        object->yaw += player->kickPitch;
        player->kickPitch = 0.0f;
    }
}
