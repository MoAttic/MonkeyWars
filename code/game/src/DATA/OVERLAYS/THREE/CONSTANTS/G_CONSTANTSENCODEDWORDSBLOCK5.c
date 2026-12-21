#include <stdint.h>

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CD4C4_unclaimed_CE0F0_unclaimed_CE104_unclaimed_CE10C_unclaimed_CE124_unclaimed_CE130_unclaimed_CE144_unclaimed_CE148_unclaimed_CE1F8_unclaimed_CE210_unclaimed_CE21C_unclaimed_CE230_unclaimed_CE234_unclaimed_CE29C_unclaimed_CE2B0_unclaimed_CE2B4_unclaimed_CE2D0_unclaimed_CE2D4_unclaimed_CE2F0_unclaimed_CE2F4 */
extern char DamageAI_InitializeDispatch[];
extern char DamageAI_RequestCurrentActorState[];
extern char Device_RequestAndSetActiveState[];
extern char Device_EnableTriggerActor[];
extern char Link_ClearActorFlagMask[];
extern char Link_SetActorFlagMask[];
extern char Link_CaptureActorTransform[];
extern char Link_DeactivateActorState[];
extern char Link_ClearActorStateBit[];
extern char Link_SetActorStateBit[];
#line 14
struct {
    uintptr_t w0[27];
    unsigned short h1[30];
    unsigned int w2[8];
} D_blob_45a0bfc7f85d1dc84410 = {
    {
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
        (uintptr_t)DamageAI_InitializeDispatch, (uintptr_t)DamageAI_RequestCurrentActorState, 0x00000000, 0x00000000,
        (uintptr_t)Device_RequestAndSetActiveState, (uintptr_t)Device_EnableTriggerActor, (uintptr_t)Link_ClearActorStateBit, 0x00000000,
        (uintptr_t)Link_SetActorStateBit, 0x00000000, (uintptr_t)Link_ClearActorFlagMask, 0x00000000,
        (uintptr_t)Link_SetActorFlagMask, 0x00000000, (uintptr_t)Link_CaptureActorTransform, 0x00000000,
        (uintptr_t)Link_DeactivateActorState, 0x00000000, 0x420A3D70, 0x3FDD2F1C,
    },
    {
        0xFFFF, 0x0000, 0xFFFF, 0x0000, 0x06A5, 0x03E8, 0x06A6, 0x01F4, 0x06A7, 0x000A, 0xFFFF, 0x0000,
        0x06A6, 0x01F4, 0x06A7, 0x000A, 0xFFFF, 0x0000, 0x06B8, 0x03E8, 0x06BA, 0x01F4, 0x06BB, 0x000A,
        0xFFFF, 0x0000, 0xFFFF, 0x0000, 0xFFFF, 0x0000,
    },
    {
        0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    },
};
#line 36

/* ROM-grounded data: src/rw_actor_state_entry_CE3BC_us_rev1.c */
extern char MovingAI_ChooseTriggerDelay[];
extern char MovingAI_UpdateTriggerDelay[];
#line 40
uintptr_t g_ConstantsEncodedWordsBlock5[3] = {
    0x00000000, (uintptr_t)MovingAI_ChooseTriggerDelay, (uintptr_t)MovingAI_UpdateTriggerDelay,
};
#line 43
#endif
