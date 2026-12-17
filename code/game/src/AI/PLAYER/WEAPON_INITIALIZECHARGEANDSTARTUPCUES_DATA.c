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


extern s32 *SoundVoicePool_GetGlobalState(void);
extern s32 SoundVoicePool_StopNode(void *, void *);

void Playerai_StartPrimaryAttachedSound(Shared_ActorView *actor, s32 soundId) {
    s32 viewAddress;
    void *soundPosition;

#if __SIZEOF_POINTER__ > 4
    viewAddress = ((s32)GUEST_GET_WORD(actor->message));
    if (viewAddress != 0) {
        soundPosition = (void *)((char *)&(GUEST_PTR(viewAddress, GameplayCamera *))->position);
#else
#line 20
    viewAddress = (s32) actor->message;
    if (viewAddress != 0) {
        soundPosition = (void *)((char *)&((GameplayCamera *)viewAddress)->position);
#endif
#line 23
    } else {
        soundPosition = &actor->position;
    }
    if (g_world.frozen == 0 && g_gameSession.clockPaused == 0) {
#if __SIZEOF_POINTER__ > 4
        SoundVoicePool_StopNode(SoundVoicePool_GetGlobalState(), GUEST_PTR(actor->weaponSoundHandle, void *));
        actor->weaponSoundHandle = GUEST_WORD(s32, SoundVoicePool_PlaySpatialSound((void *)SoundVoicePool_GetGlobalState(), soundId, soundPosition, soundPosition, GUEST_WORD(s32, actor)));
#else
#line 27
        SoundVoicePool_StopNode(SoundVoicePool_GetGlobalState(), (void *)actor->weaponSoundHandle);
        actor->weaponSoundHandle = (s32)SoundVoicePool_PlaySpatialSound((void *)SoundVoicePool_GetGlobalState(), soundId, soundPosition, soundPosition, (s32)actor);
#endif
#line 29
    }
}

void Playerai_StopPrimaryAttachedSound(void *player) {
#if __SIZEOF_POINTER__ > 4
    SoundVoicePool_StopNode(SoundVoicePool_GetGlobalState(), GUEST_PTR((((struct PlayerLoopingSoundHandleView *) ((s8 *) player))->primarySoundHandle), void *));
#else
#line 33
    SoundVoicePool_StopNode(SoundVoicePool_GetGlobalState(), (void *)(((struct PlayerLoopingSoundHandleView *) ((s8 *) player))->primarySoundHandle));
#endif
#line 34
    (((struct PlayerLoopingSoundHandleView *) ((s8 *) player))->primarySoundHandle) = 0;
}

void Playerai_StartSecondaryAttachedSound(Shared_ActorView *actor, s32 soundId) {
    s32 viewAddress;
    void *soundPosition;

    if (g_world.frozen == 0 && g_gameSession.clockPaused == 0) {
#if __SIZEOF_POINTER__ > 4
        viewAddress = ((s32)GUEST_GET_WORD(actor->message));
        if (viewAddress != 0) {
            soundPosition = (void *)((char *)&(GUEST_PTR(viewAddress, GameplayCamera *))->position);
#else
#line 42
        viewAddress = (s32) actor->message;
        if (viewAddress != 0) {
            soundPosition = (void *)((char *)&((GameplayCamera *)viewAddress)->position);
#endif
#line 45
        } else {
            soundPosition = &actor->position;
        }
#if __SIZEOF_POINTER__ > 4
        SoundVoicePool_StopNode(SoundVoicePool_GetGlobalState(), GUEST_PTR(actor->weaponLoopSoundHandle, void *));
        actor->weaponLoopSoundHandle = GUEST_WORD(s32, SoundVoicePool_PlaySpatialSound((void *)SoundVoicePool_GetGlobalState(), soundId, soundPosition, soundPosition, GUEST_WORD(s32, actor)));
#else
#line 48
        SoundVoicePool_StopNode(SoundVoicePool_GetGlobalState(), (void *)actor->weaponLoopSoundHandle);
        actor->weaponLoopSoundHandle = (s32)SoundVoicePool_PlaySpatialSound((void *)SoundVoicePool_GetGlobalState(), soundId, soundPosition, soundPosition, (s32)actor);
#endif
#line 50
    }
}

void Playerai_StopSecondaryAttachedSound(void *player) {
#if __SIZEOF_POINTER__ > 4
    SoundVoicePool_StopNode(SoundVoicePool_GetGlobalState(), GUEST_PTR((((struct PlayerStartupSoundView *) ((s8 *) player))->startupSoundNode), void *));
#else
#line 54
    SoundVoicePool_StopNode(SoundVoicePool_GetGlobalState(), (void *)(((struct PlayerStartupSoundView *) ((s8 *) player))->startupSoundNode));
#endif
#line 55
    (((struct PlayerStartupSoundView *) ((s8 *) player))->startupSoundNode) = 0;
}

void Playerai_StartTransitionState(void *player, s32 transitionParameter) {
    (((struct PlayerWeaponTransitionParameterView *) ((s8 *) player))->transitionParameter) = transitionParameter;
    Player_SetPlayerState(player, player, 16);
}
