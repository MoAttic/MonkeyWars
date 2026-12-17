#define LIBAUDIO_HIDE_alEnvmixerParam
#include "LIBAUDIO/libaudio.h"

/* libultra audio/env.c, built with -fforce-addr (config.toml): the eqpower base stays in a register. */
extern s16 g_audioEqualPowerPanTable[128]; /* eqpower */
extern char g_audioEnvelopeSourceAssertText[]; /* Resident "EX" assertion expression. */
 /* "audio/env.c" */
#define eqpower g_audioEqualPowerPanTable
#define EQPOWER_LENGTH 128
#define AL_RESAMPLER_OUT 0
#define AL_MAX_RSP_SAMPLES 160

/* The SDK's traditional-cpp assert: the expression string is the literal "EX". */
#define assert_at(EX, line) ((EX) ? ((void)0) : __assert(g_audioEnvelopeSourceAssertText, s_audioEnvText, line))

Acmd *_pullSubFrame(void *filter, s16 *inp, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p);

/* alEnvmixerPull: walk the envelope mixer's control list up to outCount samples, pulling the
   source for the span before each update, applying it (voice start/stop/free, volume, pan, fx
   mix, or passing it down the chain), freeing it, then pulling the remainder of the frame. */
Acmd *alEnvmixerPull(void *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p)
{
    Acmd *ptr = p;
    ALEnvMixer *e = (ALEnvMixer *)filter;
    s16 inp;
    s32 lastOffset;
    s32 thisOffset = sampleOffset;
    s32 samples;
    s16 loutp = 0;
    s32 fVol;
    ALParam_s *thisParam;

    inp = AL_RESAMPLER_OUT;

#if __SIZEOF_POINTER__ > 4
    while (GUEST_GET_WORD(e->ctrlList)!= 0) {
#else
#line 35
    while (e->ctrlList != 0) {
#endif
#line 36
        lastOffset = thisOffset;
#if __SIZEOF_POINTER__ > 4
        thisOffset = GUEST_GET(e->ctrlList, struct ALParam_s *)->delta;
#else
#line 37
        thisOffset = e->ctrlList->delta;
#endif
#line 38
        samples = thisOffset - lastOffset;
        if (samples > outCount)
            break;

        assert_at(samples >= 0, 103);
        assert_at(samples <= AL_MAX_RSP_SAMPLES, 104);

#if __SIZEOF_POINTER__ > 4
        switch (GUEST_GET(e->ctrlList, struct ALParam_s *)->type) {
#else
#line 45
        switch (e->ctrlList->type) {
#endif
#line 46
        case AL_FILTER_START_VOICE_ALT: {
#if __SIZEOF_POINTER__ > 4
            ALStartParamAlt *param = GUEST_GET(e->ctrlList, ALStartParamAlt *);
#else
#line 47
            ALStartParamAlt *param = (ALStartParamAlt *)e->ctrlList;
#endif
#line 48
            ALFilter_s *f = (ALFilter_s *)e;
            s32 tmp;

            if (param->unity) {
#if __SIZEOF_POINTER__ > 4
                (*GUEST_GET(e->filter.setParam, ALSetParam))(&e->filter, AL_FILTER_SET_UNITY_PITCH, 0);
#else
#line 52
                (*e->filter.setParam)(&e->filter, AL_FILTER_SET_UNITY_PITCH, 0);
#endif
#line 53
            }
#if __SIZEOF_POINTER__ > 4
            (*GUEST_GET(e->filter.setParam, ALSetParam))(&e->filter, AL_FILTER_SET_WAVETABLE, GUEST_GET(param->wave, void *));
#else
#line 54
            (*e->filter.setParam)(&e->filter, AL_FILTER_SET_WAVETABLE, param->wave);
#endif
#line 55
#if __SIZEOF_POINTER__ > 4
            (*GUEST_GET(e->filter.setParam, ALSetParam))(&e->filter, AL_FILTER_START, 0);
#else
#line 55
            (*e->filter.setParam)(&e->filter, AL_FILTER_START, 0);
#endif
#line 56

            e->first = 1;
            e->delta = 0;
            e->segEnd = param->samples;

            tmp = ((s32)param->volume * (s32)param->volume) >> 15;
            e->volume = (s16)tmp;
            e->pan = param->pan;
            e->dryamt = eqpower[param->fxMix];
            e->wetamt = eqpower[EQPOWER_LENGTH - param->fxMix - 1];

            if (param->samples) {
                e->cvolL = 1;
                e->cvolR = 1;
            } else {
                /* No ramp: the current volume is the target volume. */
                e->cvolL = (e->volume * eqpower[e->pan]) >> 15;
                e->cvolR = (e->volume * eqpower[EQPOWER_LENGTH - e->pan - 1]) >> 15;
            }

#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(f->source)) {
#else
#line 76
            if (f->source) {
#endif
#line 77
                union {
                    f32 f;
                    s32 i;
                } data;
                data.f = param->pitch;
#if __SIZEOF_POINTER__ > 4
                (*GUEST_GET(GUEST_GET(f->source, struct ALFilter_sC *)->setParam, ALSetParam))(GUEST_GET(f->source, void *), AL_FILTER_SET_PITCH, GUEST_PTR(data.i, void *));
#else
#line 82
                (*f->source->setParam)(f->source, AL_FILTER_SET_PITCH, (void *)data.i);
#endif
#line 83
            }
        } break;

        case AL_FILTER_SET_FXAMT:
        case AL_FILTER_SET_PAN:
        case AL_FILTER_SET_VOLUME:
            ptr = _pullSubFrame(e, &inp, &loutp, samples, sampleOffset, ptr);

            if (e->delta >= e->segEnd) {
                /* Target reached (or segEnd was 0): settle on it. */
                e->ltgt = (e->volume * eqpower[e->pan]) >> 15;
                e->rtgt = (e->volume * eqpower[EQPOWER_LENGTH - e->pan - 1]) >> 15;
                e->delta = e->segEnd; /* prevent overflow */
                e->cvolL = e->ltgt;
                e->cvolR = e->rtgt;
            } else {
                /* Estimate the current volume along the ramp. */
                e->cvolL = _getVol(e->cvolL, e->delta, e->lratm, e->lratl);
                e->cvolR = _getVol(e->cvolR, e->delta, e->rratm, e->rratl);
            }

            /* A zero volume would never ramp anywhere. */
            if (e->cvolL == 0) e->cvolL = 1;
            if (e->cvolR == 0) e->cvolR = 1;

#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(e->ctrlList, struct ALParam_s *)->type == AL_FILTER_SET_PAN)
#else
#line 108
            if (e->ctrlList->type == AL_FILTER_SET_PAN)
#endif
#line 109
#if __SIZEOF_POINTER__ > 4
                e->pan = (s16)GUEST_GET(e->ctrlList, struct ALParam_s *)->data.i;
#else
#line 109
                e->pan = (s16)e->ctrlList->data.i;
#endif
#line 110

#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(e->ctrlList, struct ALParam_s *)->type == AL_FILTER_SET_VOLUME) {
#else
#line 111
            if (e->ctrlList->type == AL_FILTER_SET_VOLUME) {
#endif
#line 112
                /* A new segment; volume maps non-linearly to loudness. */
                e->delta = 0;
#if __SIZEOF_POINTER__ > 4
                fVol = (GUEST_GET(e->ctrlList, struct ALParam_s *)->data.i);
#else
#line 114
                fVol = (e->ctrlList->data.i);
#endif
#line 115
                fVol = (fVol * fVol) >> 15;
                e->volume = (s16)fVol;
#if __SIZEOF_POINTER__ > 4
                e->segEnd = GUEST_GET(e->ctrlList, struct ALParam_s *)->moredata.i;
#else
#line 117
                e->segEnd = e->ctrlList->moredata.i;
#endif
#line 118
            }

#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(e->ctrlList, struct ALParam_s *)->type == AL_FILTER_SET_FXAMT) {
#else
#line 120
            if (e->ctrlList->type == AL_FILTER_SET_FXAMT) {
#endif
#line 121
#if __SIZEOF_POINTER__ > 4
                e->dryamt = eqpower[GUEST_GET(e->ctrlList, struct ALParam_s *)->data.i];
#else
#line 121
                e->dryamt = eqpower[e->ctrlList->data.i];
#endif
#line 122
#if __SIZEOF_POINTER__ > 4
                e->wetamt = eqpower[EQPOWER_LENGTH - GUEST_GET(e->ctrlList, struct ALParam_s *)->data.i - 1];
#else
#line 122
                e->wetamt = eqpower[EQPOWER_LENGTH - e->ctrlList->data.i - 1];
#endif
#line 123
            }

            e->first = 1; /* force a volume update */
            break;

        case AL_FILTER_START_VOICE: {
#if __SIZEOF_POINTER__ > 4
            ALStartParam *p = GUEST_GET(e->ctrlList, ALStartParam *);
#else
#line 129
            ALStartParam *p = (ALStartParam *)e->ctrlList;
#endif
#line 130

            if (p->unity) {
#if __SIZEOF_POINTER__ > 4
                (*GUEST_GET(e->filter.setParam, ALSetParam))(&e->filter, AL_FILTER_SET_UNITY_PITCH, 0);
#else
#line 132
                (*e->filter.setParam)(&e->filter, AL_FILTER_SET_UNITY_PITCH, 0);
#endif
#line 133
            }
#if __SIZEOF_POINTER__ > 4
            (*GUEST_GET(e->filter.setParam, ALSetParam))(&e->filter, AL_FILTER_SET_WAVETABLE, GUEST_GET(p->wave, void *));
#else
#line 134
            (*e->filter.setParam)(&e->filter, AL_FILTER_SET_WAVETABLE, p->wave);
#endif
#line 135
#if __SIZEOF_POINTER__ > 4
            (*GUEST_GET(e->filter.setParam, ALSetParam))(&e->filter, AL_FILTER_START, 0);
#else
#line 135
            (*e->filter.setParam)(&e->filter, AL_FILTER_START, 0);
#endif
#line 136
        } break;

        case AL_FILTER_STOP_VOICE: {
            ptr = _pullSubFrame(e, &inp, &loutp, samples, sampleOffset, ptr);
#if __SIZEOF_POINTER__ > 4
            (*GUEST_GET(e->filter.setParam, ALSetParam))(&e->filter, AL_FILTER_RESET, 0);
#else
#line 140
            (*e->filter.setParam)(&e->filter, AL_FILTER_RESET, 0);
#endif
#line 141
        } break;

        case AL_FILTER_FREE_VOICE: {
#if __SIZEOF_POINTER__ > 4
            ALSynth4C *drvr = &GUEST_GET(g_audioGlobals, ALGlobals *)->drvr;
#else
#line 144
            ALSynth4C *drvr = &g_audioGlobals->drvr;
#endif
#if __SIZEOF_POINTER__ > 4
            ALFreeParam *param = GUEST_GET(e->ctrlList, ALFreeParam *);
#else
#line 145
            ALFreeParam *param = (ALFreeParam *)e->ctrlList;
#endif
#line 146
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(param->pvoice, struct PVoice_s *)->offset = 0;
#else
#line 146
            param->pvoice->offset = 0;
#endif
#line 147
#if __SIZEOF_POINTER__ > 4
            _freePVoice(GUEST_WORD(s32, drvr), ((s32)GUEST_GET_WORD(param->pvoice)));
#else
#line 147
            _freePVoice(GUEST_WORD(int, drvr), GUEST_WORD(int, param->pvoice));
#endif
#line 148
        } break;

        default:
            /* Pull up to the update, then pass it down the chain. */
            ptr = _pullSubFrame(e, &inp, &loutp, samples, sampleOffset, ptr);
#if __SIZEOF_POINTER__ > 4
            (*GUEST_GET(e->filter.setParam, ALSetParam))(&e->filter, GUEST_GET(e->ctrlList, struct ALParam_s *)->type, GUEST_PTR(GUEST_GET(e->ctrlList, struct ALParam_s *)->data.i, void *));
#else
#line 153
            (*e->filter.setParam)(&e->filter, e->ctrlList->type, (void *)e->ctrlList->data.i);
#endif
#line 154
            break;
        }
        loutp += (samples << 1);
        outCount -= samples;

        /* Return the update to the free list. */
#if __SIZEOF_POINTER__ > 4
        thisParam = GUEST_GET(e->ctrlList, ALParam_s *);
#else
#line 160
        thisParam = e->ctrlList;
#endif
#line 161
#if __SIZEOF_POINTER__ > 4
        e->ctrlList = GUEST_GET(e->ctrlList, struct ALParam_s *)->next;
#else
#line 161
        e->ctrlList = e->ctrlList->next;
#endif
#line 162
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(e->ctrlList)== 0)
#else
#line 162
        if (e->ctrlList == 0)
#endif
#line 163
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(e->ctrlTail, 0);
#else
#line 163
            e->ctrlTail = 0;
#endif
#line 164

        __freeParam(thisParam);
    }

    ptr = _pullSubFrame(e, &inp, &loutp, outCount, sampleOffset, ptr);

    /* Prevent overflow in e->delta. */
    if (e->delta > e->segEnd)
        e->delta = e->segEnd;

    return ptr;
}


/* _pullSubFrame, drafted from ultralib src/audio/env.c: when the envelope mixer is playing, pull
   its source and append the buffer, volume and envelope-mixer commands for one subframe,
extern char s_audioEnvText[]; /* "audio/env.c" */

 /* __assert */
  /* _getRate */

Acmd *_pullSubFrame(void *filter, s16 *inp, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p)
{
    Acmd *ptr = p;
    struct ALEnvMixer_s *e = (struct ALEnvMixer_s *)filter;
#if __SIZEOF_POINTER__ > 4
    ALFilter_s14_2 *source = GUEST_GET(e->filter.source, ALFilter_s14_2 *);
#else
#line 189
    ALFilter_s14_2 *source = e->filter.source;
#endif
#line 190

    if (e->motion != 1 || !outCount)
        return ptr;

    ((source) ? ((void)0) : __assert(g_audioEnvelopeSourceAssertText, s_audioEnvText, 366));

#if __SIZEOF_POINTER__ > 4
    ptr = (*GUEST_GET(source->handler, ALCmdHandler))(source, inp, outCount, sampleOffset, p);
#else
#line 196
    ptr = (*source->handler)(source, inp, outCount, sampleOffset, p);
#endif
#line 197

    aSetBuffer(ptr++, 0x00, *inp, 1088 + *outp, outCount << 1);
    aSetBuffer(ptr++, 0x08, 1408 + *outp, 1728 + *outp, 2048 + *outp);

    if (e->first) {
        e->first = 0;

        e->ltgt = (e->volume * g_audioEqualPowerPanTable[e->pan]) >> 15;
        e->lratm = _getRate((f64)e->cvolL, (f64)e->ltgt, e->segEnd, &(e->lratl));
        e->rtgt = (e->volume * g_audioEqualPowerPanTable[128 - e->pan - 1]) >> 15;
        e->rratm = _getRate((f64)e->cvolR, (f64)e->rtgt, e->segEnd, &(e->rratl));

        aSetVolume(ptr++, 0x02 | 0x04, e->cvolL, 0, 0);
        aSetVolume(ptr++, 0x00 | 0x04, e->cvolR, 0, 0);
        aSetVolume(ptr++, 0x02 | 0x00, e->ltgt, e->lratm, e->lratl);
        aSetVolume(ptr++, 0x00 | 0x00, e->rtgt, e->rratm, e->rratl);
        aSetVolume(ptr++, 0x08, e->dryamt, 0, e->wetamt);
#if __SIZEOF_POINTER__ > 4
        aEnvMixer(ptr++, 0x01 | 0x08, osVirtualToPhysical(GUEST_GET(e->state, void *)));
#else
#line 214
        aEnvMixer(ptr++, 0x01 | 0x08, osVirtualToPhysical(e->state));
#endif
#line 215
    }
    else
#if __SIZEOF_POINTER__ > 4
        aEnvMixer(ptr++, 0x00 | 0x08, osVirtualToPhysical(GUEST_GET(e->state, void *)));
#else
#line 217
        aEnvMixer(ptr++, 0x00 | 0x08, osVirtualToPhysical(e->state));
#endif
#line 218

    *inp += (outCount << 1);
    e->delta += outCount;

    return ptr;
}

/* _getRate: approximate per-step volume scaling using the public ultralib log table and repeated squaring. */

s16 _getRate(f64 vol, f64 tgt, s32 count, u16 *ratel)
{
  s16 s;
  f64 invn = (1.0f) / ((f32) count);
  f64 eps;
  f64 a;
  f64 fs;
  f64 logMantissaSample;
  f64 mant;
  s32 i_invn;
  s32 ex;
  s32 indx;
  if (count == 0)
  {
    if (tgt >= vol)
    {
      *ratel = 0xffff;
      return 0x7fff;
    }
    else
    {
      *ratel = 0;
      return 0;
    }
  }
  if (tgt < (1.0))
  {
    tgt = (1.0);
  }
  if (vol <= (0.0))
  {
    vol = (1.0);
  }
  {
    LogTab logtab = { { -0.91253697872161865, -0.75207197666168213, -0.60768300294876099, -0.47643798589706421, -0.3561440110206604, -0.24511200189590454, -0.14201900362968445, -4.580400139093399e-2 } };
    f64 absvalue;
    s32 *eptr;
    i_invn = (s32) (invn * (1073741824.0));
    tgt = tgt / vol;
    eptr = &ex;
    *eptr = 0;
    if (tgt == (0.0))
    {
      vol = tgt;
    }
    else
    {
      absvalue = __builtin_fabs(tgt);
      if (absvalue >= (1.0))
      {
        do
        {
          absvalue *= (0.5);
          ++(*eptr);
        }
        while (absvalue >= (1.0));
      }
      if (absvalue < (0.5))
      {
        do
        {
          absvalue += absvalue;
          --(*eptr);
        }
        while (absvalue < (0.5));
      }
      vol = absvalue;
      if (!(tgt > (0.0)))
      {
        vol = -vol;
      }
    }
    indx = (s32) (vol * (16.0));
    absvalue = (0.69314718246459961);
    eps = ((logMantissaSample = logtab.v[indx - 8]) + ex) * absvalue;
    mant = (1073741824.0); eps /= mant; fs = eps + (1.0); a = (1.0);
    while (i_invn)
    {
      if (i_invn & 1)
      {
        a = a * fs;
      }
      fs *= fs;
      i_invn >>= 1;
    }

  }
  if (vol)
  {
    a *= a;
    a *= a;
    a *= a;
    s = (s16) a;
    *ratel = (s16) ((a - ((f32) s)) * (65535.0));
    return (s16) a;
  }
  else
  {
    a *= a;
    a *= a;
    a *= a;
    s = (s16) a;
    *ratel = (s16) ((a - ((f32) s)) * (65535.0));
    return (s16) a;
  }
}

/* alEnvmixerParam, drafted from ultralib src/audio/env.c: apply one parameter to the envelope
   mixer, appending an update to the control list, resetting or starting the filter, setting its
   source, and otherwise passing the parameter down to the source. The parameter identifiers are
   the cartridge's own 1, 3, 4 and 9. */
s32 alEnvmixerParam(void *filter, s32 paramID, void *param)
{
    ALFilter_s *f = (ALFilter_s *)filter;
    ALEnvMixer *e = (ALEnvMixer *)filter;

    switch (paramID) {

      case (3):
#if __SIZEOF_POINTER__ > 4
          if (GUEST_GET_WORD(e->ctrlTail)) {
#else
#line 342
          if (e->ctrlTail) {
#endif
#line 343
#if __SIZEOF_POINTER__ > 4
              GUEST_SET(GUEST_GET(e->ctrlTail, struct ALParam_s *)->next, (ALParam_s *)param);
#else
#line 343
              e->ctrlTail->next = (ALParam_s *)param;
#endif
#line 344
          } else {
#if __SIZEOF_POINTER__ > 4
              GUEST_SET(e->ctrlList, (ALParam_s *)param);
#else
#line 345
              e->ctrlList = (ALParam_s *)param;
#endif
#line 346
          }
#if __SIZEOF_POINTER__ > 4
          GUEST_SET(e->ctrlTail, (ALParam_s *)param);
#else
#line 347
          e->ctrlTail = (ALParam_s *)param;
#endif
#line 348

          break;

      case (4):
          e->first = 1;
          e->motion = 0;
          e->volume = 1;
#if __SIZEOF_POINTER__ > 4
          if (GUEST_GET_WORD(f->source))
#else
#line 355
          if (f->source)
#endif
#line 356
#if __SIZEOF_POINTER__ > 4
              (*GUEST_GET(GUEST_GET(f->source, struct ALFilter_sC *)->setParam, ALSetParam))(GUEST_GET(f->source, void *), 4, param);
#else
#line 356
              (*f->source->setParam)(f->source, 4, param);
#endif
#line 357
          break;

      case (9):
          e->motion = 1;
#if __SIZEOF_POINTER__ > 4
          if (GUEST_GET_WORD(f->source))
#else
#line 361
          if (f->source)
#endif
#line 362
#if __SIZEOF_POINTER__ > 4
              (*GUEST_GET(GUEST_GET(f->source, struct ALFilter_sC *)->setParam, ALSetParam))(GUEST_GET(f->source, void *), 9, param);
#else
#line 362
              (*f->source->setParam)(f->source, 9, param);
#endif
#line 363
          break;

      case (1):
#if __SIZEOF_POINTER__ > 4
          GUEST_SET(f->source, (ALFilter_s *)param);
#else
#line 366
          f->source = (ALFilter_s *)param;
#endif
#line 367
          break;

      default:
#if __SIZEOF_POINTER__ > 4
          if (GUEST_GET_WORD(f->source))
#else
#line 370
          if (f->source)
#endif
#line 371
#if __SIZEOF_POINTER__ > 4
              (*GUEST_GET(GUEST_GET(f->source, struct ALFilter_sC *)->setParam, ALSetParam))(GUEST_GET(f->source, void *), paramID, param);
#else
#line 371
              (*f->source->setParam)(f->source, paramID, param);
#endif
#line 372
    }
    return 0;
}

f32 _getVol(f32 initialVolume, s32 sampleCount, s32 rateInteger, s32 rateFraction)
{
    f32 base;
    f32 result;
    s32 n;
    s32 i;

    n = sampleCount >> 3;
    i = 0;
    if (n == 0) {
        return initialVolume;
    }

    base = (f32)(rateInteger << 16);
    base += (f32)(rateFraction & 0xFFFF);
    base *= g_audioEnvelopeRateScale;
    result = g_audioEnvelopeFallbackRate;
    do {
        if (n & 1) {
            result *= base;
        }
        n >>= 1;
        i++;
        if (n == 0) {
            break;
        }
        base *= base;
    } while (i < 0x20);

    return initialVolume * result;
}


f64 frexp(f64 inputValue, s32 *exponentOut) {
    f64 value;

    *exponentOut = 0;
    if (inputValue == g_audioFrexpZero) {
        return inputValue;
    }
    value = __builtin_fabs(inputValue);
    if (g_audioFrexpUpperLimit <= value) {
        do {
            value *= g_audioFrexpHalvingScale;
            *exponentOut += 1;
        } while (g_audioFrexpUpperLimit <= value);
    }
    if (value < g_audioFrexpLowerLimit) {
        do {
            value += value;
            *exponentOut -= 1;
        } while (value < g_audioFrexpLowerLimit);
    }
    if (!(g_audioFrexpRestoreSignThreshold < inputValue)) {
        value = -value;
    }
    return value;
}

f64 _ldexpf(f64 value, s32 shift) {
    if (shift != 0) {
        value = value * (f64)(1 << shift);
    }
    return value;
}

#if defined(VERSION_US)
/* Zero word ending env's object; no instruction reads it. */
unsigned int g_ldexpfZeroTail[1] = {
    0x00000000,
};
#endif

