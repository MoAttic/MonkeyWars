#include "PORT/GAME_AUDIO.H"
#include "COMMON/GAMEPLAY_SETTINGS.H"
#include "COMMON/GAMEPLAY_TRANSITION.H"
#include "COMMON/WEAPON_SCREEN_MESSAGE_OPERATIONS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "COMMON/AIPROFILE.H"
#include "COMMON/OBJB.H"
#include "TYPES.H"
#include "COMMON/GEOMETRY_BLEND_AND_INSTANCE_VIEWS.H"
#include "ENGINE/SCENE_DRAWOPAQUEACTORS.H"
#include "COMMON/ACTOR_DEFINITION.H"

/* Releases the two handles at offsets 0x11BC and 0x11C0 of an object: each goes to SoundVoicePool_StopNode
   with what SoundVoicePool_GetGlobalState returns, and each is then cleared. */



void Player_ReleaseObjectHandles(SharedPlayer *player) {
    G_SoundStop((uint32_t)(uintptr_t)(((void *)(player->firstHandle))));
    player->firstHandle = 0;
    G_SoundStop((uint32_t)(uintptr_t)(((void *)(player->startupSoundNode))));
#line 22
    player->startupSoundNode = 0;
}

/* Stores the second argument at 0x5E0 of the actor, calls Playerai_InitializePlayerHealth and Player_ResetPlayerWeapons on it, then starts sound g_world_AchieveUpdateresultsscreen for it through Scene_ChangeInstanceModel with 0x66, g_fragTagModelId or its type's entry of g_characterModelIds chosen by the options g_motionVisibilitySettings and g_resultExitPending.
   Adapted from Playerai_UpdateCharacterModel with a leading field store and two calls added and the g_gameSettings offsets changed to the symbols g_motionVisibilitySettings and g_resultExitPending. */


extern void Playerai_InitializePlayerHealth(void *);
extern void Player_ResetPlayerWeapons(void *);











void Player_StartPlayerAnimation(SharedPlayer *animatedPlayer, s32 animationState) {
    s32 modelResource;

    animatedPlayer->slot = animationState;
    Playerai_InitializePlayerHealth(animatedPlayer);
    Player_ResetPlayerWeapons(animatedPlayer);
    if (g_gameSettings.local == 0) {
        modelResource = 102;
    } else if (g_resultExitPending != 0 && (((Shared_PlayerSettingsRecord *)(animatedPlayer->record)))->fragTagEnabled != 0) {
#line 51
        modelResource = g_fragTagModelId;
    } else {
        modelResource = g_characterModelIds[(((ActorDefinitionHeader *)(animatedPlayer->actor.definition)))->character];
#line 54
        animatedPlayer->actor.renderPass = (((Shared_PlayerSettingsRecord *)(animatedPlayer->record)))->variant;
#line 55
    }
    ((void (*)(void *, void *, s32, s32))Scene_ChangeInstanceModel)(&g_world, animatedPlayer, modelResource, animatedPlayer->animationId);
}
