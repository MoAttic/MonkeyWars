#include "LIBAUDIO/libaudio.h"

void alSndpSetSound(ALSndPlayer *soundPlayer, s16 soundId) {
    soundPlayer->target = (s32) soundId;
}


void alSndpSetVol(ALSndPlayer *soundPlayer, s16 eventVolume) {
    union ALSndpEventhandleEvent p;
    s32 acc;

#if __SIZEOF_POINTER__ > 4
    acc = ((s32)GUEST_GET_WORD(soundPlayer->sndState));
#else
#line 12
    acc = (s32)soundPlayer->sndState;
#endif
#line 13
    __builtin_memset(&p, 0, sizeof(p));
    p.vol.type = 3;
    acc += soundPlayer->target * 0x30;
    p.vol.vol = eventVolume;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(p.vol.state, acc);
#else
#line 17
    p.vol.state = (struct ALSoundStatehandleEvent *)acc;
#endif
#line 18
    alEvtqPostEvent(&soundPlayer->evtq, (s16 *)&p, 0);
}

