#include "LIBAUDIO/libaudio.h"

/* alSynStartVoice_Alsynstartvoice.c */
void alSynStartVoice(ALSynth *synth, ALVoice *voice, ALWaveTable *waveTable) {
    s32 updateSampleTime;
    void *controlUpdate;
    void *voiceFilter;
    ALSetParam fn;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD((((ALVoice *)(voice))->pvoice))!= 0) {
#else
#line 10
    if ((((ALVoice *)(voice))->pvoice) != 0) {
#endif
#line 11
        controlUpdate = __allocParam();
        if (controlUpdate != 0) {
#if __SIZEOF_POINTER__ > 4
            updateSampleTime = (((struct ALSynth4C *)(synth))->paramSamples) + ((GUEST_GET(((ALVoice *) voice)->pvoice, struct PVoice_s *))->offset);
#else
#line 13
            updateSampleTime = (((struct ALSynth4C *)(synth))->paramSamples) + (((struct PVoice_s *) ((ALVoice *) voice)->pvoice)->offset);
#endif
#line 14
            ((AudioStartVoiceUpdate *)(controlUpdate))->type = AL_FILTER_START_VOICE;
#if __SIZEOF_POINTER__ > 4
            ((AudioStartVoiceUpdate *)(controlUpdate))->wave = GUEST_WORD(s32, waveTable);
#else
#line 15
            ((AudioStartVoiceUpdate *)(controlUpdate))->wave = GUEST_WORD(int, waveTable);
#endif
#line 16
            ((AudioStartVoiceUpdate *)(controlUpdate))->next = 0;
            ((AudioStartVoiceUpdate *)(controlUpdate))->delta = updateSampleTime;
            ((AudioStartVoiceUpdate *)(controlUpdate))->unity = ((ALVoice *)(voice))->unityPitch;
#if __SIZEOF_POINTER__ > 4
            voiceFilter = GUEST_GET(GUEST_GET(((ALVoice *) voice)->pvoice, struct PVoice_s *)->channelKnob, void *);
#else
#line 19
            voiceFilter = ((ALVoice *) voice)->pvoice->channelKnob;
#endif
#line 20
#if __SIZEOF_POINTER__ > 4
            fn = GUEST_GET_CB(((ALFilter_s14 *)(voiceFilter))->setParam, ALSetParam);
#else
#line 20
            fn = ((ALFilter_s14 *)(voiceFilter))->setParam;
#endif
#line 21
            fn(voiceFilter, AL_FILTER_ADD_UPDATE, controlUpdate);
        }
    }
}

/* 8025DE50_11.CPP */

/* 8025DE50_19.CPP */
/* 8025DE50_19.CPP */

#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Stale code jr ra; addiu sp,24; no instruction reads it. */
unsigned char g_alSynStartVoiceStaleCode[8] = { 0x03, 0xE0, 0x00, 0x08, 0x27, 0xBD, 0x00, 0x18 };
#endif

/* 8025DE50_9.CPP */
