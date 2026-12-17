
#if defined(VERSION_US_REV1)
#ifndef RAGE_NO_SDK_AUDIO
extern char addrLow_Device_EnableTriggerActor[];
extern char addrLow_Link_ClearActorStateBit[];
unsigned int g_SeqplayerEncodedWordsBlock1[3] = {
#if __SIZEOF_POINTER__ > 4
    0x002056D0, 0x00279248, 0x00000000,
#else
#line 7
    (unsigned int)addrLow_Device_EnableTriggerActor, (unsigned int)addrLow_Link_ClearActorStateBit, 0x00000000,
#endif
#line 8
};
#endif
#endif
