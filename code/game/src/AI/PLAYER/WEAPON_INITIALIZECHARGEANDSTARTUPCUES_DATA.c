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
    if (g_world.frozen == 0 && g_gameSession.clockPaused == 0) {
        G_SoundStop((uint32_t)(uintptr_t)actor->firstHandle);
        actor->firstHandle = (void *)(uintptr_t)G_SoundAt(soundId, *(CVector3 *)soundPosition, (intptr_t)actor);
#line 29
    }
}

void Playerai_StopPrimaryAttachedSound(void *player) {
    G_SoundStop((uint32_t)(uintptr_t)(((void *)((((SharedPlayer *) player)->firstHandle)))));
#line 34
    (((SharedPlayer *) player)->firstHandle) = 0;
}

void Playerai_StartSecondaryAttachedSound(SharedPlayer *actor, s32 soundId) {
    GameplayCamera *view;
    void *soundPosition;

    if (g_world.frozen == 0 && g_gameSession.clockPaused == 0) {
        view = (GameplayCamera *)actor->view;
        if (view != NULL) {
            soundPosition = (void *)&view->position;
#line 45
        } else {
            soundPosition = &actor->actor.position0;
        }
        G_SoundStop((uint32_t)(uintptr_t)actor->startupSoundNode);
        actor->startupSoundNode = (void *)(uintptr_t)G_SoundAt(soundId, *(CVector3 *)soundPosition, (intptr_t)actor);
#line 50
    }
}

void Playerai_StopSecondaryAttachedSound(void *player) {
    G_SoundStop((uint32_t)(uintptr_t)(((void *)((((SharedPlayer *)(player))->startupSoundNode)))));
#line 55
    (((SharedPlayer *)(player))->startupSoundNode) = 0;
}

void Playerai_StartTransitionState(void *player, s32 transitionParameter) {
    Player_SetPlayerState(player, player, 16);
}
