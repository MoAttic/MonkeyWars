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
extern void Playerai_EmptyMovementAnimationHook(void);
extern void Playerai_ToggleActionFlagMode(struct SharedPlayer *player);
extern void Playerai_AdvanceCurrentRunEndState(void);
extern void Playerai_EmptyPlayerResourceHook(void);
extern void Playerai_EmptySurfaceHeightEffectHook(void);
extern void Playerai_UpdateStoredRunEndPlayer(void);
extern s32 Playerai_CountTrailingSpaces(const u8 *textAddress, s32 lastIndex);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
