#include "LIBAUDIO/libaudio.h"












void alSynFreeVoice(ALSynth *synth, ALVoice *voice) {
    void *controlUpdate;
    void *voiceFilter;
    ALSetParam fn;
    s32 updateSampleTime;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD((((ALVoice *)(voice))->pvoice))!= 0) {
#else
#line 20
    if ((((ALVoice *)(voice))->pvoice) != 0) {
#endif
#line 21
#if __SIZEOF_POINTER__ > 4
        if (((GUEST_GET(((ALVoice *) voice)->pvoice, struct PVoice_s *))->offset) != 0) {
#else
#line 21
        if ((((struct PVoice_s *) ((ALVoice *) voice)->pvoice)->offset) != 0) {
#endif
#line 22
            controlUpdate = __allocParam();
            if (controlUpdate != 0) {
#if __SIZEOF_POINTER__ > 4
                updateSampleTime = (((struct ALSynth4C *)(synth))->paramSamples) + ((GUEST_GET(((ALVoice *) voice)->pvoice, struct PVoice_s *))->offset);
#else
#line 24
                updateSampleTime = (((struct ALSynth4C *)(synth))->paramSamples) + (((struct PVoice_s *) ((ALVoice *) voice)->pvoice)->offset);
#endif
#line 25
                ((AudioFreeVoiceUpdateView *)(controlUpdate))->type = AL_FILTER_FREE_VOICE;
                ((AudioFreeVoiceUpdateView *)(controlUpdate))->delta = updateSampleTime;
                ((AudioFreeVoiceUpdateView *)(controlUpdate))->pvoice = ((ALVoice *)(voice))->pvoice;
#if __SIZEOF_POINTER__ > 4
                voiceFilter = GUEST_GET(GUEST_GET(((ALVoice *) voice)->pvoice, struct PVoice_s *)->channelKnob, void *);
#else
#line 28
                voiceFilter = ((ALVoice *) voice)->pvoice->channelKnob;
#endif
#line 29
#if __SIZEOF_POINTER__ > 4
                fn = GUEST_GET_CB(((ALFilter_s14 *)(voiceFilter))->setParam, ALSetParam);
#else
#line 29
                fn = ((ALFilter_s14 *)(voiceFilter))->setParam;
#endif
#line 30
                fn(voiceFilter, AL_FILTER_ADD_UPDATE, controlUpdate);
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(((ALVoice *)(voice))->pvoice, 0);
#else
#line 31
                ((ALVoice *)(voice))->pvoice = 0;
#endif
#line 32
            }
        } else {
#if __SIZEOF_POINTER__ > 4
            _freePVoice(GUEST_WORD(s32, synth), ((s32)GUEST_GET_WORD(((ALVoice *)(voice))->pvoice)));
#else
#line 34
            _freePVoice((s32) synth, GUEST_WORD(int, ((ALVoice *)(voice))->pvoice));
#endif
#line 35
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(((ALVoice *)(voice))->pvoice, 0);
#else
#line 35
            ((ALVoice *)(voice))->pvoice = 0;
#endif
#line 36
        }
    }
}
