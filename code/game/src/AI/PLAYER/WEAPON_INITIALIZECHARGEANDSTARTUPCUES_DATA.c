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



void Playerai_StartPrimaryAttachedSound(Shared_ActorView *actor, s32 soundId) {
    s32 viewAddress;
    void *soundPosition;

    viewAddress = ((s32)((uintptr_t)(actor->message)));
    if (viewAddress != 0) {
        soundPosition = (void *)((char *)&(((GameplayCamera *)(viewAddress)))->position);
#line 23
    } else {
        soundPosition = &actor->position;
    }
    if (g_world.frozen == 0 && g_gameSession.clockPaused == 0) {
        G_SoundStop((uint32_t)actor->weaponSoundHandle);
        actor->weaponSoundHandle = (s32)G_SoundAt(soundId, *(CVector3 *)soundPosition, (intptr_t)actor);
#line 29
    }
}

void Playerai_StopPrimaryAttachedSound(void *player) {
    G_SoundStop((uint32_t)(uintptr_t)(((void *)((((struct PlayerLoopingSoundHandleView *) ((s8 *) player))->primarySoundHandle)))));
#line 34
    (((struct PlayerLoopingSoundHandleView *) ((s8 *) player))->primarySoundHandle) = 0;
}

void Playerai_StartSecondaryAttachedSound(Shared_ActorView *actor, s32 soundId) {
    s32 viewAddress;
    void *soundPosition;

    if (g_world.frozen == 0 && g_gameSession.clockPaused == 0) {
        viewAddress = ((s32)((uintptr_t)(actor->message)));
        if (viewAddress != 0) {
            soundPosition = (void *)((char *)&(((GameplayCamera *)(viewAddress)))->position);
#line 45
        } else {
            soundPosition = &actor->position;
        }
        G_SoundStop((uint32_t)actor->weaponLoopSoundHandle);
        actor->weaponLoopSoundHandle = (s32)G_SoundAt(soundId, *(CVector3 *)soundPosition, (intptr_t)actor);
#line 50
    }
}

void Playerai_StopSecondaryAttachedSound(void *player) {
    G_SoundStop((uint32_t)(uintptr_t)(((void *)((((struct PlayerStartupSoundView *) ((s8 *) player))->startupSoundNode)))));
#line 55
    (((struct PlayerStartupSoundView *) ((s8 *) player))->startupSoundNode) = 0;
}

void Playerai_StartTransitionState(void *player, s32 transitionParameter) {
    (((struct PlayerWeaponTransitionParameterView *) ((s8 *) player))->transitionParameter) = transitionParameter;
    Player_SetPlayerState(player, player, 16);
}
