#include <stdint.h>

#if defined(VERSION_US_REV1)
/* ROM-grounded data: rodata/unresolved/800CD4C4_unclaimed_CE0F0_unclaimed_CE104_unclaimed_CE10C_unclaimed_CE124_unclaimed_CE130_unclaimed_CE144_unclaimed_CE148_unclaimed_CE1F8_unclaimed_CE210_unclaimed_CE21C_unclaimed_CE230_unclaimed_CE234_unclaimed_CE29C_unclaimed_CE2B0_unclaimed_CE2B4_unclaimed_CE2D0_unclaimed_CE2D4_unclaimed_CE2F0_unclaimed_CE2F4_unclaimed_CE3C8_unclaimed_CE3DC_unclaimed_CE3E0_unclaimed_CE3FC_unclaimed_CE400_unclaimed_CE46C_unclaimed_CE480_unclaimed_CE484 */
extern char MovingAI_InitializeMotionDispatch[];
extern char MovingAI_InitializeDeviceHealth[];
extern char Triggered_StartTriggerAnimation[];
extern char Triggered_ClearCollisionAndActivate[];
extern char Triggered_EnableTriggeredActorState[];
extern char Triggered_DeactivateForSequence[];
extern char Triggered_DisableTriggeredActorState[];
extern char Triggered_SetPairedDefinitionBytes[];
extern char Link_RequestOwnerTrack[];
extern char Link_RequestGlobalTrack[];
extern char Link_DispatchTriggerAudio[];
extern char Link_PlayTriggerSoundCallback[];
extern char Link_SelectTriggerMusic[];
extern char Link_PlayTriggerSound[];
extern char Link_SetTriggerTrackCallback[];
extern char Link_SetTriggerTrack[];
#line 20
uintptr_t g_ConstantsEncodedWordsBlock4[35] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, (uintptr_t)MovingAI_InitializeMotionDispatch,
    (uintptr_t)MovingAI_InitializeDeviceHealth, 0x00000000, 0x00000000, (uintptr_t)Triggered_StartTriggerAnimation, 0x00000000, (uintptr_t)Triggered_ClearCollisionAndActivate, (uintptr_t)Triggered_EnableTriggeredActorState, (uintptr_t)Triggered_DeactivateForSequence,
    (uintptr_t)Triggered_DisableTriggeredActorState, (uintptr_t)Link_RequestOwnerTrack, (uintptr_t)Link_RequestGlobalTrack, (uintptr_t)Link_PlayTriggerSoundCallback, (uintptr_t)Link_PlayTriggerSound, (uintptr_t)Link_DispatchTriggerAudio, (uintptr_t)Link_SelectTriggerMusic, (uintptr_t)Link_SetTriggerTrackCallback,
    (uintptr_t)Link_SetTriggerTrack, (uintptr_t)Triggered_SetPairedDefinitionBytes, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000, 0x00000000,
};
#line 27

/* ROM-grounded data: src/rw_actor_state_entry_CE510_us_rev1.c */
extern char PlayerMatrix_ClearUnsupportedOpenFlag[];
extern char PlayerMatrix_UpdateOpeningDelay[];
#line 31
uintptr_t g_ConstantsEncodedWordsBlock11[3] = {
    0x00000000, (uintptr_t)PlayerMatrix_ClearUnsupportedOpenFlag, (uintptr_t)PlayerMatrix_UpdateOpeningDelay,
};
#line 34
#endif
