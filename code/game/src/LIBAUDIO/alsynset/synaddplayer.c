#include "LIBAUDIO/libaudio.h"


/* alSynAllocVoice, drafted from ultralib src/audio/synallocvoice.c: initialises a virtual voice from
   its config and binds it to a physical voice; a stolen physical voice is ramped to silence and
   stopped through two parameter updates on its channel filter. Returns whether one was bound. */

















 /* _allocatePVoice */

void alSynAddPlayer(ALSynth *synth, ALPlayer *audioPlayer) {
    s32 savedInterruptMask;
    savedInterruptMask = osSetIntMask(1);
    (((ALPlayer_s14 *)audioPlayer)->samplesLeft) = (s32) (((ALSynth4C *)synth)->curSamples);
    (((ALPlayer_s14 *)audioPlayer)->next) = (((ALSynth4C *)synth)->head);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET((((ALSynth4C *)synth)->head), (ALPlayer_s14 *)audioPlayer);
#else
#line 31
    (((ALSynth4C *)synth)->head) = (ALPlayer_s14 *)audioPlayer;
#endif
#line 32
    osSetIntMask(savedInterruptMask);
}

                 /* __allocParam */

s32 alSynAllocVoice(ALSynth *synth, ALVoice *voice, ALVoiceConfig *vc)
{
    ALSynth4C *drvr = (ALSynth4C *)synth;
    AudioAllocatedPhysicalVoiceView *pvoice = 0;
    AudioVoiceChannelFilterView *f;
    AudioVoiceAllocationUpdate *update;
    s32 stolen;

    voice->priority = vc->priority;
    voice->unityPitch = vc->unityPitch;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(voice->table, 0);
#else
#line 47
    voice->table = 0;
#endif
#line 48
    voice->fxBus = vc->fxBus;
    voice->state = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(voice->pvoice, 0);
#else
#line 50
    voice->pvoice = 0;
#endif
#line 51

    stolen = _allocatePVoice(drvr, &pvoice, vc->priority);

    if (pvoice) {
#if __SIZEOF_POINTER__ > 4
        f = GUEST_GET(pvoice->channelKnob, AudioVoiceChannelFilterView *);
#else
#line 55
        f = pvoice->channelKnob;
#endif
#line 56

        if (stolen) {
            pvoice->offset = 512;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(GUEST_GET(pvoice->vvoice, struct ALVoice_s *)->pvoice, 0);
#else
#line 59
            pvoice->vvoice->pvoice = 0;
#endif
#line 60

            update = __allocParam();
            update->delta = drvr->paramSamples;
            update->type = AL_FILTER_SET_VOLUME; /* AL_FILTER_SET_VOLUME */
            update->data.i = 0;
            update->moredata.i = pvoice->offset - 64;
#if __SIZEOF_POINTER__ > 4
            (*GUEST_GET(f->setParam, ALSetParam))(f, AL_FILTER_ADD_UPDATE, update); /* AL_FILTER_ADD_UPDATE */
#else
#line 66
            (*f->setParam)(f, AL_FILTER_ADD_UPDATE, update); /* AL_FILTER_ADD_UPDATE */
#endif
#line 67

            update = __allocParam();
            if (update) {
                update->delta = drvr->paramSamples + pvoice->offset;
                update->type = AL_FILTER_STOP_VOICE; /* AL_FILTER_STOP_VOICE */
#if __SIZEOF_POINTER__ > 4
                GUEST_SET_WORD(update->next, 0);
#else
#line 72
                update->next = 0;
#endif
#line 73
#if __SIZEOF_POINTER__ > 4
                (*GUEST_GET(f->setParam, ALSetParam))(f, AL_FILTER_ADD_UPDATE, update);
#else
#line 73
                (*f->setParam)(f, AL_FILTER_ADD_UPDATE, update);
#endif
#line 74
            } else {
            }
        } else {
            pvoice->offset = 0;
        }

#if __SIZEOF_POINTER__ > 4
        GUEST_SET(pvoice->vvoice, voice);
#else
#line 80
        pvoice->vvoice = voice;
#endif
#line 81
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(voice->pvoice, pvoice);
#else
#line 81
        voice->pvoice = pvoice;
#endif
#line 82
    }

    return (pvoice != 0);
}
