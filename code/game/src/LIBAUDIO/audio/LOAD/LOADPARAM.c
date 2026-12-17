#define LIBAUDIO_HIDE_alLoadParam
#include "LIBAUDIO/libaudio.h"

/* alLoadParam, drafted from ultralib src/audio/load.c: set a load filter's wave table, choosing the
   pull handler and loop points by the table's type, or reset its decode state. This cartridge's
   version has no table length rounding and a third wave type (2) handled by Audio_LoadDecodedSamples; the
   handlers are addressed by the cartridge at 0x002Cxxxx (alAdpcmPull_Address, alRaw16Pull_Address, Audio_LoadDecodedSamples_Address). */
 /* alCopy */

 /* alAdpcmPull */
 /* alRaw16Pull */
 /* the type 2 pull handler */

s32 alLoadParam(void *filter, s32 paramID, struct ALWaveTable_s *param)
{
    ALLoadFilter48_2 *a = (ALLoadFilter48_2 *)filter;
    ALFilter_s14 *f = (ALFilter_s14 *)filter;

    switch (paramID) {
        case 5: /* AL_FILTER_SET_WAVETABLE */
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(a->table, param);
#else
#line 21
            a->table = param;
#endif
#line 22
#if __SIZEOF_POINTER__ > 4
            a->memin = (s32)GUEST_GET_WORD(GUEST_GET(a->table, struct ALWaveTable_s *)->base);
#else
#line 22
            a->memin = (s32)a->table->base;
#endif
#line 23
            a->sample = 0;
#if __SIZEOF_POINTER__ > 4
            switch (GUEST_GET(a->table, struct ALWaveTable_s *)->type) {
#else
#line 24
            switch (a->table->type) {
#endif
#line 25
                case 0: /* AL_ADPCM_WAVE */
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET_CB(f->handler, &alAdpcmPull_Address);
#else
#line 26
                    f->handler = &alAdpcmPull_Address;
#endif
#line 27
#if __SIZEOF_POINTER__ > 4
                    a->bookSize = 2 * GUEST_GET(GUEST_GET(a->table, struct ALWaveTable_s *)->waveInfo.adpcmWave.book, ALADPCMBook *)->order *
#else
#line 27
                    a->bookSize = 2 * a->table->waveInfo.adpcmWave.book->order *
#endif
#line 28
#if __SIZEOF_POINTER__ > 4
                        GUEST_GET(GUEST_GET(a->table, struct ALWaveTable_s *)->waveInfo.adpcmWave.book, ALADPCMBook *)->npredictors * 8;
#else
#line 28
                        a->table->waveInfo.adpcmWave.book->npredictors * 8;
#endif
#line 29
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET_WORD(GUEST_GET(a->table, struct ALWaveTable_s *)->waveInfo.adpcmWave.loop)) {
#else
#line 29
                    if (a->table->waveInfo.adpcmWave.loop) {
#endif
#line 30
#if __SIZEOF_POINTER__ > 4
                        a->loop.start = GUEST_GET(GUEST_GET(a->table, struct ALWaveTable_s *)->waveInfo.adpcmWave.loop, ALRawLoop *)->start;
#else
#line 30
                        a->loop.start = a->table->waveInfo.adpcmWave.loop->start;
#endif
#line 31
#if __SIZEOF_POINTER__ > 4
                        a->loop.end = GUEST_GET(GUEST_GET(a->table, struct ALWaveTable_s *)->waveInfo.adpcmWave.loop, ALRawLoop *)->end;
#else
#line 31
                        a->loop.end = a->table->waveInfo.adpcmWave.loop->end;
#endif
#line 32
#if __SIZEOF_POINTER__ > 4
                        a->loop.count = GUEST_GET(GUEST_GET(a->table, struct ALWaveTable_s *)->waveInfo.adpcmWave.loop, ALRawLoop *)->count;
#else
#line 32
                        a->loop.count = a->table->waveInfo.adpcmWave.loop->count;
#endif
#line 33
#if __SIZEOF_POINTER__ > 4
                        ((void (*)(void *, void *, s32))alCopy)(GUEST_GET(GUEST_GET(a->table, struct ALWaveTable_s *)->waveInfo.adpcmWave.loop, ALADPCMloop *)->state,
#else
#line 33
                        ((void (*)(void *, void *, s32))alCopy)(a->table->waveInfo.adpcmWave.loop->state,
#endif
#line 34
#if __SIZEOF_POINTER__ > 4
                                      GUEST_GET(a->lstate, void *), sizeof(ADPCM_STATE));
#else
#line 34
                                      a->lstate, sizeof(ADPCM_STATE));
#endif
#line 35
                    } else {
                        a->loop.start = a->loop.end = a->loop.count = 0;
                    }
                    break;

                case 1: /* AL_RAW16_WAVE */
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET_CB(f->handler, &alRaw16Pull_Address);
#else
#line 41
                    f->handler = &alRaw16Pull_Address;
#endif
#line 42
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET_WORD(GUEST_GET(a->table, struct ALWaveTable_s *)->waveInfo.rawWave.loop)) {
#else
#line 42
                    if (a->table->waveInfo.rawWave.loop) {
#endif
#line 43
#if __SIZEOF_POINTER__ > 4
                        a->loop.start = GUEST_GET(GUEST_GET(a->table, struct ALWaveTable_s *)->waveInfo.rawWave.loop, ALRawLoop *)->start;
#else
#line 43
                        a->loop.start = a->table->waveInfo.rawWave.loop->start;
#endif
#line 44
#if __SIZEOF_POINTER__ > 4
                        a->loop.end = GUEST_GET(GUEST_GET(a->table, struct ALWaveTable_s *)->waveInfo.rawWave.loop, ALRawLoop *)->end;
#else
#line 44
                        a->loop.end = a->table->waveInfo.rawWave.loop->end;
#endif
#line 45
#if __SIZEOF_POINTER__ > 4
                        a->loop.count = GUEST_GET(GUEST_GET(a->table, struct ALWaveTable_s *)->waveInfo.rawWave.loop, ALRawLoop *)->count;
#else
#line 45
                        a->loop.count = a->table->waveInfo.rawWave.loop->count;
#endif
#line 46
                    } else {
                        a->loop.start = a->loop.end = a->loop.count = 0;
                    }
                    break;

                case 2:
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET_CB(f->handler, &Audio_LoadDecodedSamples_Address);
#else
#line 52
                    f->handler = &Audio_LoadDecodedSamples_Address;
#endif
#line 53
                    a->loop.start = a->loop.end = a->loop.count = 0;
                    break;

                default:
                    break;
            }
            break;

        case 4: /* AL_FILTER_RESET */
            a->lastsam = 0;
            a->first = 1;
            a->sample = 0;

#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(a->table)) {
#else
#line 66
            if (a->table) {
#endif
#line 67
#if __SIZEOF_POINTER__ > 4
                a->memin = (s32)GUEST_GET_WORD(GUEST_GET(a->table, struct ALWaveTable_s *)->base);
#else
#line 67
                a->memin = (s32)a->table->base;
#endif
#line 68
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET(a->table, struct ALWaveTable_s *)->type == 0) {
#else
#line 68
                if (a->table->type == 0) {
#endif
#line 69
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET_WORD(GUEST_GET(a->table, struct ALWaveTable_s *)->waveInfo.adpcmWave.loop))
#else
#line 69
                    if (a->table->waveInfo.adpcmWave.loop)
#endif
#line 70
#if __SIZEOF_POINTER__ > 4
                        a->loop.count = GUEST_GET(GUEST_GET(a->table, struct ALWaveTable_s *)->waveInfo.adpcmWave.loop, ALRawLoop *)->count;
#else
#line 70
                        a->loop.count = a->table->waveInfo.adpcmWave.loop->count;
#endif
#line 71
#if __SIZEOF_POINTER__ > 4
                } else if (GUEST_GET(a->table, struct ALWaveTable_s *)->type == 1) {
#else
#line 71
                } else if (a->table->type == 1) {
#endif
#line 72
#if __SIZEOF_POINTER__ > 4
                    if (GUEST_GET_WORD(GUEST_GET(a->table, struct ALWaveTable_s *)->waveInfo.rawWave.loop))
#else
#line 72
                    if (a->table->waveInfo.rawWave.loop)
#endif
#line 73
#if __SIZEOF_POINTER__ > 4
                        a->loop.count = GUEST_GET(GUEST_GET(a->table, struct ALWaveTable_s *)->waveInfo.rawWave.loop, ALRawLoop *)->count;
#else
#line 73
                        a->loop.count = a->table->waveInfo.rawWave.loop->count;
#endif
#line 74
                }
            }
            break;

        default:
            break;
    }
    return 0;
}

/* _decodeChunk, libultra's ADPCM chunk decoder called by alAdpcmPull (alAdpcmPull): DMA the next
   ADPCM bytes into DMEM aligned down to 8 bytes, set the loop state when looping, and queue the ADPCM
   decode of tsam samples. */
Acmd *_decodeChunk(Acmd *ptr, ALLoadFilter48_2 *f, s32 tsam, s32 nbytes, s16 outp, s16 inp, u32 flags)
{
    s32 dramAlign, dramLoc;

    if (nbytes > 0) {
#if __SIZEOF_POINTER__ > 4
        dramLoc = (GUEST_GET_CB(f->dma, ALDMAproc))(f->memin, nbytes, GUEST_GET(f->dmaState, void *));
#else
#line 91
        dramLoc = (f->dma)(f->memin, nbytes, f->dmaState);
#endif
#line 92
        dramAlign = dramLoc & 0x7;
        nbytes += dramAlign;
        aSetBuffer(ptr++, 0, inp, 0, nbytes + 8 - (nbytes & 0x7));
        aLoadBuffer(ptr++, dramLoc - dramAlign);
    } else
        dramAlign = 0;

    if (flags & 0x02) {
#if __SIZEOF_POINTER__ > 4
        aSetLoop(ptr++, (((u32)GUEST_GET_WORD((f->lstate))) & 0x1FFFFFFF));
#else
#line 100
        aSetLoop(ptr++, ((u32)(f->lstate) & 0x1FFFFFFF));
#endif
#line 101
    }

    aSetBuffer(ptr++, 0, inp + dramAlign, outp, tsam << 1);
#if __SIZEOF_POINTER__ > 4
    aADPCMdec(ptr++, flags, (((u32)GUEST_GET_WORD((f->state))) & 0x1FFFFFFF));
#else
#line 104
    aADPCMdec(ptr++, flags, ((u32)(f->state) & 0x1FFFFFFF));
#endif
#line 105
#if __SIZEOF_POINTER__ > 4
    f->first = 0;
#else
#line 105
    f->first = 0;
#endif
#line 106

    return ptr;
}


/* 802C6A00_18.CPP */

/* 802C6A00_19.CPP */

/* 802C6A00_2.CPP */

/* 802C6A00_3.CPP */
