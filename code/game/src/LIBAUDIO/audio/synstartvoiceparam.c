#include "LIBAUDIO/libaudio.h"

/* alSynStartVoiceParams, drafted from ultralib src/audio/synstartvoiceparam.c (2.0I branch, no
   fxmix clamp): posts a start-voice-alt update carrying pitch, volume, pan, fx mix, wave table and
   the ramp time in samples to the voice's channel filter. The fx mix is declared signed, since the
   cartridge keeps the reference's fxmix < 0 negation, which an unsigned type would fold away. */
















void alSynStartVoiceParams(ALSynth *synth, ALVoice *v, ALWaveTable *w, f32 pitch, s16 vol, ALPan pan, u8 fxmix, ALMicroTime t)
{
    ALSynth4C *s = (ALSynth4C *)synth;
    ALStartParamAlt *update;
    AudioVoiceChannelFilterView *f;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(v->pvoice)) {
#else
#line 29
    if (v->pvoice) {
#endif
#line 30
        update = (ALStartParamAlt *)__allocParam();
        if (update == 0) { return; };

        if ((s8)fxmix < 0) {
            fxmix = -(s8)fxmix;
        }

#if __SIZEOF_POINTER__ > 4
        update->delta = s->paramSamples + GUEST_GET(v->pvoice, struct PVoice_s *)->offset;
#else
#line 37
        update->delta = s->paramSamples + v->pvoice->offset;
#endif
#line 38
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(update->next, 0);
#else
#line 38
        update->next = 0;
#endif
#line 39
        update->type = AL_FILTER_START_VOICE_ALT; /* AL_FILTER_START_VOICE_ALT */
        update->unity = v->unityPitch;
        update->pan = pan;
        update->volume = vol;
        update->fxMix = fxmix;
        update->pitch = pitch;
        update->samples = _timeToSamples(s, t);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(update->wave, w);
#else
#line 46
        update->wave = w;
#endif
#line 47

#if __SIZEOF_POINTER__ > 4
        f = GUEST_GET(GUEST_GET(v->pvoice, struct PVoice_s *)->channelKnob, AudioVoiceChannelFilterView *);
#else
#line 48
        f = v->pvoice->channelKnob;
#endif
#line 49
#if __SIZEOF_POINTER__ > 4
        (*GUEST_GET(f->setParam, ALSetParam))(f, AL_FILTER_ADD_UPDATE, update); /* AL_FILTER_ADD_UPDATE */
#else
#line 49
        (*f->setParam)(f, AL_FILTER_ADD_UPDATE, update); /* AL_FILTER_ADD_UPDATE */
#endif
#line 50
    }
}
