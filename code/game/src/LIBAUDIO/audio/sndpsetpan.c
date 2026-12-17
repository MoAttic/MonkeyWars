#include "LIBAUDIO/libaudio.h"





void alSndpSetPan(ALSndPlayer *soundPlayer, ALPan pan) {
    ALSndpEventhandleEvent p;
    s32 acc;

    acc = ((SoundPlayerEventStateView *)soundPlayer)->eventTime;
    __builtin_memset(&p, 0, sizeof(p));
    p.pan.type = 2;
    p.pan.pan = pan;
    acc += ((SoundPlayerEventStateView *)soundPlayer)->frameSampleCount * 0x30;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(p.pan.state, acc);
#else
#line 16
    p.pan.state = (struct ALSoundStatehandleEvent *)acc;
#endif
#line 17
    alEvtqPostEvent(&((SoundPlayerEventStateView *)soundPlayer)->events, (s16 *)&p, 0);
}
