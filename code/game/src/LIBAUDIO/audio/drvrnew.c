#include "LIBAUDIO/libaudio.h"

/* alFxNew, drafted from ultralib src/audio/drvrnew.c: initialise the effect filter, pick the
   parameter table for the configured effect type, allocate the delay line and its sections, and
   give each section its optional resampler and low-pass filter. init_lpfilter's body is written
   out where the library's -O3 inlined it, against this function's own cartridge constants (a
   static inline helper kept 16384.0 in the inner loop instead of hoisting it into f20); the
   parameter tables are the cartridge's g_audioSmallRoomParameters..g_audioNoEffectParameters and the unsigned length
   conversion is written out in GCC's order. */



        /* alFilterNew */


 /* alHeapDBAlloc */

extern char alFxParam_Address;

 /* alFxParam */
extern char alFxPull_Address;

 /* alFxPull */
extern char alFxParamHdl_Address;

 /* alFxParamHdl */

extern s32 g_audioSmallRoomParameters[];

 /* SMALLROOM_PARAMS */
extern s32 g_audioBigRoomParameters[];

 /* BIGROOM_PARAMS */
extern s32 g_audioEchoParameters[];

 /* ECHO_PARAMS */
extern s32 g_audioChorusParameters[];

 /* CHORUS_PARAMS */
extern s32 g_audioFlangeParameters[];

 /* FLANGE_PARAMS */
extern s32 g_audioNoEffectParameters[];

 /* NULL_PARAMS */

 /* 16384.0 */
extern const f32 g_effectResampleIncrementScale;

 /* 1 / 1000 */

 /* 2^32 */
extern const f32 g_effectResampleDepthScale;






 /* 1 / 173123.404906676 */

 /* 1.0f */

 /* 1.0 / 16384 */

void alFxNew(ALFx *r, ALSynConfig *c, ALHeap *hp)
{
    u16 i, j, k;
    s32 *param = 0;
    ALFilter_s14 *f = &r->filter;
    ALDelay28 *d;

#if __SIZEOF_POINTER__ > 4
    alFilterNew(f, 0, GUEST_PTR(GUEST_WORD(s32, &alFxParam_Address), void *), 5);
#else
#line 73
    alFilterNew(f, 0, &alFxParam_Address, 5);
#endif
#line 74
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_CB(f->handler, &alFxPull_Address);
#else
#line 74
    f->handler = &alFxPull_Address;
#endif
#line 75
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(r->paramHdl, &alFxParamHdl_Address);
#else
#line 75
    r->paramHdl = &alFxParamHdl_Address;
#endif
#line 76

    switch (c->fxType) {
      case 1: param = g_audioSmallRoomParameters; break;
      case 2: param = g_audioBigRoomParameters; break;
      case 5: param = g_audioEchoParameters; break;
      case 3: param = g_audioChorusParameters; break;
      case 4: param = g_audioFlangeParameters; break;
#if __SIZEOF_POINTER__ > 4
      case 6: param = GUEST_GET(c->params, s32 *); break;
#else
#line 83
      case 6: param = c->params; break;
#endif
#line 84
      default: param = g_audioNoEffectParameters; break;
    }

    j = 0;

    r->section_count = param[j++];
    r->length = param[j++];

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(r->delay, (void *)alHeapDBAlloc(0, 0, hp, r->section_count, sizeof(ALDelay28)));
    GUEST_SET(r->base, (void *)alHeapDBAlloc(0, 0, hp, r->length, sizeof(s16)));
#else
#line 92
    r->delay = (void *)alHeapDBAlloc(0, 0, hp, r->section_count, sizeof(ALDelay28));
    r->base = (void *)alHeapDBAlloc(0, 0, hp, r->length, sizeof(s16));
#endif
#line 94
    r->input = r->base;

    for (k = 0; k < r->length; k++)
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(r->base, s16 *)[k] = 0;
#else
#line 97
        r->base[k] = 0;
#endif
#line 98

    for (i = 0; i < r->section_count; i++) {
#if __SIZEOF_POINTER__ > 4
        d = &GUEST_GET(r->delay, struct ALDelay28 *)[i];
#else
#line 100
        d = &r->delay[i];
#endif
#line 101
        d->input = param[j++];
        d->output = param[j++];
        d->fbcoef = param[j++];
        d->ffcoef = param[j++];
        d->gain = param[j++];

        if (param[j]) {
            s32 length;
            f64 flength;
            f32 rsinc;
            f32 depth;

            rsinc = (f32)param[j++] * g_effectResampleIncrementScale;
            d->rsinc = (rsinc + rsinc) / c->outputRate;

            depth = (f32)param[j++];
            length = d->output - d->input;
            flength = length;
            if (length < 0)
                flength += g_effectDelayLengthUnsignedBias;
            d->rsgain = depth * ((f32)flength * g_effectResampleDepthScale);
            d->rsval = g_effectResamplerInitialValue;
            d->rsdelta = 0;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(d->rs, (void *)alHeapDBAlloc(0, 0, hp, 1, sizeof(struct ALResampler_s)));
#else
#line 124
            d->rs = (void *)alHeapDBAlloc(0, 0, hp, 1, sizeof(struct ALResampler_s));
#endif
#line 125
#if __SIZEOF_POINTER__ > 4
            GUEST_SET((GUEST_GET(d->rs, struct ALResampler_s *))->state, (void *)alHeapDBAlloc(0, 0, hp, 1, 32));
#else
#line 125
            ((struct ALResampler_s *)d->rs)->state = (void *)alHeapDBAlloc(0, 0, hp, 1, 32);
#endif
#line 126
#if __SIZEOF_POINTER__ > 4
            (GUEST_GET(d->rs, struct ALResampler_s *))->delta = 0;
#else
#line 126
            ((struct ALResampler_s *)d->rs)->delta = 0;
#endif
#line 127
#if __SIZEOF_POINTER__ > 4
            (GUEST_GET(d->rs, struct ALResampler_s *))->first = 1;
#else
#line 127
            ((struct ALResampler_s *)d->rs)->first = 1;
#endif
#line 128
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(d->rs, 0);
#else
#line 129
            d->rs = 0;
#endif
#line 130
            j++;
            j++;
        }

        if (param[j]) {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(d->lp, (void *)alHeapDBAlloc(0, 0, hp, 1, sizeof(struct AudioLowPassFilter)));
#else
#line 135
            d->lp = (void *)alHeapDBAlloc(0, 0, hp, 1, sizeof(struct AudioLowPassFilter));
#endif
#line 136
#if __SIZEOF_POINTER__ > 4
            GUEST_SET((GUEST_GET(d->lp, struct AudioLowPassFilter *))->state, (void *)alHeapDBAlloc(0, 0, hp, 1, sizeof(AudioPoleFilterState)));
#else
#line 136
            ((struct AudioLowPassFilter *)d->lp)->state = (void *)alHeapDBAlloc(0, 0, hp, 1, sizeof(AudioPoleFilterState));
#endif
#line 137
#if __SIZEOF_POINTER__ > 4
            (GUEST_GET(d->lp, struct AudioLowPassFilter *))->cutoff = param[j++];
#else
#line 137
            ((struct AudioLowPassFilter *)d->lp)->cutoff = param[j++];
#endif
#line 138
            {
#if __SIZEOF_POINTER__ > 4
                struct AudioLowPassFilter *lp = GUEST_GET(d->lp, struct AudioLowPassFilter *);
#else
#line 139
                struct AudioLowPassFilter *lp = d->lp;
#endif
#line 140
                s32 n, temp;
                s16 fc;
                f64 ffc, fcoef;

                temp = lp->cutoff * 16384;
                fc = temp >> 15;
                lp->gain = 16384 - fc;

                lp->first = 1;
                for (n = 0; n < 8; n++)
                    lp->coefficients.taps[n] = 0;

                lp->coefficients.taps[n++] = fc;
                fcoef = ffc = (f64)fc * g_effectLowPassCoefficientScale;

                for (; n < 16; n++) {
                    fcoef *= ffc;
                    lp->coefficients.taps[n] = (s16)(fcoef * 16384.0);
                }
            }
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(d->lp, 0);
#else
#line 161
            d->lp = 0;
#endif
#line 162
            j++;
        }
    }
}

void alLoadNew(void *loadFilter, ALDMANew createDma, void *heap) {
    alFilterNew(loadFilter, &alAdpcmPull_Address, &alLoadParam_Address, 0);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(((ALLoadFilter48_2 *)loadFilter)->state, alHeapDBAlloc(0, 0, (ALHeap *)heap, 1, 0x20));
    GUEST_SET(((ALLoadFilter48_2 *)loadFilter)->lstate, alHeapDBAlloc(0, 0, (ALHeap *)heap, 1, 0x20));
#else
#line 169
    ((ALLoadFilter48_2 *)loadFilter)->state = alHeapDBAlloc(0, 0, (ALHeap *)heap, 1, 0x20);
    ((ALLoadFilter48_2 *)loadFilter)->lstate = alHeapDBAlloc(0, 0, (ALHeap *)heap, 1, 0x20);
#endif
#line 171
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_CB(((ALLoadFilter48_2 *)loadFilter)->dma, createDma(&((ALLoadFilter48_2 *)loadFilter)->dmaState));
#else
#line 171
    ((ALLoadFilter48_2 *)loadFilter)->dma = createDma(&((ALLoadFilter48_2 *)loadFilter)->dmaState);
#endif
#line 172
    ((ALLoadFilter48_2 *)loadFilter)->lastsam = 0;
    ((ALLoadFilter48_2 *)loadFilter)->first = 1;
    ((ALLoadFilter48_2 *)loadFilter)->memin = 0;
}

void alMainBusNew(void *busFilter, void *sources, s32 maxSources) {
#if __SIZEOF_POINTER__ > 4
    alFilterNew(busFilter, GUEST_PTR(GUEST_WORD(s32, &alMainBusPull_Address), void *), GUEST_PTR(GUEST_WORD(s32, &alMainBusParam_Address), void *), 7);
    ((ALMainBus_s *)busFilter)->sourceCount = 0;
    ((ALMainBus_s *)busFilter)->maxSources = maxSources;
    GUEST_SET(((ALMainBus_s *)busFilter)->sources, (ALFilter_s14 **)sources);
#else
#line 178
    alFilterNew(busFilter, &alMainBusPull_Address, &alMainBusParam_Address, 7);
    ((ALMainBus_s *)busFilter)->sourceCount = 0;
    ((ALMainBus_s *)busFilter)->maxSources = maxSources;
    ((ALMainBus_s *)busFilter)->sources = (ALFilter_s14 **)sources;
#endif
#line 182
}

void alAuxBusNew(void *busFilter, void *sources, s32 maxSources) {
#if __SIZEOF_POINTER__ > 4
    alFilterNew(busFilter, GUEST_PTR(GUEST_WORD(s32, &alAuxBusPull_Address), void *), GUEST_PTR(GUEST_WORD(s32, &alAuxBusParam_Address), void *), 6);
    ((ALMainBus_s *)busFilter)->sourceCount = 0;
    ((ALMainBus_s *)busFilter)->maxSources = maxSources;
    GUEST_SET(((ALMainBus_s *)busFilter)->sources, (ALFilter_s14 **)sources);
#else
#line 185
    alFilterNew(busFilter, &alAuxBusPull_Address, &alAuxBusParam_Address, 6);
    ((ALMainBus_s *)busFilter)->sourceCount = 0;
    ((ALMainBus_s *)busFilter)->maxSources = maxSources;
    ((ALMainBus_s *)busFilter)->sources = (ALFilter_s14 **)sources;
#endif
#line 189
}


void alResampleNew(ALResampler_s *resampler, s32 heap) {
    s32 result;
    f32 k;

    alFilterNew(resampler, &alResamplePull_Address, &alResampleParam_Address, 1);
#if __SIZEOF_POINTER__ > 4
    result = GUEST_WORD(s32, alHeapDBAlloc(0, 0, GUEST_PTR(heap, ALHeap *), 1, 0x20));
#else
#line 197
    result = GUEST_WORD(int, alHeapDBAlloc(0, 0, GUEST_PTR(heap, void *), 1, 0x20));
#endif
#line 198
    k = g_resamplerInitialRatio;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(resampler->state, GUEST_PTR(result, void *));
#else
#line 199
    resampler->state = (void *)result;
#endif
#line 200
    resampler->delta = 0;
    resampler->first = 1;
    resampler->motion = 0;
    resampler->upitch = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(resampler->ctrlList, 0);
#else
#line 204
    resampler->ctrlList = 0;
#endif
#line 205
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(resampler->ctrlTail, 0);
#else
#line 205
    resampler->ctrlTail = 0;
#endif
#line 206
    resampler->ratio = k;
}

void alSaveNew(ALSave *saveFilter) {
#if __SIZEOF_POINTER__ > 4
    alFilterNew(saveFilter, GUEST_PTR(GUEST_WORD(s32, &alSavePull_Address), void *), GUEST_PTR(GUEST_WORD(s32, &alSaveParam_Address), void *), 3);
#else
#line 210
    alFilterNew(saveFilter, &alSavePull_Address, &alSaveParam_Address, 3);
#endif
#line 211
    saveFilter->dramout = 0;
    saveFilter->first = 1;
}

extern char alEnvmixerPull_Address, alEnvmixerParam_Address;

void alEnvmixerNew(ALEnvMixer *envelopeMixer, ALHeap *heap) {
    s32 result;
    ALEnvMixer *mixer = envelopeMixer;

    alFilterNew(envelopeMixer, &alEnvmixerPull_Address, &alEnvmixerParam_Address, 4);
#if __SIZEOF_POINTER__ > 4
    result = GUEST_WORD(s32, alHeapDBAlloc(0, 0, heap, 1, 0x50));
#else
#line 222
    result = GUEST_WORD(int, alHeapDBAlloc(0, 0, heap, 1, 0x50));
#endif
#line 223
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(mixer->state, GUEST_PTR(result, void *));
#else
#line 223
    mixer->state = (void *)result;
#endif
#line 224
    mixer->first = 1;
    mixer->motion = 0;
    mixer->volume = 1;
    mixer->ltgt = 1;
    mixer->rtgt = 1;
    mixer->cvolL = 1;
    mixer->cvolR = 1;
    mixer->dryamt = 0;
    mixer->wetamt = 0;
    mixer->lratm = 1;
    mixer->lratl = 0;
    mixer->lratm = 1;
    mixer->lratl = 0;
    mixer->delta = 0;
    mixer->segEnd = 0;
    mixer->pan = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(mixer->ctrlList, 0);
#else
#line 240
    mixer->ctrlList = 0;
#endif
#line 241
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(mixer->ctrlTail, 0);
#else
#line 241
    mixer->ctrlTail = 0;
#endif
#line 242
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(mixer->sources, 0);
#else
#line 242
    mixer->sources = 0;
#endif
#line 243
}

/* _init_lpfilter, drafted from ultralib src/audio/drvrnew.c: derive the low-pass filter's gain and
   its sixteen coefficients from the configured cutoff. This object carries its own copies of the
   1/16384 and 16384.0 double constants, at g_lowPassCoefficientScale and g_lowPassFixedPointScale, distinct from the copies the
   inlined body in alFxNew uses. */


void init_lpfilter(AudioLowPassFilter *lp)
{
    s32 i, temp;
    s16 fc;
    f64 ffc, fcoef;

    temp = lp->cutoff * 16384;
    fc = temp >> 15;
    lp->gain = 16384 - fc;

    lp->first = 1;
    for (i = 0; i < 8; i++)
        lp->coefficients.taps[i] = 0;

    lp->coefficients.taps[i++] = fc;
    fcoef = ffc = (f64)fc * g_lowPassCoefficientScale;

    for (; i < 16; i++) {
        fcoef *= ffc;
        lp->coefficients.taps[i] = (s16)(fcoef * g_lowPassFixedPointScale);
    }
}


