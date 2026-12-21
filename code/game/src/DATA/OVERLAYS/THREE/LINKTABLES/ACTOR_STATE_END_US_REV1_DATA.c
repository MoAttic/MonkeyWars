#include <stdint.h>

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/rw_actor_state_end_CE5B0_us_rev1.c */
unsigned int g_actorStateEnd_us_rev1[1] = {
    0xFFFFFFFF,
};

/* ROM-grounded data: rodata/unresolved/800CD4C4_unclaimed_CE0F0_unclaimed_CE104_unclaimed_CE10C_unclaimed_CE124_unclaimed_CE130_unclaimed_CE144_unclaimed_CE148_unclaimed_CE1F8_unclaimed_CE210_unclaimed_CE21C_unclaimed_CE230_unclaimed_CE234_unclaimed_CE29C_unclaimed_CE2B0_unclaimed_CE2B4_unclaimed_CE2D0_unclaimed_CE2D4_unclaimed_CE2F0_unclaimed_CE2F4_unclaimed_CE3C8_unclaimed_CE3DC_unclaimed_CE3E0_unclaimed_CE3FC_unclaimed_CE400_unclaimed_CE46C_unclaimed_CE480_unclaimed_CE484_unclaimed_CE51C_unclaimed_CE530_unclaimed_CE53C_unclaimed_CE550_unclaimed_CE55C_unclaimed_CE570_unclaimed_CE57C_unclaimed_CE590_unclaimed_CE59C_unclaimed_CE5B0_unclaimed_CE5B4 */
extern char Triggered_InitializeMotionState[];
extern char Triggered_ResetMotionState[];
extern char PlayerMatrix_RequestOpen[];
extern char PlayerMatrix_RequestClose[];
extern char PlayerMatrix_ActivateMotion[];
extern char PlayerMatrix_EnableEventActor[];
extern char PlayerMatrix_DeactivateMotion[];
extern char PlayerMatrix_DisableEventActor[];
extern char PlayerMatrix_EnableCollisionFlags[];
extern char PlayerMatrix_MarkOpenAndResetTimer[];
extern char PlayerMatrix_MarkCloseRequested[];
extern char PlayerMatrix_ClearCollisionBit[];
extern char Link_CaptureActorTransform[];
extern char Link_DeactivateActorState[];
#line 23
uintptr_t g_ActorStateEndUsRev1EncodedWords[31] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, (uintptr_t)Triggered_InitializeMotionState,
    (uintptr_t)Triggered_ResetMotionState, 0x00000000, 0x00000000, (uintptr_t)PlayerMatrix_RequestOpen, 0x00000000, (uintptr_t)PlayerMatrix_RequestClose, 0x00000000, (uintptr_t)PlayerMatrix_DeactivateMotion,
    (uintptr_t)PlayerMatrix_DisableEventActor, (uintptr_t)PlayerMatrix_ActivateMotion, (uintptr_t)PlayerMatrix_EnableEventActor, (uintptr_t)PlayerMatrix_EnableCollisionFlags, 0x00000000, (uintptr_t)PlayerMatrix_MarkOpenAndResetTimer, 0x00000000, (uintptr_t)PlayerMatrix_MarkCloseRequested,
    0x00000000, (uintptr_t)PlayerMatrix_ClearCollisionBit, 0x00000000, (uintptr_t)Link_CaptureActorTransform, 0x00000000, (uintptr_t)Link_DeactivateActorState, 0x00000000,
};
#line 29
#endif
