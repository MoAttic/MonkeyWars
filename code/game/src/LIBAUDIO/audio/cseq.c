#include "LIBAUDIO/libaudio.h"




/* alCSeqNewMarker, drafted from ultralib src/audio/cseq.c: fill a compressed-sequence marker
   with the track state of the first event at or after the given tick count, stepping a scratch
   copy of the sequence. The -O3 library inlined alCSeqNew and alCSeqNextEvent into it; they are
   static inline helpers here, with alCSeqNew's u32-to-float conversion written out against the
   cartridge constants and each deltaFlag store made through a pointer local, as the library's
   -fforce-addr kept it frame-relative. */

 /* __readVarLen */

 /* __alCSeqGetTrackEvent */

 /* 4294967296.0 */

 /* 1.0f */
static inline void alCSeqNewMarkerInitSequence(ALCSeq *seq, u8 *ptr)
{
    u32 i, tmpOff, flagTmp;
    f64 t;
    s32 division;
    u32 *deltaFlag;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(seq->base, (ALCMidiHdr *)ptr);
#else
#line 26
    seq->base = (ALCMidiHdr *)ptr;
#endif
#line 27
    seq->validTracks = 0;
    seq->lastDeltaTicks = 0;
    seq->lastTicks = 0;
    deltaFlag = &seq->deltaFlag;
    *deltaFlag = 1;
    for (i = 0; i < 16; i++) {
        seq->lastStatus[i] = 0;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(seq->curBUPtr[i], 0);
#else
#line 34
        seq->curBUPtr[i] = 0;
#endif
#line 35
        seq->curBULen[i] = 0;
#if __SIZEOF_POINTER__ > 4
        tmpOff = GUEST_GET(seq->base, ALCMidiHdr *)->trackOffset[i];
#else
#line 36
        tmpOff = seq->base->trackOffset[i];
#endif
#line 37
        if (tmpOff) {
            flagTmp = 1 << i;
            seq->validTracks |= flagTmp;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(seq->curLoc[i], GUEST_PTR((GUEST_WORD(u32, ptr) + tmpOff), u8 *));
#else
#line 40
            seq->curLoc[i] = (u8 *)((u32)ptr + tmpOff);
#endif
#line 41
            seq->evtDeltaTicks[i] = __readVarLen(seq, i);
        } else
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(seq->curLoc[i], 0);
#else
#line 43
            seq->curLoc[i] = 0;
#endif
#line 44
    }
#if __SIZEOF_POINTER__ > 4
    division = GUEST_GET(seq->base, ALCMidiHdr *)->division;
#else
#line 45
    division = seq->base->division;
#endif
#line 46
    t = (f64)division;
    if (division < 0) {
        t += g_compressedMarkerDivisionUnsignedBias;
    }
    seq->qnpt = g_compressedMarkerQuarterNoteUnit / (f32)t;
}

static inline void nextSequenceEvent(ALCSeq *seq, ALEvent *evt)
{
    u32 i;
    u32 firstTime = 0xFFFFFFFF;
    u32 firstTrack = 16;
    u32 lastTicks = seq->lastDeltaTicks;
    u32 *deltaFlag;
    for (i = 0; i < 16; i++) {
        if ((seq->validTracks >> i) & 1) {
            if (seq->deltaFlag)
                seq->evtDeltaTicks[i] -= lastTicks;
            if (firstTrack == 16 || seq->evtDeltaTicks[i] < firstTime) {
                firstTime = seq->evtDeltaTicks[i];
                firstTrack = i;
            }
        }
    }
    if (firstTrack == 16) {
        evt->type = AL_SEQ_END_EVT;
        evt->msg.midi.ticks = 0;
        return;
    }
    __alCSeqGetTrackEvent(seq, firstTrack, evt);
    evt->msg.midi.ticks = firstTime;
    seq->lastTicks += firstTime;
    seq->lastDeltaTicks = firstTime;
    if (evt->type != 0x12)
        seq->evtDeltaTicks[firstTrack] += __readVarLen(seq, firstTrack);
    deltaFlag = &seq->deltaFlag;
    *deltaFlag = 1;
}

void alCSeqNewMarker(ALCSeq *seq, ALCSeqMarker *m, u32 ticks)
{
    ALEvent evt;
    ALCSeq tempSeq;
    s32 i;
#if __SIZEOF_POINTER__ > 4
    alCSeqNewMarkerInitSequence(&tempSeq, GUEST_GET(seq->base, u8 *));
#else
#line 85
    alCSeqNewMarkerInitSequence(&tempSeq, (u8 *)seq->base);
#endif
#line 86
    do {
        m->validTracks = tempSeq.validTracks;
        m->lastTicks = tempSeq.lastTicks;
        m->lastDeltaTicks = tempSeq.lastDeltaTicks;
        for (i = 0; i < 16; i++) {
            m->curLoc[i] = tempSeq.curLoc[i];
            m->curBUPtr[i] = tempSeq.curBUPtr[i];
            m->curBULen[i] = tempSeq.curBULen[i];
            m->lastStatus[i] = tempSeq.lastStatus[i];
            m->evtDeltaTicks[i] = tempSeq.evtDeltaTicks[i];
        }
        nextSequenceEvent(&tempSeq, &evt);
        if (evt.type == AL_SEQ_END_EVT)
            break;
    } while (tempSeq.lastTicks < ticks);
}

/* __getTrackByte, drafted from ultralib src/audio/cseq.c: read the next byte of a compressed
   sequence track, following a back-up block (0xFE, offset, length) into the track's already-read data
   and counting down the back-up length while in it. */
u8 __getTrackByte(ALCSeq *seq, u32 track)
{
    u8 theByte;
    if (seq->curBULen[track]) {
#if __SIZEOF_POINTER__ > 4
        theByte = *GUEST_GET(seq->curBUPtr[track], u8 *);
#else
#line 110
        theByte = *seq->curBUPtr[track];
#endif
#line 111
#if __SIZEOF_POINTER__ > 4
        ((u8 *)n64c_guest_postinc(&(seq->curBUPtr[track]), (long)sizeof(u8)));
#else
#line 111
        seq->curBUPtr[track]++;
#endif
#line 112
        seq->curBULen[track]--;
    } else {
#if __SIZEOF_POINTER__ > 4
        theByte = *GUEST_GET(seq->curLoc[track], u8 *);
#else
#line 114
        theByte = *seq->curLoc[track];
#endif
#line 115
#if __SIZEOF_POINTER__ > 4
        ((u8 *)n64c_guest_postinc(&(seq->curLoc[track]), (long)sizeof(u8)));
#else
#line 115
        seq->curLoc[track]++;
#endif
#line 116
        if (theByte == 0xFE) {
            u8 loBackUp, hiBackUp, theLen, nextByte;
            u32 backup;
#if __SIZEOF_POINTER__ > 4
            nextByte = *GUEST_GET(seq->curLoc[track], u8 *);
#else
#line 119
            nextByte = *seq->curLoc[track];
#endif
#line 120
#if __SIZEOF_POINTER__ > 4
            ((u8 *)n64c_guest_postinc(&(seq->curLoc[track]), (long)sizeof(u8)));
#else
#line 120
            seq->curLoc[track]++;
#endif
#line 121
            if (nextByte != 0xFE) {
                hiBackUp = nextByte;
#if __SIZEOF_POINTER__ > 4
                loBackUp = *GUEST_GET(seq->curLoc[track], u8 *);
#else
#line 123
                loBackUp = *seq->curLoc[track];
#endif
#line 124
#if __SIZEOF_POINTER__ > 4
                ((u8 *)n64c_guest_postinc(&(seq->curLoc[track]), (long)sizeof(u8)));
#else
#line 124
                seq->curLoc[track]++;
#endif
#line 125
#if __SIZEOF_POINTER__ > 4
                theLen = *GUEST_GET(seq->curLoc[track], u8 *);
#else
#line 125
                theLen = *seq->curLoc[track];
#endif
#line 126
#if __SIZEOF_POINTER__ > 4
                ((u8 *)n64c_guest_postinc(&(seq->curLoc[track]), (long)sizeof(u8)));
#else
#line 126
                seq->curLoc[track]++;
#endif
#line 127
                backup = (u32)hiBackUp;
                backup = backup << 8;
                backup += loBackUp;
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(seq->curBUPtr[track], GUEST_GET(seq->curLoc[track], u8 *)- (backup + 4));
#else
#line 130
                seq->curBUPtr[track] = seq->curLoc[track] - (backup + 4);
#endif
#line 131
                seq->curBULen[track] = (u32)theLen;
#if __SIZEOF_POINTER__ > 4
                theByte = *GUEST_GET(seq->curBUPtr[track], u8 *);
#else
#line 132
                theByte = *seq->curBUPtr[track];
#endif
#line 133
#if __SIZEOF_POINTER__ > 4
                ((u8 *)n64c_guest_postinc(&(seq->curBUPtr[track]), (long)sizeof(u8)));
#else
#line 133
                seq->curBUPtr[track]++;
#endif
#line 134
                seq->curBULen[track]--;
            }
        }
    }
    return theByte;
}

void alCSeqNew(ALCSeq *state, u8 *base) {
    f64 converted;
    s32 count;
    u32 entry;
    u32 i;

    i = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(state->base, base);
#else
#line 148
    state->base = base;
#endif
#line 149
    state->validTracks = 0;
    state->lastDeltaTicks = 0;
    state->lastTicks = 0;
    state->deltaFlag = 1;
    do {
        state->lastStatus[i] = 0;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(state->curBUPtr[i], 0);
#else
#line 155
        state->curBUPtr[i] = 0;
#endif
#line 156
        state->curBULen[i] = 0;
#if __SIZEOF_POINTER__ > 4
        entry = GUEST_GET(state->base, ALCMidiHdr *)->trackOffset[i];
#else
#line 157
        entry = state->base->trackOffset[i];
#endif
#line 158
        if (entry != 0) {
            state->validTracks |= 1U << i;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(state->curLoc[i], (u8 *)base + entry);
#else
#line 160
            state->curLoc[i] = (u8 *)base + entry;
#endif
#line 161
            state->evtDeltaTicks[i] = __readVarLen(state, i);
        } else {
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(state->curLoc[i], 0);
#else
#line 163
            state->curLoc[i] = 0;
#endif
#line 164
        }
        i++;
    } while (i < 16U);
#if __SIZEOF_POINTER__ > 4
    count = GUEST_GET(state->base, ALCMidiHdr *)->division;
#else
#line 167
    count = state->base->division;
#endif
#line 168
    converted = (f64)count;
    if (count < 0) {
        converted += g_compressedSequenceDivisionUnsignedBias;
    }
    state->qnpt = g_compressedSequenceQuarterNoteUnit / (f32)converted;
}

void alCSeqNextEvent(ALCSeq *state, ALEvent *result) {
    nextSequenceEvent(state, result);
}

s32 alCSeqGetTicks(ALCSeq *sequenceStorage) {
    struct ALCSeq_s *sequence = sequenceStorage;
    return sequence->lastTicks;
}

f32 alCSeqTicksToSec(ALCSeq *sequenceHandle, s32 tickCount, s32 microsecondsPerQuarter) {
    f64 angle;
    f32 arg1f;
    f32 scaled;
    s32 ticksPerQuarter;
    f64 val;

    angle = (f64)microsecondsPerQuarter;
    arg1f = (f32)tickCount;
    if (microsecondsPerQuarter < 0) {
        angle += g_compressedTicksToSecondsTempoUnsignedBias;
    }
#if __SIZEOF_POINTER__ > 4
    ticksPerQuarter = GUEST_GET(sequenceHandle->base, ALCMidiHdr *)->division;
#else
#line 227
    ticksPerQuarter = sequenceHandle->base->division;
#endif
#line 228
    scaled = arg1f * (f32)angle;
    val = (f64)ticksPerQuarter;
    if (ticksPerQuarter < 0) {
        val += g_compressedTicksToSecondsDivisionUnsignedBias;
    }
    return scaled / ((f32)val * g_compressedTicksToSecondsMicrosecondScale);
}

/* Scales the float argument by the unsigned rate at offset 0x40 of the object behind sequenceHandle times a constant, divides by the unsigned third argument, and returns the quotient converted to unsigned. Adapted from alCSeqTicksToSec with the second argument changed to a float, the product and quotient reordered so the rate term multiplies and the third argument divides, and the result converted to u32 with the explicit 2^31 split. */

u32 alCSeqSecToTicks(ALCSeq *sequenceHandle, f32 seconds, s32 microsecondsPerQuarter) {
    f64 val;
    f64 div;
    f32 arg1f;
    f32 scaled;
    f32 value;
    s32 ticksPerQuarter;
    s32 converted;

#if __SIZEOF_POINTER__ > 4
    ticksPerQuarter = GUEST_GET(sequenceHandle->base, ALCMidiHdr *)->division;
#else
#line 247
    ticksPerQuarter = sequenceHandle->base->division;
#endif
#line 248
    arg1f = seconds;
    val = (f64)ticksPerQuarter;
    if (ticksPerQuarter < 0) {
        val += g_compressedSecondsToTicksDivisionUnsignedBias;
    }
    scaled = arg1f * ((f32)val * g_compressedSecondsToTicksMicrosecondScale);
    div = (f64)microsecondsPerQuarter;
    if (microsecondsPerQuarter < 0) {
        div += g_compressedSecondsToTicksTempoUnsignedBias;
    }
    value = scaled / (f32)div;
#if RAGE_NATIVE_SETTINGS
    {
        extern u32 n64c_f32_to_u32(f32);
        converted = n64c_f32_to_u32(value);
    }
#else
    if (!(g_compressedSecondsToTicksSignedLimit <= value)) {
        converted = (s32)value;
    } else {
        converted = (s32)(value - g_compressedSecondsToTicksSignedLimit);
        converted |= 0x80000000;
    }
#endif
    return converted;
}

void alCSeqSetLoc(ALCSeq *dst, ALCSeqMarker *src) {
    int i;

    dst->validTracks = src->validTracks;
    dst->lastTicks = src->lastTicks;
    dst->lastDeltaTicks = src->lastDeltaTicks;
    for (i = 0; i < 16; i++) {
        dst->curLoc[i] = src->curLoc[i];
        dst->curBUPtr[i] = src->curBUPtr[i];
        dst->curBULen[i] = src->curBULen[i];
        dst->lastStatus[i] = src->lastStatus[i];
        dst->evtDeltaTicks[i] = src->evtDeltaTicks[i];
    }
}

void alCSeqGetLoc(ALCSeq *src, ALCSeqMarker *dst) {
    s32 i;

    dst->validTracks = src->validTracks;
    dst->lastTicks = src->lastTicks;
    dst->lastDeltaTicks = src->lastDeltaTicks;
    for (i = 0; i < 16; i++) {
        dst->curLoc[i] = src->curLoc[i];
        dst->curBUPtr[i] = src->curBUPtr[i];
        dst->curBULen[i] = src->curBULen[i];
        dst->lastStatus[i] = src->lastStatus[i];
        dst->evtDeltaTicks[i] = src->evtDeltaTicks[i];
    }
}

s32 __alCSeqNextDelta(ALCSeq *seq, s32 *result) {
    u32 amount;
    u32 minimum;
    u32 i;

    amount = seq->lastDeltaTicks;
    minimum = -1;
    if (seq->validTracks == 0) {
        return 0;
    }

    for (i = 0; i < 16; i++) {
        if ((seq->validTracks >> i) & 1) {
            if (seq->deltaFlag != 0) {
                seq->evtDeltaTicks[i] -= amount;
            }
            if (seq->evtDeltaTicks[i] < minimum) {
                minimum = seq->evtDeltaTicks[i];
            }
        }
    }

    seq->deltaFlag = 0;
    *result = minimum;
    return 1;
}



s32 __readVarLen(ALCSeq *seq, s32 track) {
    s32 nextByte;
    s32 decodedValue;

    decodedValue = (u8) __getTrackByte(seq, track);
    if (decodedValue & 0x80) {
        decodedValue &= 0x7F;
        do {
            nextByte = (u8) __getTrackByte(seq, track);
            decodedValue = (decodedValue << 7) + (nextByte & 0x7F);
        } while (nextByte & 0x80);
    }
    return decodedValue;
}

/** Read the object word at offset 0x2C. */
s32 alCSPGetState(ALCSPlayer *object) {
    FrontendArchiveHandleView *record = object;
    return record->archiveHandle;
}


/* ROM-grounded data: rodata/shared/800CC540 */
#if defined(VERSION_DE) || defined(VERSION_EU) || defined(VERSION_US)
const unsigned int k_CseqEncodedWords[3] = {
    0x41F00000, 0x00000000, 0x3F800000,
};
#endif
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
const unsigned int k_CseqEncodedWords[2] = {
    0x41F00000, 0x00000000,
};
#endif

#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* ROM-grounded data: src/g_alCSeqNewMarkerConstantWords_Cseq.c */
const float g_alCSeqNewMarkerConstantWords[1] = {
    1.0f,
};
#endif
