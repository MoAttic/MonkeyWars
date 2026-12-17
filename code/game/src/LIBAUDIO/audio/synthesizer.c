#include "LIBAUDIO/libaudio.h"


       /* alHeapDBAlloc */
extern void alSaveNew(ALSave *);

                             /* alSaveNew */
extern void alAuxBusNew(ALAuxBus_s *, void *, s32);

              /* alAuxBusNew */
extern void alMainBusNew(ALMainBus_s *, void *, s32);

             /* alMainBusNew */


 /* alSynAllocFX */
extern s32 alMainBusParam(void *, s32, void *);

                   /* alMainBusParam */


                   /* alLink */
extern void alLoadNew(ALLoadFilter *, ALDMANew, ALHeap *);

   /* alLoadNew */

                   /* alLoadParam */


              /* alResampleNew */


                   /* alResampleParam */


               /* alEnvmixerNew */

                   /* alEnvmixerParam */


                   /* alAuxBusParam */


 /* alGlobals */

s32 _timeToSamplesNoRound(ALSynth *synth, s32 microseconds);

         /* _timeToSamplesNoRound */
void _collectPVoices(void *synth);


                   /* alSaveParam */

void alSynNew(ALSynth *drvr, ALSynConfig *c)
{
    s32 i;
    PVoice_s *pv;
    PVoice_s *pvoices;
#if __SIZEOF_POINTER__ > 4
    ALHeap *hp = GUEST_GET(c->heap, ALHeap *);
#else
#line 59
    ALHeap *hp = c->heap;
#endif
#line 60
    ALSave *save;
    ALFilter_s14 *sources;
    ALParam_s1C *params;
    ALParam_s1C *paramPtr;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(drvr->head, 0);
#else
#line 65
    drvr->head = 0;
#endif
#line 66
    drvr->numPVoices = c->maxPVoices;
    drvr->curSamples = 0;
    drvr->paramSamples = 0;
    drvr->outputRate = c->outputRate;
    drvr->maxOutSamples = 160;
#if __SIZEOF_POINTER__ > 4
    drvr->dma = c->dmaproc;
#else
#line 71
    drvr->dma = (ALDMANew)c->dmaproc;
#endif
#line 72

    save = alHeapDBAlloc(0, 0, hp, 1, sizeof(ALSave));
    alSaveNew(save);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(drvr->outputFilter, (ALFilter_s14 *)save);
#else
#line 75
    drvr->outputFilter = (ALFilter_s14 *)save;
#endif
#line 76

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(drvr->auxBus, alHeapDBAlloc(0, 0, hp, 1, sizeof(ALAuxBus_s)));
#else
#line 77
    drvr->auxBus = alHeapDBAlloc(0, 0, hp, 1, sizeof(ALAuxBus_s));
#endif
#line 78
    drvr->maxAuxBusses = 1;
    sources = alHeapDBAlloc(0, 0, hp, c->maxPVoices, sizeof(ALFilter_s14 *));
#if __SIZEOF_POINTER__ > 4
    alAuxBusNew(GUEST_GET(drvr->auxBus, ALAuxBus_s *), sources, c->maxPVoices);
#else
#line 80
    alAuxBusNew(drvr->auxBus, sources, c->maxPVoices);
#endif
#line 81

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(drvr->mainBus, alHeapDBAlloc(0, 0, hp, 1, sizeof(ALMainBus_s)));
#else
#line 82
    drvr->mainBus = alHeapDBAlloc(0, 0, hp, 1, sizeof(ALMainBus_s));
#endif
#line 83
    sources = alHeapDBAlloc(0, 0, hp, c->maxPVoices, sizeof(ALFilter_s14 *));
#if __SIZEOF_POINTER__ > 4
    alMainBusNew(GUEST_GET(drvr->mainBus, ALMainBus_s *), sources, c->maxPVoices);
#else
#line 84
    alMainBusNew(drvr->mainBus, sources, c->maxPVoices);
#endif
#line 85

    if (c->fxType != 0) {
        alSynAllocFX(drvr, 0, c, hp);
    } else
#if __SIZEOF_POINTER__ > 4
        alMainBusParam(GUEST_GET(drvr->mainBus, void *), 2, &GUEST_GET(drvr->auxBus, struct ALAuxBus_s *)[0]); /* AL_FILTER_ADD_SOURCE */
#else
#line 89
        alMainBusParam(drvr->mainBus, 2, &drvr->auxBus[0]); /* AL_FILTER_ADD_SOURCE */
#endif
#line 90

#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(drvr->pFreeList.next, 0);
#else
#line 91
    drvr->pFreeList.next = 0;
#endif
#line 92
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(drvr->pFreeList.prev, 0);
#else
#line 92
    drvr->pFreeList.prev = 0;
#endif
#line 93
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(drvr->pLameList.next, 0);
#else
#line 93
    drvr->pLameList.next = 0;
#endif
#line 94
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(drvr->pLameList.prev, 0);
#else
#line 94
    drvr->pLameList.prev = 0;
#endif
#line 95
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(drvr->pAllocList.next, 0);
#else
#line 95
    drvr->pAllocList.next = 0;
#endif
#line 96
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(drvr->pAllocList.prev, 0);
#else
#line 96
    drvr->pAllocList.prev = 0;
#endif
#line 97

    pvoices = alHeapDBAlloc(0, 0, hp, c->maxPVoices, sizeof(PVoice_s));
    for (i = 0; i < c->maxPVoices; i++) {
        pv = &pvoices[i];
        alLink((ListLink *)pv, &drvr->pFreeList);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(pv->vvoice, 0);
#else
#line 102
        pv->vvoice = 0;
#endif
#line 103

#if __SIZEOF_POINTER__ > 4
        alLoadNew(&pv->decoder, GUEST_GET_CB(drvr->dma, ALDMANew), hp);
#else
#line 104
        alLoadNew(&pv->decoder, drvr->dma, hp);
#endif
#line 105
        alLoadParam(&pv->decoder, 1, 0); /* AL_FILTER_SET_SOURCE */

#if __SIZEOF_POINTER__ > 4
        alResampleNew(&pv->resampler, GUEST_WORD(s32, hp));
        alResampleParam(&pv->resampler, 1, GUEST_WORD(s32, &pv->decoder));
#else
#line 107
        alResampleNew(&pv->resampler, GUEST_WORD(int, hp));
        alResampleParam(&pv->resampler, 1, GUEST_WORD(int, &pv->decoder));
#endif
#line 109

        alEnvmixerNew(&pv->envmixer, hp);
        alEnvmixerParam(&pv->envmixer, 1, &pv->resampler);

#if __SIZEOF_POINTER__ > 4
        alAuxBusParam(GUEST_GET(drvr->auxBus, struct ALAuxBus_s *), 2, GUEST_WORD(s32, &pv->envmixer));
#else
#line 113
        alAuxBusParam(drvr->auxBus, 2, GUEST_WORD(int, &pv->envmixer));
#endif
#line 114

#if __SIZEOF_POINTER__ > 4
        GUEST_SET(pv->channelKnob, (ALFilter_s14 *)&pv->envmixer);
#else
#line 115
        pv->channelKnob = (ALFilter_s14 *)&pv->envmixer;
#endif
#line 116
    }

#if __SIZEOF_POINTER__ > 4
    alSaveParam(save, 1, GUEST_GET(drvr->mainBus, struct ALFilter_s14 *));
#else
#line 118
    alSaveParam(save, 1, drvr->mainBus);
#endif
#line 119

    params = alHeapDBAlloc(0, 0, hp, c->maxUpdates, sizeof(ALParam_s1C));
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(drvr->paramList, 0);
#else
#line 121
    drvr->paramList = 0;
#endif
#line 122
    for (i = 0; i < c->maxUpdates; i++) {
        paramPtr = &params[i];
        paramPtr->next = drvr->paramList;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(drvr->paramList, paramPtr);
#else
#line 125
        drvr->paramList = paramPtr;
#endif
#line 126
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(drvr->heap, hp);
#else
#line 127
    drvr->heap = hp;
#endif
#line 128
}

             /* _collectPVoices */

Acmd *alAudioFrame(Acmd *cmdList, s32 *cmdLen, s16 *outBuf, s32 outLen)
{
    ALPlayer_s14 *client;
    ALFilter_sC *output;
#if __SIZEOF_POINTER__ > 4
    ALSynth4C *drvr = &GUEST_GET(g_audioGlobals, ALGlobals *)->drvr;
#else
#line 136
    ALSynth4C *drvr = &g_audioGlobals->drvr;
#endif
    s16 tmp = 0;
    Acmd *cmdlEnd = cmdList;
    Acmd *cmdPtr;
    s32 nOut;
    s16 *lOutBuf = outBuf;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(drvr->head)== 0) {
#else
#line 143
    if (drvr->head == 0) {
#endif
#line 144
        *cmdLen = 0;
        return cmdList;
    }

    for (drvr->paramSamples = __nextSampleTime(drvr, &client);
         drvr->paramSamples - drvr->curSamples < outLen;
         drvr->paramSamples = __nextSampleTime(drvr, &client)) {
        drvr->paramSamples &= ~0xf;
#if __SIZEOF_POINTER__ > 4
        client->samplesLeft += _timeToSamplesNoRound(drvr, (*GUEST_GET_CB(client->handler, ALVoiceHandler))(client));
#else
#line 152
        client->samplesLeft += _timeToSamplesNoRound(drvr, (*client->handler)(client));
#endif
#line 153
    }
    drvr->paramSamples &= ~0xf;

    while (outLen > 0) {
        nOut = ((drvr->maxOutSamples) < (outLen) ? (drvr->maxOutSamples) : (outLen));

        cmdPtr = cmdlEnd;
        aSegment(cmdPtr++, 0, 0);

#if __SIZEOF_POINTER__ > 4
        output = GUEST_GET(drvr->outputFilter, ALFilter_sC *);
#else
#line 162
        output = drvr->outputFilter;
#endif
#line 163
#if __SIZEOF_POINTER__ > 4
        (*GUEST_GET(output->setParam, ALSetParam))(output, 6, lOutBuf); /* AL_FILTER_SET_DRAM */
#else
#line 163
        (*output->setParam)(output, 6, lOutBuf); /* AL_FILTER_SET_DRAM */
#endif
#line 164
#if __SIZEOF_POINTER__ > 4
        cmdlEnd = (*GUEST_GET(output->handler, ALCmdHandler))(output, &tmp, nOut, drvr->curSamples, cmdPtr);
#else
#line 164
        cmdlEnd = (*output->handler)(output, &tmp, nOut, drvr->curSamples, cmdPtr);
#endif
#line 165

        outLen -= nOut;
        lOutBuf += nOut << 1;
        drvr->curSamples += nOut;
    }

    *cmdLen = (s32)(cmdlEnd - cmdList);
    _collectPVoices(drvr);
    return cmdlEnd;
}

void *__allocParam(void) {
    void *head;
    void *param;

#if __SIZEOF_POINTER__ > 4
    head = GUEST_GET(GUEST_GET(g_audioGlobals, ALGlobals *)->drvr.paramList, void *);
#else
#line 180
    head = g_audioGlobals->drvr.paramList;
#endif
#line 181
    param = 0;
    if (head != 0) {
        param = head;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(GUEST_GET(g_audioGlobals, ALGlobals *)->drvr.paramList, GUEST_GET(*(N64cGuestPtr *)param, void *));
        GUEST_SET(*(N64cGuestPtr *)param, 0);
#else
#line 184
        g_audioGlobals->drvr.paramList = *(void **)param;
        *(void **)param = 0;
#endif
#line 186
    }
    return param;
}

void __freeParam(void *parameterStorage) {
    struct ALParam_s1C *parameter = parameterStorage;
#if __SIZEOF_POINTER__ > 4
    ALGlobals *head = GUEST_GET(g_audioGlobals, ALGlobals *);
#else
#line 192
    ALGlobals *head = g_audioGlobals;
#endif
    parameter->next = head->drvr.paramList;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(head->drvr.paramList, parameterStorage);
#else
#line 194
    head->drvr.paramList = parameterStorage;
#endif
#line 195
}

void _freePVoice(s32 synth, s32 listLink) {
#if __SIZEOF_POINTER__ > 4
    alUnlink(GUEST_PTR(listLink, ListLink *));
#else
#line 198
    alUnlink((ListLink *)listLink);
#endif
#line 199
#if __SIZEOF_POINTER__ > 4
    alLink(GUEST_PTR(listLink, ALLink *), GUEST_PTR(synth + 0x14, ALLink *));
#else
#line 199
    alLink(GUEST_PTR(listLink, void *), GUEST_PTR(synth + 0x14, void *));
#endif
#line 200
}

void _collectPVoices(void *synth) {
    void *node;

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(((ALSynth4C *)synth)->pLameList.next, void *);
#else
#line 205
    node = ((ALSynth4C *)synth)->pLameList.next;
#endif
#line 206
    if (node != 0) {
        do {
            alUnlink(node);
            alLink(node, (char *)synth + 4);
#if __SIZEOF_POINTER__ > 4
            node = GUEST_GET(((ALSynth4C *)synth)->pLameList.next, void *);
#else
#line 210
            node = ((ALSynth4C *)synth)->pLameList.next;
#endif
#line 211
        } while (node != 0);
    }
}

s32 _timeToSamples(ALSynth *synth, s32 microseconds) {
    f32 v;
    int idx;

    v = (f32)microseconds * (f32)synth->outputRate;
    idx = 0;
    v = v * g_audioRoundedSampleTimeConstants[idx];
    v = v + g_audioRoundedSampleTimeConstants[1];
    return (s32)v & ~0xF;
}

extern char g_synthesizerNoClientAssertText;




s32 __nextSampleTime(ALSynth4C *drvr, ALPlayer_s14 **client) {
 s32 smallest = 0x7FFFFFFF;
 ALPlayer_s14 *scan;
#if __SIZEOF_POINTER__ > 4
 if (GUEST_GET_WORD(drvr->head)== 0) __assert(&g_synthesizerNoClientAssertText, &s_audioSynthesizerText, 0x133);
#else
#line 234
 if (drvr->head == 0) __assert(&g_synthesizerNoClientAssertText, &s_audioSynthesizerText, 0x133);
#endif
#line 235
 *client = 0;
#if __SIZEOF_POINTER__ > 4
 scan = GUEST_GET(drvr->head, ALPlayer_s14 *);
#else
#line 236
 scan = drvr->head;
#endif
#line 237
 if (scan != 0) {
  do {
   if (scan->samplesLeft - drvr->curSamples < smallest) {
    *client = scan;
    smallest = scan->samplesLeft - drvr->curSamples;
   }
#if __SIZEOF_POINTER__ > 4
   scan = GUEST_GET(scan->next, ALPlayer_s14 *);
#else
#line 243
   scan = scan->next;
#endif
#line 244
  } while (scan != 0);
 }
 return (*client)->samplesLeft;
}

s32 _timeToSamplesNoRound(ALSynth *synth, s32 microseconds) {
    f32 v;
    int idx;

    v = (f32)microseconds * (f32)synth->outputRate;
    idx = 0;
    v = v * g_audioSampleTimeConstants[idx];
    v = v + g_audioSampleTimeConstants[1];
    return (s32)v;
}


