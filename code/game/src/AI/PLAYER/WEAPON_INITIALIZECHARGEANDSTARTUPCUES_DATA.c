#include "PORT/GAME_AUDIO.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "WEAPONS/PLAYER_MOVEMENT_INTERFACES.H"
#include "COMMON/INTEGERSTATE1250.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/WORLD.H"
#include "RENDER/WEAPON_INITIALIZECHARGEANDSTARTUPCUES_DATA.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "TYPES.H"
#include "WEAPONS/PLAYERRECAT1450V1.H"



void Playerai_StartPrimaryAttachedSound(SharedPlayer *actor, s32 soundId) {
    GameplayCamera *view;
    void *soundPosition;

    view = (GameplayCamera *)actor->view;
    if (view != NULL) {
        soundPosition = (void *)&view->position;
#line 23
    } else {
        soundPosition = &actor->actor.position0;
    }
    if (g_world.frozen == 0 && g_gameSession.simFrozen == 0) {
        G_SoundStop(actor->firstHandle);
        actor->firstHandle = G_SoundShot((uint32_t)soundId, *(CVector3 *)soundPosition, (intptr_t)actor, actor);
#line 29
    }
}

void Playerai_StopPrimaryAttachedSound(void *player) {
    G_SoundStop(((SharedPlayer *)player)->firstHandle);
#line 34
    (((SharedPlayer *) player)->firstHandle) = 0;
}

void Playerai_StartSecondaryAttachedSound(SharedPlayer *actor, s32 soundId) {
    GameplayCamera *view;
    void *soundPosition;

    if (g_world.frozen == 0 && g_gameSession.simFrozen == 0) {
        view = (GameplayCamera *)actor->view;
        if (view != NULL) {
            soundPosition = (void *)&view->position;
#line 45
        } else {
            soundPosition = &actor->actor.position0;
        }
        G_SoundStop(actor->startupSoundNode);
        actor->startupSoundNode = G_SoundShot((uint32_t)soundId, *(CVector3 *)soundPosition, (intptr_t)actor, actor);
#line 50
    }
}

void Playerai_StopSecondaryAttachedSound(void *player) {
    G_SoundStop(((SharedPlayer *)player)->startupSoundNode);
#line 55
    (((SharedPlayer *)(player))->startupSoundNode) = 0;
}

void Playerai_MoveAttachedSounds(const SharedPlayer *player) {
    const GameplayCamera *view = (const GameplayCamera *)player->view;
    const CVector3 place = view != NULL ? view->position : player->actor.position0;

    G_SoundMove(player->firstHandle, place);
    G_SoundMove(player->startupSoundNode, place);
}

void Playerai_StartTransitionState(void *player, s32 transitionParameter) {
    (void)transitionParameter;
    Player_SetPlayerState(player, player, 16);
}
