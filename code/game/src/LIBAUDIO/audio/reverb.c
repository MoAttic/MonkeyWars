#include "LIBAUDIO/libaudio.h"

f32 _getDelta(ALDelay28 *d, s32 count);
Acmd *_loadBuffer(ALFx *r, s16 *curr_ptr, s32 buff, s32 count, Acmd *p);

/* Explicit rodata of the units linked before this one: gcc places the jump table of alFxParamHdl with the
   function, so these definitions come first to keep the link order of rodata. */
/* reverb.CPP */
/* ROM-grounded data: src/ReverbFormatTagStorageSource.c */
const unsigned char g_reverbFormatTagStorage[3] = {
    0x45, 0x58, 0x00,
};

/* alfxpull_data.CPP */
#if !(defined(VERSION_US_REV1))
const char s_audioReverbSourcePath[15] =
    "audio/reverb.c\000";
#endif

#if defined(VERSION_US)
/* bytes live in the preceding array */
#endif

#if defined(VERSION_EU_X)
/* bytes live in the preceding array */
#endif

#if defined(VERSION_EU)
/* bytes live in the preceding array */
#endif

#if defined(VERSION_DE)
/* bytes live in the preceding array */
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/g_audioReverbText_AlfxpullData.c */
const char g_audioReverbText[15] = "audio/reverb.c";
#endif

/* reverb.c */
 /* alGlobals */

       /* 1/1000 */

 /* 2^32 */

/* _saveBuffer, drafted from ultralib src/audio/reverb.c: write count samples from the DMEM buffer
   buff back into the delay line at curr_ptr, wrapping the write back to r->base when it would run
   past the end of the line. The wrapped arm ends with its own set-buffer command, which the
   straight arm does not emit. */

/* _loadBuffer, drafted from ultralib src/audio/reverb.c: load count samples of the delay line at
   curr_ptr into the DMEM buffer buff, wrapping the read back to r->base when it would run past
   the end of the line. The wrapped arm emits its two loads as a pair of set-buffer and load-buffer
   commands against this function's own cartridge command words. */

/* _doModFunc, drafted from ultralib src/audio/reverb.c: advance the chorus sawtooth by rsinc per
   sample, wrap it from +RANGE, fold it into a triangle and return it scaled by rsgain. The library
   evaluates RANGE in single precision against the cartridge's 2.0, 4.0 and 1.0 constants. */

 /* RANGE, followed by RANGE*2 */

 /* 1/CONVERT */

s32 alFxParamHdl(EffectFilterState *filter, s32 paramID, void *param)
{
    EffectFilterState *f = filter;
    s32 p = (paramID - 2) % 8;
    s32 s = (paramID - 2) / 8;
    s32 val = *(s32 *)param;

    switch (p) {
        case 0:
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(f->delay, struct ALDelay28 *)[s].input = (u32)val & 0xFFFFFFF8;
#else
#line 75
            f->delay[s].input = (u32)val & 0xFFFFFFF8;
#endif
#line 76
            break;
        case 1:
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(f->delay, struct ALDelay28 *)[s].output = (u32)val & 0xFFFFFFF8;
#else
#line 78
            f->delay[s].output = (u32)val & 0xFFFFFFF8;
#endif
#line 79
            break;
        case 3:
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(f->delay, struct ALDelay28 *)[s].ffcoef = (s16)val;
#else
#line 81
            f->delay[s].ffcoef = (s16)val;
#endif
#line 82
            break;
        case 2:
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(f->delay, struct ALDelay28 *)[s].fbcoef = (s16)val;
#else
#line 84
            f->delay[s].fbcoef = (s16)val;
#endif
#line 85
            break;
        case 4:
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(f->delay, struct ALDelay28 *)[s].gain = (s16)val;
#else
#line 87
            f->delay[s].gain = (s16)val;
#endif
#line 88
            break;
        case 5:
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(f->delay, struct ALDelay28 *)[s].rsinc = (((f32)val * g_reverbModulationRateScale) * 2.0f) / GUEST_GET(g_audioGlobals, ALGlobals *)->drvr.outputRate;
#else
#line 90
            f->delay[s].rsinc = (((f32)val * g_reverbModulationRateScale) * 2.0f) / g_audioGlobals->drvr.outputRate;
#endif
#line 91
            break;
        case 6: {
            f32 fval = (f32)val;
#if __SIZEOF_POINTER__ > 4
            s32 length = (GUEST_GET(f->delay, struct ALDelay28 *)[s].output - GUEST_GET(f->delay, struct ALDelay28 *)[s].input);
#else
#line 94
            s32 length = (f->delay[s].output - f->delay[s].input);
#endif
#line 95
            double flength = length;

            if (length < 0)
                flength += g_reverbDelayFloatConversionBias;
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(f->delay, struct ALDelay28 *)[s].rsgain = fval * ((f32)flength * g_reverbGainLengthScale);
#else
#line 99
            f->delay[s].rsgain = fval * ((f32)flength * g_reverbGainLengthScale);
#endif
#line 100
            break;
        }
        case 7:
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(GUEST_GET(f->delay, struct ALDelay28 *)[s].lp)) {
#else
#line 103
            if (f->delay[s].lp) {
#endif
#line 104
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(GUEST_GET(f->delay, struct ALDelay28 *)[s].lp, AudioLowPassFilter *)->cutoff = (s16)val;
#else
#line 104
                ((AudioLowPassFilter *)f->delay[s].lp)->cutoff = (s16)val;
#endif
#line 105
#if __SIZEOF_POINTER__ > 4
                init_lpfilter(GUEST_GET(GUEST_GET(f->delay, struct ALDelay28 *)[s].lp, AudioLowPassFilter *));
#else
#line 105
                init_lpfilter(f->delay[s].lp);
#endif
#line 106
            }
            break;
    }
    return 0;
}

/* Load a delay section, optionally applying chorus modulation and resampling.
 * ALDelay28 is the existing resampler-bearing view of the delay record. */
Acmd *_loadOutputBuffer(ALFx *r, ALDelay28 *d, s32 buff, s32 incount, Acmd *p)
{
    Acmd *ptr = p;
    s32 ratio, count, rbuff = 640;
    s16 *out_ptr;
    f32 fincount, fratio, delta;
    s32 ramalign = 0, length;
    f32 unity;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(d->rs)) {
#else
#line 123
    if (d->rs) {
#endif
#line 124
        length = d->output - d->input;
        delta = _getDelta(d, incount);
        delta /= length;
        unity = g_reverbUnityRatio;
        delta = (s32)(delta * unity);
        delta = delta * g_reverbDeltaScale;
        fratio = g_reverbRatioBase - delta;

#if __SIZEOF_POINTER__ > 4
        fincount = GUEST_GET(d->rs, struct ALResampler_s28 *)->delta + (fratio * (f32)incount);
#else
#line 132
        fincount = d->rs->delta + (fratio * (f32)incount);
#endif
#line 133
        count = (s32)fincount;
#if __SIZEOF_POINTER__ > 4
        GUEST_GET(d->rs, struct ALResampler_s28 *)->delta = fincount - (f32)count;
#else
#line 134
        d->rs->delta = fincount - (f32)count;
#endif
#line 135

#if __SIZEOF_POINTER__ > 4
        out_ptr = &GUEST_GET(r->input, s16 *)[-(d->output - d->rsdelta)];
#else
#line 136
        out_ptr = &r->input[-(d->output - d->rsdelta)];
#endif
#line 137
#if __SIZEOF_POINTER__ > 4
        ramalign = (GUEST_WORD(s32, out_ptr) & 0x7) >> 1;
#else
#line 137
        ramalign = ((s32)out_ptr & 0x7) >> 1;
#endif
#line 138

        ptr = _loadBuffer(r, out_ptr - ramalign, rbuff, count + ramalign, ptr);

        ratio = (s32)(fratio * unity);
        aSetBuffer(ptr++, 0, rbuff + (ramalign << 1), buff, incount << 1);
#if __SIZEOF_POINTER__ > 4
        aResample(ptr++, GUEST_GET(d->rs, struct ALResampler_s28 *)->first, ratio, osVirtualToPhysical(GUEST_GET(GUEST_GET(d->rs, struct ALResampler_s28 *)->state, void *)));
#else
#line 143
        aResample(ptr++, d->rs->first, ratio, osVirtualToPhysical(d->rs->state));
#endif
#line 144

#if __SIZEOF_POINTER__ > 4
        GUEST_GET(d->rs, struct ALResampler_s28 *)->first = 0;
#else
#line 145
        d->rs->first = 0;
#endif
#line 146
        d->rsdelta += count - incount;
    } else {
#if __SIZEOF_POINTER__ > 4
        out_ptr = &GUEST_GET(r->input, s16 *)[-d->output];
#else
#line 148
        out_ptr = &r->input[-d->output];
#endif
#line 149
        ptr = _loadBuffer(r, out_ptr, buff, incount, ptr);
    }

    return ptr;
}

 /* osVirtualToPhysical */

Acmd *_saveBuffer(ALFx *r, s16 *curr_ptr, s32 buff, s32 count, Acmd *p)
{
    Acmd *ptr = p;
    s32 after_end, before_end;
    s16 *updated_ptr, *delay_end;

#if __SIZEOF_POINTER__ > 4
    delay_end = &GUEST_GET(r->base, s16 *)[r->length];
#else
#line 163
    delay_end = &r->base[r->length];
#endif
#line 164

#if __SIZEOF_POINTER__ > 4
    if (curr_ptr < GUEST_GET(r->base, s16 *))
#else
#line 165
    if (curr_ptr < r->base)
#endif
#line 166
        curr_ptr += r->length;
    updated_ptr = curr_ptr + count;

    if (updated_ptr > delay_end) {
        after_end = updated_ptr - delay_end;
        before_end = delay_end - curr_ptr;

        aSetBuffer(ptr++, 0, 0, buff, before_end << 1);
        aSaveBuffer(ptr++, osVirtualToPhysical(curr_ptr));
        aSetBuffer(ptr++, 0, 0, buff + (before_end << 1), after_end << 1);
#if __SIZEOF_POINTER__ > 4
        aSaveBuffer(ptr++, osVirtualToPhysical(GUEST_GET(r->base, void *)));
#else
#line 176
        aSaveBuffer(ptr++, osVirtualToPhysical(r->base));
#endif
#line 177
        aSetBuffer(ptr++, 0, 0, 0, count << 1);
    } else {
        aSetBuffer(ptr++, 0, 0, buff, count << 1);
        aSaveBuffer(ptr++, osVirtualToPhysical(curr_ptr));
    }

    return ptr;
}

int alFxParam(int *filter, int paramId, int param) {
    if (paramId == 1) {
        *filter = param;
    }
    return 0;
}

 /* osVirtualToPhysical */

Acmd *_loadBuffer(ALFx *r, s16 *curr_ptr, s32 buff, s32 count, Acmd *p)
{
    Acmd *ptr = p;
    s32 after_end, before_end;
    s16 *updated_ptr, *delay_end;

#if __SIZEOF_POINTER__ > 4
    delay_end = &GUEST_GET(r->base, s16 *)[r->length];
#else
#line 201
    delay_end = &r->base[r->length];
#endif
#line 202

#if __SIZEOF_POINTER__ > 4
    if (curr_ptr < GUEST_GET(r->base, s16 *))
#else
#line 203
    if (curr_ptr < r->base)
#endif
#line 204
        curr_ptr += r->length;
    updated_ptr = curr_ptr + count;

    if (updated_ptr > delay_end) {
        after_end = updated_ptr - delay_end;
        before_end = delay_end - curr_ptr;

        aSetBuffer(ptr++, 0, buff, 0, before_end << 1);
        aLoadBuffer(ptr++, osVirtualToPhysical(curr_ptr));
        aSetBuffer(ptr++, 0, buff + (before_end << 1), 0, after_end << 1);
#if __SIZEOF_POINTER__ > 4
        aLoadBuffer(ptr++, osVirtualToPhysical(GUEST_GET(r->base, void *)));
#else
#line 214
        aLoadBuffer(ptr++, osVirtualToPhysical(r->base));
#endif
#line 215
    } else {
        aSetBuffer(ptr++, 0, buff, 0, count << 1);
        aLoadBuffer(ptr++, osVirtualToPhysical(curr_ptr));
    }

    aSetBuffer(ptr++, 0, 0, 0, count << 1);

    return ptr;
}

void *_filterBuffer(void *audioLowPassFilter, s32 dmemBuffer, s32 sampleCount, void *awords) {
    AudioLowPassFilter *o = audioLowPassFilter;
    Awords *d = awords;
    void *ret;
    s32 a1;

    a1 = dmemBuffer & 0xFFFF;
    d[0].w0 = a1 | 0x08000000;
    d[0].w1 = (a1 << 0x10) | ((sampleCount * 2) & 0xFFFF);
    d[1].w0 = 0x0B000020;
#if __SIZEOF_POINTER__ > 4
    d[1].w1 = osVirtualToPhysical(GUEST_PTR(GUEST_WORD(s32, &o->coefficients), void *));
#else
#line 235
    d[1].w1 = osVirtualToPhysical(&o->coefficients);
#endif
#line 236
    {
        s32 c2 = 0x0E000000;
        s32 b2f = (u8)o->first;
        s32 h2 = (u16)o->gain;
        d[2].w0 = (b2f << 0x10) | (h2 | c2);
    }
    ret = d + 3;
#if __SIZEOF_POINTER__ > 4
    d[2].w1 = osVirtualToPhysical(GUEST_PTR(((s32)GUEST_GET_WORD(o->state)), void *));
#else
#line 243
    d[2].w1 = osVirtualToPhysical(GUEST_PTR(o->state, void *));
#endif
#line 244
#if __SIZEOF_POINTER__ > 4
    o->first = 0;
#else
#line 244
    o->first = 0;
#endif
#line 245
    return ret;
}

 /* RANGE/2 */
f32 _getDelta(ALDelay28 *d, s32 count)
{
    f32 val;
    d->rsval += d->rsinc * count;
    d->rsval = (d->rsval > g_reverbModulationWrapLimits) ? d->rsval - (*(&g_reverbModulationWrapLimits + 1)) : d->rsval;
    val = d->rsval;
    val = (val < 0) ? -val : val;
    val -= g_reverbModulationCenter;
    return d->rsgain * val;
}

#if defined(VERSION_EU) || defined(VERSION_US)
/* Zero word ending reverb's object; no instruction reads it. */
unsigned int g_getDeltaZeroTail[1] = {
    0x00000000,
};
#endif

/* SAVE.CPP */
/* ROM-grounded data: src/k_SaveEncodedWords_Save.c */
extern const float k_SaveEncodedWords[1];
