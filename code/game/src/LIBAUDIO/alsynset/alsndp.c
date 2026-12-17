#include "LIBAUDIO/libaudio.h"





void alSndpPlay(ALSndPlayer *soundPlayer) {
#if __SIZEOF_POINTER__ > 4
    s32 base = ((s32)GUEST_GET_WORD(soundPlayer->sndState));

    if ((GUEST_PTR((base + (soundPlayer->target * 0x30)), ALSoundState *))->state == 0) {
#else
#line 8
    s32 base = (s32)soundPlayer->sndState;

    if (((ALSoundState *) (base + (soundPlayer->target * 0x30)))->state == 0) {
#endif
#line 11
        ALSndpEvent p;
        __builtin_memset(&p, 0, sizeof(p));
        p.common.type = 0;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(p.common.state, base + soundPlayer->target * 0x30);
#else
#line 14
        p.common.state = (void *)(base + soundPlayer->target * 0x30);
#endif
#line 15
        alEvtqPostEvent(&soundPlayer->evtq, (s16 *)&p, 0);
    }
}





void alSndpSetFXMix(ALSndPlayer *soundPlayer, u8 effectMix) {
    ALSndpEventhandleEvent p;
    s32 acc;

#if __SIZEOF_POINTER__ > 4
    acc = ((s32)GUEST_GET_WORD(soundPlayer->sndState));
#else
#line 27
    acc = (s32)soundPlayer->sndState;
#endif
#line 28
    __builtin_memset(&p, 0, sizeof(p));
    p.fx.type = 8;
    acc += soundPlayer->target * 0x30;
    p.fx.mix = effectMix;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(p.fx.state, acc);
#else
#line 32
    p.fx.state = (struct ALSoundStatehandleEvent *)acc;
#endif
#line 33
    alEvtqPostEvent(&soundPlayer->evtq, (s16 *)&p, 0);
}
