#ifndef WORLD_PLAYERAI_RESPAWNFRAGTAGPLAYER_H
#define WORLD_PLAYERAI_RESPAWNFRAGTAGPLAYER_H
#include "COMMON/RESOURCELOADSTATE.H"
/* Handle and bookkeeping words cleared together when releasing this resource. */
typedef struct ResourceLoadState {
    s32 handle;
    s32 state4;
    s32 state8;
} ResourceLoadState;
struct PlayerRespawnHealthView {
    char pad0[0x5EA];
    s16 health;
};
struct PlayerProfileStorage {
    char pad[8];
    s32 state; /* 0x08 */
    u8 reservedByteC;
    s8 resetSentinelByte;
    u8 reservedByteE, reservedByteBeforeProgress;
    s32 progress;
    u8 value14;
    u8 value15;
    u8 value16;
    char pad17;
    char slots[13];
    u8 pad25[0x6C - 0x25];
    s32 totals[3]; /* 0x6C */
    u8 unk78; /* individually cleared by Player_InitializeProfile */
    u8 unk79[2];
    u8 unk7B[2];
    u8 pad7D[0x94 - 0x7D];
    s32 counters[36]; /* 0x94 */
    u8 pad124[0x190 - 0x124];
};
extern void Playerai_ResetMotionAndSelectIdleAnimation(struct SharedPlayer *actor);
extern void Playerai_SelectMovementAnimation(struct SharedPlayer *object);
extern void Playerai_ReleasePlayerResource(ResourceLoadState *resourceLoadState);
extern void Playerai_EmptyMovementAnimationHook(void);
struct Player;
extern void Playerai_ToggleActionFlagMode(struct Player *player);
extern void Playerai_AdvanceCurrentRunEndState(void);
extern void Playerai_EmptyPlayerResourceHook(void);
extern void Playerai_EmptySurfaceHeightEffectHook(void);
extern void Playerai_UpdateStoredRunEndPlayer(void);
extern s32 Playerai_CountTrailingSpaces(s32 textAddress, s32 lastIndex);
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
