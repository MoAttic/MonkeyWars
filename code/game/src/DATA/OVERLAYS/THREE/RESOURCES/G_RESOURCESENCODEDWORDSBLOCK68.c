
#if defined(VERSION_US_REV1)
extern char addrLow_Link_DispatchTriggerAudio[];
extern char addrLow_Link_PlayTriggerSoundCallback[];
extern char addrLow_Link_PlayTriggerSound[];
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_ResourcesEncodedWordsBlock68, 4, 12)
".long addrLow_Link_PlayTriggerSoundCallback,addrLow_Link_PlayTriggerSound,addrLow_Link_DispatchTriggerAudio\n"
N64C_ASM_DATA_END);
#else
#line 6
unsigned int g_ResourcesEncodedWordsBlock68[3] = {
    (unsigned int)addrLow_Link_PlayTriggerSoundCallback, (unsigned int)addrLow_Link_PlayTriggerSound, (unsigned int)addrLow_Link_DispatchTriggerAudio,
};
#endif
#line 9
#endif
