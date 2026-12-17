#include "LIBAUDIO/libaudio.h"





void alSndpStop(ALSndPlayer *soundPlayer) {
    s32 soundStateBase;
    ALSndpEvent stopEvent;

    soundStateBase = ((SoundPlayerEventStateView *)soundPlayer)->eventTime;
    __builtin_memset(&stopEvent, 0, sizeof(stopEvent));
    stopEvent.common.type = 1;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(stopEvent.common.state, soundStateBase + (((SoundPlayerEventStateView *)soundPlayer)->frameSampleCount * 0x30));
#else
#line 14
    stopEvent.common.state = (void *)(soundStateBase + (((SoundPlayerEventStateView *)soundPlayer)->frameSampleCount * 0x30));
#endif
#line 15
    alEvtqPostEvent(&((SoundPlayerEventStateView *)soundPlayer)->events, &stopEvent, 0);
}

