
#if defined(VERSION_US_REV1)
extern char addrLow_Actionai_InitBreakableMotion[];
extern char addrLow_Action_ActivateBreakableState[];
extern char addrLow_Action_RequestStateOn[];
extern char addrLow_Actionai_EnableTrigger[];
extern char addrLow_Action_RequestStateOff[];
extern char addrLow_Actionai_DisableTrigger[];
extern char addrLow_Link_ClearActorFlagMask[];
extern char addrLow_Link_SetActorFlagMask[];
extern char addrLow_Link_RequestOwnerTrack[];
extern char addrLow_Link_RequestGlobalTrack[];
extern char addrLow_Link_DispatchTriggerAudio[];
extern char addrLow_Link_PlayTriggerSoundCallback[];
extern char addrLow_Link_SelectTriggerMusic[];
extern char addrLow_Link_PlayTriggerSound[];
extern char addrLow_Link_SetTriggerTrackCallback[];
extern char addrLow_Link_SetTriggerTrack[];
extern char addrLow_Link_ClearActorStateBit[];
extern char addrLow_Link_SetActorStateBit[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(k_ConstantsEncodedWordsBlock3, 4, 168)
".long 0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,addrLow_Actionai_InitBreakableMotion\n"
".long addrLow_Action_ActivateBreakableState,0x00000000,0x00000000,addrLow_Action_RequestStateOn,addrLow_Actionai_EnableTrigger,addrLow_Action_RequestStateOff,addrLow_Actionai_DisableTrigger,addrLow_Link_RequestOwnerTrack\n"
".long addrLow_Link_RequestGlobalTrack,addrLow_Link_ClearActorFlagMask,0x00000000,addrLow_Link_PlayTriggerSoundCallback,addrLow_Link_PlayTriggerSound,addrLow_Link_DispatchTriggerAudio,addrLow_Link_SelectTriggerMusic,addrLow_Link_SetTriggerTrackCallback\n"
".long addrLow_Link_SetTriggerTrack,addrLow_Link_ClearActorStateBit,0x00000000,addrLow_Link_SetActorStateBit,0x00000000,addrLow_Link_SetActorFlagMask,0x00000000,0x00000004\n"
".long 0x0004CCCC,0x00000002,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000,0x00000000\n"
".long 0x00000000,0x00000000\n"
N64C_ASM_DATA_END);
#else
#line 21
unsigned int k_ConstantsEncodedWordsBlock3[42] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, (unsigned int)addrLow_Actionai_InitBreakableMotion,
    (unsigned int)addrLow_Action_ActivateBreakableState, 0x00000000, 0x00000000, (unsigned int)addrLow_Action_RequestStateOn, (unsigned int)addrLow_Actionai_EnableTrigger, (unsigned int)addrLow_Action_RequestStateOff, (unsigned int)addrLow_Actionai_DisableTrigger, (unsigned int)addrLow_Link_RequestOwnerTrack,
    (unsigned int)addrLow_Link_RequestGlobalTrack, (unsigned int)addrLow_Link_ClearActorFlagMask, 0x00000000, (unsigned int)addrLow_Link_PlayTriggerSoundCallback, (unsigned int)addrLow_Link_PlayTriggerSound, (unsigned int)addrLow_Link_DispatchTriggerAudio, (unsigned int)addrLow_Link_SelectTriggerMusic, (unsigned int)addrLow_Link_SetTriggerTrackCallback,
    (unsigned int)addrLow_Link_SetTriggerTrack, (unsigned int)addrLow_Link_ClearActorStateBit, 0x00000000, (unsigned int)addrLow_Link_SetActorStateBit, 0x00000000, (unsigned int)addrLow_Link_SetActorFlagMask, 0x00000000, 0x00000004,
    0x0004CCCC, 0x00000002, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000,
    0x00000000, 0x00000000,
};
#endif
#line 29
#endif
