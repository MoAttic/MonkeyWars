#ifndef WORLD_PLAYERAI_RESPAWNFRAGTAGPLAYER_H
#define WORLD_PLAYERAI_RESPAWNFRAGTAGPLAYER_H
#include "COMMON/RESOURCELOADSTATE.H"
/* Handle and bookkeeping words cleared together when releasing this resource. */
typedef struct ResourceLoadState {
    void *handle;
    s32 state4;
    s32 state8;
} ResourceLoadState;
extern void Playerai_ResetMotionAndSelectIdleAnimation(struct SharedPlayer *actor);
extern void Playerai_SelectMovementAnimation(struct SharedPlayer *object);
extern void Playerai_ReleasePlayerResource(ResourceLoadState *resourceLoadState);
extern void Playerai_ToggleActionFlagMode(struct SharedPlayer *player);
extern void Playerai_AdvanceCurrentRunEndState(void);
extern void Playerai_UpdateStoredRunEndPlayer(void);
extern s32 Playerai_CountTrailingSpaces(const u8 *textAddress, s32 lastIndex);
#if defined(__has_include)
#endif
/* end of guest layout checks */

#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/LEVEL_ACTOR.H"
s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 requestedWeaponType);
void Playerai_RespawnFragTagPlayer(void *player);
void Playerai_SelectAlternateWeapon(SharedPlayer *player);
s32 Playerai_TryEnterLandedState(void *player, LevelActor *actor);
#endif
