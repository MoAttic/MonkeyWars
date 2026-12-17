#include "LIBAUDIO/libaudio.h"

/* reverb_Reverb.CPP */

/* reverb.c */
/* alResamplePull, drafted from ultralib src/audio/resample.c: at unity pitch pull the source and
   move its output; otherwise clip and quantise the pitch ratio, pull the input sample count it
   needs and append a resample command. The ratio limit, unity pitch and its reciprocal are the
   cartridge floats g_audioResamplerMaximumRatio, the one after it, and g_audioResamplerInverseFixedPointUnit. */

/* alFxPull, drafted from ultralib src/audio/reverb.c: pull the effect's source, mix the aux left
   and right outputs into the delay line input, run each delay section (load, feed-forward and
   feedback mixes, low-pass, save, gain into the output), advance the delay line input modulo its
   length and move the result into the aux left output. */

#if defined(VERSION_DE)
extern const float g_audioResamplerAssertText;
#elif defined(VERSION_EU)
extern char g_audioResamplerAssertTextEu[];
#elif defined(VERSION_EU_X)
extern char g_audioResamplerAssertTextEuX[];
#elif defined(VERSION_US)
extern const float g_playerSecondaryLightRadius;
#else
extern char g_audioResamplerAssertTextEu[];
#endif

 /* "audio/reverb.c" */

 /* __assert */
extern Acmd *_loadOutputBuffer(struct ALFx *, ALDelay28 *, s32, s32, Acmd *);

 /* _loadOutputBuffer */

 /* _loadBuffer */
extern Acmd *_saveBuffer(struct ALFx *, s16 *, s32, s32, Acmd *);

/* reverb.CPP: linked before the reverb.c rodata, so defined before the first function whose switch emits a jump table */
/* ROM-grounded data: src/AudioResamplerMaximumRatioStorageSource.c */
const float g_audioResamplerMaximumRatio_StorageWords[3] = {
    1.99996f, 32768.0f, 3.0517578e-05f,
};

/* reverb.c */
s32 alMainBusParam(ALAuxBus_s *bus, s32 param, ALFilter_s14 *source) {
#if __SIZEOF_POINTER__ > 4
    ALFilter_s14 **sources = GUEST_GET(bus->sources, ALFilter_s14 **);
#else
#line 46
    ALFilter_s14 **sources = bus->sources;
#endif
#line 47
    if (param == 2) {
        sources[bus->sourceCount++] = source;
    }
    return 0;
}

 /* osVirtualToPhysical */

 /* MAX_RATIO, followed by UNITY_PITCH */

    /* 1 / UNITY_PITCH */

Acmd *alResamplePull(ALResampler_s *filter, s16 *outp, s32 outCnt, s32 sampleOffset, Acmd *p)
{
    ALResampler_s *f = filter;
    Acmd *ptr = p;
    s16 inp;
    s32 inCount;
#if __SIZEOF_POINTER__ > 4
    ALFilter_s14_2 *source = GUEST_GET(f->filter.source, ALFilter_s14_2 *);
#else
#line 65
    ALFilter_s14_2 *source = f->filter.source;
#endif
#line 66
    s32 incr;
    f32 finCount;
    f32 ratio;
    f32 unity;

    inp = 320; /* AL_DECODER_OUT */

    if (!outCnt)
        return ptr;

    if (f->upitch) {

#if __SIZEOF_POINTER__ > 4
        ptr = (*GUEST_GET(source->handler, ALCmdHandler))(source, &inp, outCnt, sampleOffset, p);
#else
#line 78
        ptr = (*source->handler)(source, &inp, outCnt, sampleOffset, p);
#endif
#line 79
        aDMEMMove(ptr++, inp, *outp, outCnt << 1);

    } else {

        if (f->ratio > g_audioResamplerMaximumRatio) f->ratio = g_audioResamplerMaximumRatio;

        ratio = f->ratio;
        unity = g_audioResamplerFixedPointUnit;
        f->ratio = (f32)(s32)(ratio * unity) * g_audioResamplerInverseFixedPointUnit;

        finCount = f->delta + (f->ratio * (f32)outCnt);
        inCount = (s32)finCount;
        f->delta = finCount - (f32)inCount;

#if __SIZEOF_POINTER__ > 4
        ptr = (*GUEST_GET(source->handler, ALCmdHandler))(source, &inp, inCount, sampleOffset, p);
#else
#line 93
        ptr = (*source->handler)(source, &inp, inCount, sampleOffset, p);
#endif
#line 94

        incr = (s32)(f->ratio * unity);
        aSetBuffer(ptr++, 0, inp, *outp, outCnt << 1);
#if __SIZEOF_POINTER__ > 4
        aResample(ptr++, f->first, incr, osVirtualToPhysical(GUEST_GET(f->state, void *)));
#else
#line 97
        aResample(ptr++, f->first, incr, osVirtualToPhysical(f->state));
#endif
#line 98
        f->first = 0;
    }

    return ptr;
}

/** Apply a control message to this node and forward handled messages. */
s32 alResampleParam(void *resampler, s32 parameterId, s32 parameterValue) {
    void *node = resampler;
    void *target;
    void (*callback)(void *, s32, s32);

    {
        s32 sw_message_value = parameterId;
        sw_message_value -= (1);
        if ((unsigned int)sw_message_value > 8) {
            goto sw_message_default;
        }
        switch (sw_message_value) {
        case 0: goto sw_message_1;
        case 1: goto sw_message_default;
        case 2: goto sw_message_default;
        case 3: goto sw_message_4;
        case 4: goto sw_message_default;
        case 5: goto sw_message_default;
        case 6: goto sw_message_7;
        case 7: goto sw_message_8;
        case 8: goto sw_message_9;
        }
    }
    do {
    sw_message_1:
        *(s32 *)resampler = parameterValue;
        break;
    sw_message_4:
        ((AudioReverbParameterStateView *)(node))->delta = 0;
        ((AudioReverbParameterStateView *)(node))->first = 1;
        ((AudioReverbParameterStateView *)(node))->motion = 0;
        ((AudioReverbParameterStateView *)(node))->upitch = 0;
#if __SIZEOF_POINTER__ > 4
        target = GUEST_GET(*(N64cGuestPtr *)resampler, void *);
#else
#line 136
        target = *(void **)resampler;
#endif
#line 137
        if (target != 0) {
#if __SIZEOF_POINTER__ > 4
            callback = GUEST_GET_CB(((struct CallbackStateC *) ((char *) target))->callback, void (*)(void *, s32,  s32));
#else
#line 139
            callback = ((struct CallbackStateC *) ((char *) target))->callback;
#endif
#line 140
            callback(target, 4, 0);
        }
        break;
    sw_message_9:
        ((AudioReverbParameterStateView *)(node))->motion = 1;
#if __SIZEOF_POINTER__ > 4
        target = GUEST_GET(*(N64cGuestPtr *)resampler, void *);
#else
#line 144
        target = *(void **)resampler;
#endif
#line 145
        if (target != 0) {
#if __SIZEOF_POINTER__ > 4
            callback = GUEST_GET_CB(((struct CallbackStateC *) ((char *) target))->callback, void (*)(void *, s32,  s32));
#else
#line 147
            callback = ((struct CallbackStateC *) ((char *) target))->callback;
#endif
#line 148
            callback(target, 9, 0);
        }
        break;
    sw_message_7:
        ((AudioReverbParameterStateView *)(node))->ratio = parameterValue;
        break;
    sw_message_8:
        ((AudioReverbParameterStateView *)(node))->upitch = 1;
        break;
    sw_message_default:
#if __SIZEOF_POINTER__ > 4
        target = GUEST_GET(*(N64cGuestPtr *)resampler, void *);
#else
#line 157
        target = *(void **)resampler;
#endif
#line 158
        if (target != 0) {
#if __SIZEOF_POINTER__ > 4
            callback = GUEST_GET_CB(((struct CallbackStateC *) ((char *) target))->callback, void (*)(void *, s32,  s32));
#else
#line 160
            callback = ((struct CallbackStateC *) ((char *) target))->callback;
#endif
#line 161
            callback(target, parameterId, parameterValue);
        }
        break;

    } while (0);

    return 0;
}

 /* _saveBuffer */
Acmd *alFxPull(struct ALFx *filter, s16 *outp, s32 outCount, s32 sampleOffset, Acmd *p)
{
    Acmd *ptr = p;
    struct ALFx *r = filter;
#if __SIZEOF_POINTER__ > 4
    ALFilter_s14_2 *source = GUEST_GET(r->filter.source, ALFilter_s14_2 *);
#else
#line 175
    ALFilter_s14_2 *source = (ALFilter_s14_2 *)r->filter.source;
#endif
#line 176
    s16 i, buff1, buff2, input, output;
    s16 *in_ptr, *out_ptr, gain, *prev_out_ptr = 0;
    ALDelay28 *d, *pd;

    if (!source)
#if defined(VERSION_DE)
        __assert(&g_audioResamplerAssertText, g_audioResamplerSourceText, 75);
#elif defined(VERSION_EU)
        __assert(g_audioResamplerAssertTextEu, g_audioResamplerSourceText, 75);
#elif defined(VERSION_EU_X)
        __assert(g_audioResamplerAssertTextEuX, g_audioResamplerSourceText, 75);
#elif defined(VERSION_US)
        __assert(&g_playerSecondaryLightRadius, g_audioResamplerSourceText, 75);
#else
        __assert(g_audioResamplerAssertTextEu, g_audioResamplerSourceText, 75);
#endif

#if __SIZEOF_POINTER__ > 4
    ptr = (*GUEST_GET(source->handler, ALCmdHandler))(source, outp, outCount, sampleOffset, p);
#else
#line 193
    ptr = (*source->handler)(source, outp, outCount, sampleOffset, p);
#endif
#line 194

    input = 1728;
    output = 2048;
    buff1 = 0;
    buff2 = 320;

    aSetBuffer(ptr++, 0, 0, 0, outCount << 1);
    aMix(ptr++, 0, 0xda83, 1728, input);
    aMix(ptr++, 0, 0x5a82, 2048, input);
#if __SIZEOF_POINTER__ > 4
    ptr = _saveBuffer(r, GUEST_GET(r->input, s16 *), input, outCount, ptr);
#else
#line 203
    ptr = _saveBuffer(r, r->input, input, outCount, ptr);
#endif
#line 204

    aClearBuffer(ptr++, output, outCount << 1);

    for (i = 0; i < r->section_count; i++) {
#if __SIZEOF_POINTER__ > 4
        d = &GUEST_GET(r->delay, struct ALDelay28 *)[i];
#else
#line 208
        d = &r->delay[i];
#endif
#line 209
#if __SIZEOF_POINTER__ > 4
        in_ptr = &GUEST_GET(r->input, s16 *)[-d->input];
#else
#line 209
        in_ptr = &r->input[-d->input];
#endif
#line 210
#if __SIZEOF_POINTER__ > 4
        out_ptr = &GUEST_GET(r->input, s16 *)[-d->output];
#else
#line 210
        out_ptr = &r->input[-d->output];
#endif
#line 211

        if (in_ptr == prev_out_ptr) {
            { s16 t = buff2; buff2 = buff1; buff1 = t; };
        } else {
            ptr = _loadBuffer(r, in_ptr, buff1, outCount, ptr);
        }
        ptr = _loadOutputBuffer(r, d, buff2, outCount, ptr);

        if (d->ffcoef) {
            aMix(ptr++, 0, (u16)d->ffcoef, buff1, buff2);
#if __SIZEOF_POINTER__ > 4
            if (!GUEST_GET_WORD(d->rs) && !GUEST_GET_WORD(d->lp)) {
#else
#line 221
            if (!d->rs && !d->lp) {
#endif
#line 222
                ptr = _saveBuffer(r, out_ptr, buff2, outCount, ptr);
            }
        }

        if (d->fbcoef) {
            aMix(ptr++, 0, (u16)d->fbcoef, buff2, buff1);
            ptr = _saveBuffer(r, in_ptr, buff1, outCount, ptr);
        }

#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(d->lp))
#else
#line 231
        if (d->lp)
#endif
#line 232
#if __SIZEOF_POINTER__ > 4
            ptr = _filterBuffer(GUEST_GET(d->lp, void *), buff2, outCount, ptr);
#else
#line 232
            ptr = _filterBuffer(d->lp, buff2, outCount, ptr);
#endif
#line 233

#if __SIZEOF_POINTER__ > 4
        if (!GUEST_GET_WORD(d->rs))
#else
#line 234
        if (!d->rs)
#endif
#line 235
            ptr = _saveBuffer(r, out_ptr, buff2, outCount, ptr);

        if (d->gain)
            aMix(ptr++, 0, (u16)d->gain, buff2, output);

#if __SIZEOF_POINTER__ > 4
        prev_out_ptr = &GUEST_GET(r->input, s16 *)[d->output];
#else
#line 240
        prev_out_ptr = &r->input[d->output];
#endif
#line 241
    }

#if __SIZEOF_POINTER__ > 4
    GUEST_SET(r->input, GUEST_GET(r->input, s16 *) + outCount);
#else
#line 243
    r->input += outCount;
#endif
#line 244
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET(r->input, s16 *) > &GUEST_GET(r->base, s16 *)[r->length])
#else
#line 244
    if (r->input > &r->base[r->length])
#endif
#line 245
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(r->input, GUEST_GET(r->input, s16 *) - r->length);
#else
#line 245
        r->input -= r->length;
#endif
#line 246

    aDMEMMove(ptr++, output, 1728, outCount << 1);

    return ptr;
}

#if defined(VERSION_US)
unsigned int k_ReverbEncodedWords[3] = {
    0x540000A0, 0x6E020066, 0x000000A0,
};
#endif

#if defined(VERSION_EU)
unsigned int k_reverbCenteredScaleWords[3] = {
    0x00000000, 0x41F00000, 0x00000000,
};
#endif
