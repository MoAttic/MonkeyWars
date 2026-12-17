#include "LIBAUDIO/libaudio.h"












void alSynSetFXMix(ALSynth *synth, ALVoice *voice, u8 effectMix) {
    s32 updateSampleTime;
    s32 mixMagnitude;
    void *controlUpdate;
    void *voiceFilter;
    ALSetParam fn;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD((((ALVoice *)(voice))->pvoice))!= 0) {
#else
#line 21
    if ((((ALVoice *)(voice))->pvoice) != 0) {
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
            ((AudioIntegerControlUpdate *)(controlUpdate))->type = AL_FILTER_SET_FXAMT;
            ((AudioIntegerControlUpdate *)(controlUpdate))->delta = updateSampleTime;
            if ((s8)effectMix < 0) {
                mixMagnitude = -(s8)effectMix;
            } else {
                mixMagnitude = (u8) effectMix;
            }
            ((AudioIntegerControlUpdate *)(controlUpdate))->value = mixMagnitude;
            ((AudioIntegerControlUpdate *)(controlUpdate))->next = 0;
#if __SIZEOF_POINTER__ > 4
            voiceFilter = GUEST_GET(GUEST_GET(((ALVoice *) voice)->pvoice, struct PVoice_s *)->channelKnob, void *);
#else
#line 34
            voiceFilter = ((ALVoice *) voice)->pvoice->channelKnob;
#endif
#line 35
#if __SIZEOF_POINTER__ > 4
            fn = GUEST_GET_CB(((ALFilter_s14 *)(voiceFilter))->setParam, ALSetParam);
#else
#line 35
            fn = ((ALFilter_s14 *)(voiceFilter))->setParam;
#endif
#line 36
            fn(voiceFilter, AL_FILTER_ADD_UPDATE, controlUpdate);
        }
    }
}












void alSynSetPan(ALSynth *synth, ALVoice *voice, ALPan pan) {
    s32 updateSampleTime;
    void *controlUpdate;
    void *voiceFilter;
    ALSetParam fn;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD((((ALVoice *)(voice))->pvoice))!= 0) {
#else
#line 58
    if ((((ALVoice *)(voice))->pvoice) != 0) {
#endif
#line 59
        controlUpdate = __allocParam();
        if (controlUpdate != 0) {
#if __SIZEOF_POINTER__ > 4
            updateSampleTime = (((struct ALSynth4C *)(synth))->paramSamples) + ((GUEST_GET(((ALVoice *) voice)->pvoice, struct PVoice_s *))->offset);
#else
#line 61
            updateSampleTime = (((struct ALSynth4C *)(synth))->paramSamples) + (((struct PVoice_s *) ((ALVoice *) voice)->pvoice)->offset);
#endif
#line 62
            ((AudioIntegerControlUpdate *)(controlUpdate))->type = AL_FILTER_SET_PAN;
            ((AudioIntegerControlUpdate *)(controlUpdate))->value = pan;
            ((AudioIntegerControlUpdate *)(controlUpdate))->next = 0;
            ((AudioIntegerControlUpdate *)(controlUpdate))->delta = updateSampleTime;
#if __SIZEOF_POINTER__ > 4
            voiceFilter = GUEST_GET(GUEST_GET(((ALVoice *) voice)->pvoice, struct PVoice_s *)->channelKnob, void *);
#else
#line 66
            voiceFilter = ((ALVoice *) voice)->pvoice->channelKnob;
#endif
#line 67
#if __SIZEOF_POINTER__ > 4
            fn = GUEST_GET_CB(((ALFilter_s14 *)(voiceFilter))->setParam, ALSetParam);
#else
#line 67
            fn = ((ALFilter_s14 *)(voiceFilter))->setParam;
#endif
#line 68
            fn(voiceFilter, AL_FILTER_ADD_UPDATE, controlUpdate);
        }
    }
}












void alSynSetPitch(ALSynth *synth, ALVoice *voice, f32 pitchRatio) {
    s32 updateSampleTime;
    void *controlUpdate;
    void *voiceFilter;
    ALSetParam fn;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD((((ALVoice *)(voice))->pvoice))!= 0) {
#else
#line 90
    if ((((ALVoice *)(voice))->pvoice) != 0) {
#endif
#line 91
        controlUpdate = __allocParam();
        if (controlUpdate != 0) {
#if __SIZEOF_POINTER__ > 4
            updateSampleTime = (((struct ALSynth4C *)(synth))->paramSamples) + ((GUEST_GET(((ALVoice *) voice)->pvoice, struct PVoice_s *))->offset);
#else
#line 93
            updateSampleTime = (((struct ALSynth4C *)(synth))->paramSamples) + (((struct PVoice_s *) ((ALVoice *) voice)->pvoice)->offset);
#endif
#line 94
            ((AudioPitchControlUpdate *)(controlUpdate))->type = AL_FILTER_SET_PITCH;
            ((AudioPitchControlUpdate *)(controlUpdate))->pitch = pitchRatio;
            ((AudioPitchControlUpdate *)(controlUpdate))->next = 0;
            ((AudioPitchControlUpdate *)(controlUpdate))->delta = updateSampleTime;
#if __SIZEOF_POINTER__ > 4
            voiceFilter = GUEST_GET(GUEST_GET(((ALVoice *) voice)->pvoice, struct PVoice_s *)->channelKnob, void *);
#else
#line 98
            voiceFilter = ((ALVoice *) voice)->pvoice->channelKnob;
#endif
#line 99
#if __SIZEOF_POINTER__ > 4
            fn = GUEST_GET_CB(((ALFilter_s14 *)(voiceFilter))->setParam, ALSetParam);
#else
#line 99
            fn = ((ALFilter_s14 *)(voiceFilter))->setParam;
#endif
#line 100
            fn(voiceFilter, AL_FILTER_ADD_UPDATE, controlUpdate);
        }
    }
}
