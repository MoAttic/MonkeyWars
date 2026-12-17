#include "LIBAUDIO/libaudio.h"












void alSynSetVol(ALSynth *synth, ALVoice *voice, s16 targetVolume, ALMicroTime rampTime) {
    s32 updateSampleTime;
    void *controlUpdate;
    void *voiceFilter;
    ALSetParam fn;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD((((ALVoice *)(voice))->pvoice))!= 0) {
#else
#line 20
    if ((((ALVoice *)(voice))->pvoice) != 0) {
#endif
#line 21
        controlUpdate = __allocParam();
        if (controlUpdate != 0) {
#if __SIZEOF_POINTER__ > 4
            updateSampleTime = (((struct ALSynth4C *)(synth))->paramSamples) + ((GUEST_GET(((ALVoice *) voice)->pvoice, struct PVoice_s *))->offset);
#else
#line 23
            updateSampleTime = (((struct ALSynth4C *)(synth))->paramSamples) + (((struct PVoice_s *) ((ALVoice *) voice)->pvoice)->offset);
#endif
#line 24
            ((AudioVolumeControlUpdate *)(controlUpdate))->type = AL_FILTER_SET_VOLUME;
            ((AudioVolumeControlUpdate *)(controlUpdate))->volume = (s32) targetVolume;
            ((AudioVolumeControlUpdate *)(controlUpdate))->delta = updateSampleTime;
            ((AudioVolumeControlUpdate *)(controlUpdate))->samples = _timeToSamples(synth, rampTime);
            ((AudioVolumeControlUpdate *)(controlUpdate))->next = 0;
#if __SIZEOF_POINTER__ > 4
            voiceFilter = GUEST_GET(GUEST_GET(((ALVoice *) voice)->pvoice, struct PVoice_s *)->channelKnob, void *);
#else
#line 29
            voiceFilter = ((ALVoice *) voice)->pvoice->channelKnob;
#endif
#line 30
#if __SIZEOF_POINTER__ > 4
            fn = GUEST_GET_CB(((ALFilter_s14 *)(voiceFilter))->setParam, ALSetParam);
#else
#line 30
            fn = ((ALFilter_s14 *)(voiceFilter))->setParam;
#endif
#line 31
            fn(voiceFilter, AL_FILTER_ADD_UPDATE, controlUpdate);
        }
    }
}

