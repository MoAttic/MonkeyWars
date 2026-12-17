#include "LIBAUDIO/libaudio.h"





void alSndpSetPitch(ALSndPlayer *soundPlayer, f32 pitchBits) {
    ALSndpEventhandleEvent p;
    s32 acc;

    acc = ((SoundPlayerEventStateView *)soundPlayer)->eventTime;
    __builtin_memset(&p, 0, sizeof(p));
    p.pitch.type = 4;
    acc += ((SoundPlayerEventStateView *)soundPlayer)->frameSampleCount * 0x30;
    p.pitch.pitch = pitchBits;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(p.pitch.state, acc);
#else
#line 16
    p.pitch.state = (struct ALSoundStatehandleEvent *)acc;
#endif
#line 17
    alEvtqPostEvent(&((SoundPlayerEventStateView *)soundPlayer)->events, (s16 *)&p, 0);
}
