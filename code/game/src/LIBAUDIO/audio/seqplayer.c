#include "LIBAUDIO/libaudio.h"

/* seqplayer_2.c */
 /* 2147483648.0f */

                        /* __handleNextSeqEvent */
                   /* __setUsptFromTempo */
extern ALMicroTime alEvtqNextEvent(ALEventQueue *, ALEvent *);

    /* alEvtqNextEvent */
extern void alEvtqFlushType(ALEventQueue *, s16);

extern char addrLow_Device_EnableTriggerActor[];

extern char addrLow_Link_ClearActorStateBit[];

void __initChanState(void *playerObject);
void Seqplayer_AdvanceSequenceEvent(ALSeqPlayer *seqp);
void Seqplayer_HandleSequenceMidiEvent(ALSeqPlayer *seqp, ALEvent *event);
void Seqplayer_ReleaseSequenceVoice(ALSeqPlayer *voicePool, void *voice);
void Seqplayer_SetTempoMicrosecondsPerTick(ALSeqPlayer *player, f32 tempo);
void __handleMetaMsg(ALSeqPlayer *player, ALEvent *metaEvent);
void __initFromBank(void *seqPlayer, void *instrumentBank);
void __postNextSeqEvent(void *seqPlayer);
void __seqpReleaseVoice(void *seqPlayer, void *releasedVoice, s32 releaseDuration);
void __seqpStopOsc(void *seqPlayer, void *voiceState);
s32 __voiceNeedsNoteKill(void *sequencePlayer, s32 targetVoice, s32 releaseDeadline);
int __vsDelta(void *voiceObject, int currentTime);
s16 __vsVol(ALVoiceState *vs, ALSeqPlayer *seqp);
void *__lookupSoundQuick(void *seqPlayer, s32 noteKey, s32 noteVelocity, s32 channelNumber);
ALVoiceState *__lookupVoice(ALSeqPlayer *seqp, u8 key, u8 channel);

void __setInstChanState(void *seqPlayer, void *selectedInstrument, s32 channelNumber);
s32 __vsPan(void *voiceObject, void *playerObject);
void __resetPerfChanState(void *playerObject, s32 index);

/* seqplayer.c */
/* seqplayer.c */
/* 802B3B80_2.CPP */
#if defined(VERSION_EU)
extern void __initChanState(void *);

void Seqplayer_CreateSequencePlayer(ALSeqPlayer *seqp, InitParams *c) {
    void *heap = c->context;
#if __SIZEOF_POINTER__ > 4
    void *drvr = GUEST_GET(g_audioGlobals, ALGlobals *);
#else
#line 45
    void *drvr = g_audioGlobals;
#endif
    ALVoiceState *vs;
    ALVoiceState *voices;
    ALEventListItem *items;
    s32 i;
    seqp->chanMask = 0xFF;
    seqp->uspt = 0x1E8;
    seqp->bank = 0;
    seqp->target = 0;
    seqp->nextDelta = 0;
    seqp->state = 0;
    seqp->vol = 0x7FFF;
    seqp->drvr = drvr;
    seqp->debugFlags = c->debugFlags;
    seqp->frameTime = 0x3E80;
    seqp->curTime = 0;
    seqp->initOsc = c->value10;
    seqp->updateOsc = c->value14;
    seqp->stopOsc = c->value18;
    seqp->loopStart = 0;
    seqp->loopEnd = 0;
    seqp->loopCount = 0;
    seqp->nextEvent.type = 9;
    seqp->maxChannels = c->kind;
    seqp->chanState = alHeapDBAlloc(0, 0, heap, c->kind, sizeof(ALChanState));
    __initChanState(seqp);
    voices = alHeapDBAlloc(0, 0, heap, c->count38, sizeof(ALVoiceState));
    seqp->vFreeList = 0;
    for (i = 0; i < c->count38; i++) {
        vs = &voices[i];
        vs->next = seqp->vFreeList;
        seqp->vFreeList = vs;
    }
    seqp->vAllocHead = 0;
    seqp->vAllocTail = 0;
    items = alHeapDBAlloc(0, 0, heap, c->count1C, sizeof(ALEventListItem));
    alEvtqNew(&seqp->evtq, items, c->count1C);
    seqp->node.next = 0;
    seqp->node.handler = &Seqplayer_ProcessSequenceEvents_Address;
    seqp->node.clientData = seqp;
#if __SIZEOF_POINTER__ > 4
    alSynAddPlayer(GUEST_GET(g_audioGlobals, ALGlobals *), seqp);
#else
#line 85
    alSynAddPlayer(g_audioGlobals, seqp);
#endif
}
#endif

/* 802B54A0.CPP */
#if !(defined(VERSION_EU))

void alSeqpNew(ALSeqPlayer *p, ALSeqpConfig *c) {
#if __SIZEOF_POINTER__ > 4
    void *heap = GUEST_GET(c->heap, void *);
#else
#line 93
    void *heap = c->heap;
#endif
#line 94
#if __SIZEOF_POINTER__ > 4
    void *driver = GUEST_GET(g_audioGlobals, ALGlobals *);
#else
#line 94
    void *driver = g_audioGlobals;
#endif
    ALVoiceState *voice;
    void *events;
    s32 i;
    p->chanMask = 255;
    p->uspt = 488;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(p->bank, 0);
#else
#line 100
    p->bank = 0;
#endif
#line 101
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(p->target, 0);
#else
#line 101
    p->target = 0;
#endif
#line 102
    p->nextDelta = 0;
    p->state = 0;
    p->vol = 32767;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(p->drvr, driver);
#else
#line 105
    p->drvr = driver;
#endif
#line 106
    p->debugFlags = c->debugFlags;
    p->frameTime = 16000;
    p->curTime = 0;
    p->initOsc = c->initOsc;
    p->updateOsc = c->updateOsc;
    p->stopOsc = c->stopOsc;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(p->loopStart, 0);
#else
#line 112
    p->loopStart = 0;
#endif
#line 113
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(p->loopEnd, 0);
#else
#line 113
    p->loopEnd = 0;
#endif
#line 114
    p->loopCount = 0;
    p->nextEvent.type = 9;
    p->maxChannels = c->maxChannels;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(p->chanState, alHeapDBAlloc(0, 0, heap, c->maxChannels, 16));
#else
#line 117
    p->chanState = alHeapDBAlloc(0, 0, heap, c->maxChannels, 16);
#endif
#line 118
    __initChanState(p);
    {
        ALVoiceState *base = alHeapDBAlloc(0, 0, heap, c->maxVoices, 56);
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(p->vFreeList, 0);
#else
#line 121
        p->vFreeList = 0;
#endif
#line 122
        i = 0;
        if (c->maxVoices > 0) {
            voice = base;
            do {
                voice->next = p->vFreeList;
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(p->vFreeList, voice);
#else
#line 127
                p->vFreeList = voice;
#endif
#line 128
                i++;
                voice++;
            } while (i < c->maxVoices);
        }
    }
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(p->vAllocHead, 0);
#else
#line 133
    p->vAllocHead = 0;
#endif
#line 134
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(p->vAllocTail, 0);
#else
#line 134
    p->vAllocTail = 0;
#endif
#line 135
    events = alHeapDBAlloc(0, 0, heap, c->maxEvents, 28);
    alEvtqNew(&p->evtq, events, c->maxEvents);
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(p->node.next, 0);
#else
#line 137
    p->node.next = 0;
#endif
#line 138
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_CB(p->node.handler, (ALVoiceHandler)&Seqplayer_ProcessSequenceEvents_Address);
#else
#line 138
    p->node.handler = (ALVoiceHandler)&Seqplayer_ProcessSequenceEvents_Address;
#endif
#line 139
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(p->node.clientData, p);
#else
#line 139
    p->node.clientData = p;
#endif
#line 140
#if __SIZEOF_POINTER__ > 4
    alSynAddPlayer(GUEST_GET(g_audioGlobals, ALGlobals *), p);
#else
#line 140
    alSynAddPlayer(g_audioGlobals, p);
#endif
}
#endif

/* SEQPLAYER.CPP */
#if defined(VERSION_US_REV1)
extern char addrLow_Device_EnableTriggerActor[];
extern char addrLow_Link_ClearActorStateBit[];
void * g_seqplayerDeviceLinkCallbackAddresses[3] = {
    (void *)&addrLow_Device_EnableTriggerActor, (void *)&addrLow_Link_ClearActorStateBit, 0,
};
#endif

/* seqplayer_data.c */
#if defined(VERSION_US)
unsigned int k_seqplayerTempoTagWords[3] = {
    0x74656D54, 0x00008855, 0x02000800,
};
#endif

#if defined(VERSION_EU_X)
unsigned int k_seqplayerPointerWords[3] = {
    0x002056F0, 0x0027924C, 0x00000000,
};
#endif

/* K_WEAPONAIENCODEDWORDS.CPP */
#if defined(VERSION_EU)
float k_WeaponaiEncodedWords[3] = {
    1.0f, 1024.0f, 0.0009765625f,
};
#endif

/* SEQPLAYER.CPP */
extern const char g_audioSeqplayerText[18];

/* seqplayer.c */
                 /* alEvtqFlushType */

        /* __vsVol */
                 /* __assert */

ALMicroTime Seqplayer_ProcessSequenceEvents(void *node)
{
    ALSeqPlayer *seqp = node;
    ALEvent evt;
    ALVoice *voice;
    ALMicroTime delta;
    ALVoiceState *vs;
    void *oscState;
    f32 oscValue;
    u8 chan;
    u32 tremelo;
    u8 *tremeloSlot;

    do {
        switch (seqp->nextEvent.type) {
        case 0: /* AL_SEQ_REF_EVT */
            Seqplayer_AdvanceSequenceEvent(seqp);
            break;
        case 9: /* AL_SEQP_API_EVT */
            __builtin_memset(&evt, 0, sizeof(evt));
            evt.type = 9;
            alEvtqPostEvent(&seqp->evtq, (ALEvent *)&evt, seqp->frameTime);
            break;
        case 5: /* AL_NOTE_END_EVT */
#if __SIZEOF_POINTER__ > 4
            voice = GUEST_GET(seqp->nextEvent.msg.note.voice, ALVoice *);
#else
#line 228
            voice = seqp->nextEvent.msg.note.voice;
#endif
#line 229
#if __SIZEOF_POINTER__ > 4
            alSynStopVoice(GUEST_GET(seqp->drvr, ALSynth *), voice);
#else
#line 229
            alSynStopVoice(seqp->drvr, voice);
#endif
#line 230
#if __SIZEOF_POINTER__ > 4
            alSynFreeVoice(GUEST_GET(seqp->drvr, ALSynth *), voice);
#else
#line 230
            alSynFreeVoice(seqp->drvr, voice);
#endif
#line 231
#if __SIZEOF_POINTER__ > 4
            vs = GUEST_GET(voice->clientPrivate, ALVoiceState *);
#else
#line 231
            vs = (ALVoiceState *)voice->clientPrivate;
#endif
#line 232
            if (vs->flags)
                __seqpStopOsc(seqp, vs);
            Seqplayer_ReleaseSequenceVoice(seqp, voice);
            break;
        case 6: /* AL_SEQP_ENV_EVT */
#if __SIZEOF_POINTER__ > 4
            voice = GUEST_GET(seqp->nextEvent.msg.vol.voice, ALVoice *);
#else
#line 237
            voice = seqp->nextEvent.msg.vol.voice;
#endif
#line 238
#if __SIZEOF_POINTER__ > 4
            vs = GUEST_GET(voice->clientPrivate, ALVoiceState *);
#else
#line 238
            vs = (ALVoiceState *)voice->clientPrivate;
#endif
#line 239
            if (vs->envPhase == 0)
                vs->envPhase = 1;
            delta = seqp->nextEvent.msg.vol.delta;
            vs->envGain = seqp->nextEvent.msg.vol.vol;
            vs->envEndTime = seqp->curTime + delta;
#if __SIZEOF_POINTER__ > 4
            alSynSetVol(GUEST_GET(seqp->drvr, ALSynth *), voice, __vsVol(vs, seqp), delta);
#else
#line 244
            alSynSetVol(seqp->drvr, voice, __vsVol(vs, seqp), delta);
#endif
#line 245
            break;
        case 22: /* AL_TREM_OSC_EVT */
#if __SIZEOF_POINTER__ > 4
            vs = GUEST_GET(seqp->nextEvent.msg.osc.vs, ALVoiceState *);
#else
#line 247
            vs = seqp->nextEvent.msg.osc.vs;
#endif
#line 248
#if __SIZEOF_POINTER__ > 4
            oscState = GUEST_GET(seqp->nextEvent.msg.osc.oscState, void *);
#else
#line 248
            oscState = seqp->nextEvent.msg.osc.oscState;
#endif
#line 249
#if __SIZEOF_POINTER__ > 4
            delta = (*GUEST_GET(seqp->updateOsc, ALOscUpdate))(oscState, &oscValue);
#else
#line 249
            delta = (*seqp->updateOsc)(oscState, &oscValue);
#endif
#line 250
            tremeloSlot = &vs->tremelo;
            tremelo = (u32)oscValue;
            *tremeloSlot = tremelo;
#if __SIZEOF_POINTER__ > 4
            alSynSetVol(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice, __vsVol(vs, seqp),
#else
#line 253
            alSynSetVol(seqp->drvr, &vs->voice, __vsVol(vs, seqp),
#endif
#line 254
                          __vsDelta(vs, seqp->curTime));
            __builtin_memset(&evt, 0, sizeof(evt));
            evt.type = 22;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(evt.msg.osc.vs, vs);
#else
#line 257
            evt.msg.osc.vs = vs;
#endif
#line 258
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(evt.msg.osc.oscState, oscState);
#else
#line 258
            evt.msg.osc.oscState = oscState;
#endif
#line 259
            alEvtqPostEvent(&seqp->evtq, &evt, delta);
            break;
        case 23: /* AL_VIB_OSC_EVT */
#if __SIZEOF_POINTER__ > 4
            vs = GUEST_GET(seqp->nextEvent.msg.osc.vs, ALVoiceState *);
#else
#line 262
            vs = seqp->nextEvent.msg.osc.vs;
#endif
#line 263
#if __SIZEOF_POINTER__ > 4
            oscState = GUEST_GET(seqp->nextEvent.msg.osc.oscState, void *);
#else
#line 263
            oscState = seqp->nextEvent.msg.osc.oscState;
#endif
#line 264
            chan = seqp->nextEvent.msg.osc.chan;
#if __SIZEOF_POINTER__ > 4
            delta = (*GUEST_GET(seqp->updateOsc, ALOscUpdate))(oscState, &oscValue);
#else
#line 265
            delta = (*seqp->updateOsc)(oscState, &oscValue);
#endif
#line 266
            vs->vibrato = oscValue;
#if __SIZEOF_POINTER__ > 4
            alSynSetPitch(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice,
#else
#line 267
            alSynSetPitch(seqp->drvr, &vs->voice,
#endif
#line 268
#if __SIZEOF_POINTER__ > 4
                          vs->pitch * vs->vibrato * GUEST_GET(seqp->chanState, ALChanState *)[chan].pitchBend);
#else
#line 268
                          vs->pitch * vs->vibrato * seqp->chanState[chan].pitchBend);
#endif
#line 269
            __builtin_memset(&evt, 0, sizeof(evt));
            evt.type = 23;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(evt.msg.osc.vs, vs);
#else
#line 271
            evt.msg.osc.vs = vs;
#endif
#line 272
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(evt.msg.osc.oscState, oscState);
#else
#line 272
            evt.msg.osc.oscState = oscState;
#endif
#line 273
            evt.msg.osc.chan = chan;
            alEvtqPostEvent(&seqp->evtq, &evt, delta);
            break;
        case 2: /* AL_SEQP_MIDI_EVT */
            Seqplayer_HandleSequenceMidiEvent(seqp, &seqp->nextEvent);
            break;
        case 7: /* AL_SEQP_META_EVT */
            __handleMetaMsg(seqp, &seqp->nextEvent);
            break;
        case 15: /* AL_SEQP_PLAY_EVT */
            if (seqp->state != 1) {
                seqp->state = 1;
                __postNextSeqEvent(seqp);
            }
            break;
        case 16: /* AL_SEQP_STOP_EVT */
            if (seqp->state == 2) {
#if __SIZEOF_POINTER__ > 4
                for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *)) {
#else
#line 290
                for (vs = seqp->vAllocHead; vs != 0; vs = seqp->vAllocHead) {
#endif
#line 291
#if __SIZEOF_POINTER__ > 4
                    alSynStopVoice(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice);
#else
#line 291
                    alSynStopVoice(seqp->drvr, &vs->voice);
#endif
#line 292
#if __SIZEOF_POINTER__ > 4
                    alSynFreeVoice(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice);
#else
#line 292
                    alSynFreeVoice(seqp->drvr, &vs->voice);
#endif
#line 293
                    if (vs->flags)
                        __seqpStopOsc(seqp, vs);
                    Seqplayer_ReleaseSequenceVoice(seqp, &vs->voice);
                }
                seqp->curTime = 0;
                seqp->state = 0;
            }
            break;
        case 17: /* AL_SEQP_STOPPING_EVT */
            if (seqp->state == 1) {
                alEvtqFlushType(&seqp->evtq, 0);
                alEvtqFlushType(&seqp->evtq, 2);
#if __SIZEOF_POINTER__ > 4
                for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *)) {
#else
#line 305
                for (vs = seqp->vAllocHead; vs != 0; vs = vs->next) {
#endif
#line 306
#if __SIZEOF_POINTER__ > 4
                    if ((u8)__voiceNeedsNoteKill(seqp, GUEST_WORD(s32, &vs->voice), 50000))
#else
#line 306
                    if ((u8)__voiceNeedsNoteKill(seqp, GUEST_WORD(int, &vs->voice), 50000))
#endif
#line 307
                        __seqpReleaseVoice(seqp, &vs->voice, 50000);
                }
                seqp->state = 2;
                __builtin_memset(&evt, 0, sizeof(evt));
                evt.type = 16;
                alEvtqPostEvent(&seqp->evtq, &evt, 0x7fffffff);
            }
            break;
        case 10: /* AL_SEQP_VOL_EVT */
            seqp->vol = seqp->nextEvent.msg.spvol.vol;
#if __SIZEOF_POINTER__ > 4
            for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *)) {
#else
#line 317
            for (vs = seqp->vAllocHead; vs != 0; vs = vs->next) {
#endif
#line 318
#if __SIZEOF_POINTER__ > 4
                alSynSetVol(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice, __vsVol(vs, seqp),
#else
#line 318
                alSynSetVol(seqp->drvr, &vs->voice, __vsVol(vs, seqp),
#endif
#line 319
                              __vsDelta(vs, seqp->curTime));
            }
            break;
        case 11: /* AL_SEQP_LOOP_EVT */
            seqp->loopStart = seqp->nextEvent.msg.loop.start;
            seqp->loopEnd = seqp->nextEvent.msg.loop.end;
            seqp->loopCount = seqp->nextEvent.msg.loop.count;
            break;
        case 12: /* AL_SEQP_PRIORITY_EVT */
            chan = seqp->nextEvent.msg.sppriority.chan;
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(seqp->chanState, ALChanState *)[chan].priority = seqp->nextEvent.msg.sppriority.priority;
#else
#line 329
            seqp->chanState[chan].priority = seqp->nextEvent.msg.sppriority.priority;
#endif
#line 330
            break;
        case 13: /* AL_SEQP_SEQ_EVT */
            if (seqp->state == 1)
                __assert(g_sequencePlayerAssertText, g_audioSeqplayerText, 296);
            seqp->target = seqp->nextEvent.msg.spseq.seq;
            Seqplayer_SetTempoMicrosecondsPerTick(seqp, 500000.0f);
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(seqp->bank))
#else
#line 336
            if (seqp->bank)
#endif
#line 337
#if __SIZEOF_POINTER__ > 4
                __initFromBank(seqp, GUEST_GET(seqp->bank, void *));
#else
#line 337
                __initFromBank(seqp, seqp->bank);
#endif
#line 338
            break;
        case 14: /* AL_SEQP_BANK_EVT */
            if (seqp->state != 0)
                __assert(g_sequencePlayerAssertText, g_audioSeqplayerText, 305);
            seqp->bank = seqp->nextEvent.msg.spbank.bank;
#if __SIZEOF_POINTER__ > 4
            __initFromBank(seqp, GUEST_GET(seqp->bank, void *));
#else
#line 343
            __initFromBank(seqp, seqp->bank);
#endif
#line 344
            break;
        case 4: /* AL_SEQ_END_EVT */
        case 3: /* AL_TEMPO_EVT */
        case 1: /* AL_SEQ_MIDI_EVT */
            __assert(g_sequencePlayerAssertText, g_audioSeqplayerText, 315);
            break;
        }
        seqp->nextDelta = alEvtqNextEvent(&seqp->evtq, &seqp->nextEvent);
    } while (seqp->nextDelta == 0);
    seqp->curTime += seqp->nextDelta;
    return seqp->nextDelta;
}

/* seqplayer_3.c */
/* __handleMIDIMsg, drafted from ultralib src/audio/seqplayer.c: applies one MIDI channel message
   to the sequence player (note on with voice allocation, envelope and oscillator setup, note off,
   pressure, controllers, program change and pitch bend). Adapted from the matched csplayer twin:
   the status and data bytes are read through the event rather than the midi pointer, and the
   float to u8 tremolo conversion is written out against the cartridge's 2^31 constant with its
   store address taken first. */

 /* 127.0f, followed by 2^31 */

 /* 1.0f */

 /* "EX" */

 /* "audio/seqplayer.c" */

 /* __lookupSoundQuick */

 /* __mapVoice */

 /* __lookupVoice */

 /* alSynAllocVoice */
                                   /* alCents2Ratio */

 /* __vsPan */

 /* __vsVol */

 /* __vsDelta */

 /* alSynStartVoiceParams */

 /* alEvtqPostEvent */

 /* __seqpReleaseVoice */

 /* alSynSetVol */

 /* alSynSetPan */

 /* alSynSetFXMix */

 /* alSynSetPitch */

 /* __setInstChanState */

void Seqplayer_AdvanceSequenceEvent(ALSeqPlayer *seqp)
{
    ALEvent evt;

#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(seqp->target)== 0)
#else
#line 408
    if (seqp->target == 0)
#endif
#line 409
        return;

#if __SIZEOF_POINTER__ > 4
    alSeqNextEvent(GUEST_GET(seqp->target, ALSeq *), &evt);
#else
#line 411
    alSeqNextEvent(seqp->target, &evt);
#endif
#line 412

    switch (evt.type) {
    case 1:     /* AL_SEQ_MIDI_EVT */
        Seqplayer_HandleSequenceMidiEvent(seqp, &evt);
        postNextSeqEvent(seqp);
        break;

    case 3:     /* AL_TEMPO_EVT */
        __handleMetaMsg(seqp, &evt);
        postNextSeqEvent(seqp);
        break;

    case 4:     /* AL_SEQ_END_EVT */
        seqp->state = 2;
        __builtin_memset(&evt, 0, sizeof(evt));
        evt.type = 16;  /* AL_SEQP_STOP_EVT */
        alEvtqPostEvent(&seqp->evtq, &evt, 0x7fffffff);
        break;

    default:
        __assert(g_sequencePlayerAssertText, g_audioSeqplayerText, 412);
    }
}

 /* __assert */
void Seqplayer_HandleSequenceMidiEvent(ALSeqPlayer *seqp, ALEvent *event)
{
    ALVoice *voice;
    ALVoiceState *vs;
    s32 status;
    u8 chan;
    u8 key;
    u8 vel;
    u8 byte1;
    u8 byte2;
    ALMIDIEvent *midi = &event->msg.midi;
    s16 vol;
    ALEvent evt;
    ALMicroTime deltaTime;
    ALVoiceState *vstate;
    u8 pan;
    if (!(event->type == 1 || event->type == 2)) /* AL_SEQ_MIDI_EVT, AL_SEQP_MIDI_EVT */
        __assert(g_sequencePlayerAssertText, g_audioSeqplayerText, 436);
    status = event->msg.midi.status & 0xF0;
    chan = event->msg.midi.status & 0x0F;
    byte1 = key = event->msg.midi.byte1;
    byte2 = vel = event->msg.midi.byte2;
    switch (status) {
    case 0x90: /* AL_MIDI_NoteOn */
        if (vel != 0) {
            ALVoiceConfig config;
            ALSound *sound;
            s16 cents;
            f32 pitch, oscValue;
            u8 fxmix;
            void *oscState;
            ALInstrument *inst;
            s32 tremelo;
            u8 *tremeloSlot;
            if (seqp->state != 1)
                break;
            sound = __lookupSoundQuick(seqp, key, vel, chan);
            if (!sound)
                return;
#if __SIZEOF_POINTER__ > 4
            config.priority = GUEST_GET(seqp->chanState, ALChanState *)[chan].priority;
#else
#line 476
            config.priority = seqp->chanState[chan].priority;
#endif
#line 477
            config.fxBus = 0;
            config.unityPitch = 0;
            vstate = __mapVoice(seqp, key, vel, chan);
            if (!vstate)
                return;
            voice = &vstate->voice;
#if __SIZEOF_POINTER__ > 4
            alSynAllocVoice(GUEST_GET(seqp->drvr, ALSynth *), voice, &config);
#else
#line 483
            alSynAllocVoice(seqp->drvr, voice, &config);
#endif
#line 484
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(vstate->sound, sound);
#else
#line 484
            vstate->sound = sound;
#endif
#line 485
            vstate->envPhase = 0;
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(seqp->chanState, ALChanState *)[chan].sustain > 63)
#else
#line 486
            if (seqp->chanState[chan].sustain > 63)
#endif
#line 487
                vstate->phase = 2;
            else
                vstate->phase = 0;
#if __SIZEOF_POINTER__ > 4
            cents = (key - GUEST_GET(sound->keyMap, ALKeyMap *)->keyBase) * 100 + GUEST_GET(sound->keyMap, ALKeyMap *)->detune;
#else
#line 490
            cents = (key - sound->keyMap->keyBase) * 100 + sound->keyMap->detune;
#endif
#line 491
            vstate->pitch = alCents2Ratio(cents);
#if __SIZEOF_POINTER__ > 4
            vstate->envGain = GUEST_GET(sound->envelope, ALEnvelope *)->attackVolume;
#else
#line 492
            vstate->envGain = sound->envelope->attackVolume;
#endif
#line 493
#if __SIZEOF_POINTER__ > 4
            vstate->envEndTime = seqp->curTime + GUEST_GET(sound->envelope, ALEnvelope *)->attackTime;
#else
#line 493
            vstate->envEndTime = seqp->curTime + sound->envelope->attackTime;
#endif
#line 494
            vstate->flags = 0;
#if __SIZEOF_POINTER__ > 4
            inst = GUEST_GET(GUEST_GET(seqp->chanState, ALChanState *)[chan].instrument, ALInstrument *);
#else
#line 495
            inst = seqp->chanState[chan].instrument;
#endif
#line 496
            oscValue = g_sequenceInitialOscillatorValue;
            if (inst->tremType) {
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET_WORD(seqp->initOsc)) {
#else
#line 498
                if (seqp->initOsc) {
#endif
#line 499
#if __SIZEOF_POINTER__ > 4
                    deltaTime = (*GUEST_GET(seqp->initOsc, ALOscInit))(&oscState, &oscValue, inst->tremType,
#else
#line 499
                    deltaTime = (*seqp->initOsc)(&oscState, &oscValue, inst->tremType,
#endif
#line 500
                                                 inst->tremRate, inst->tremDepth, inst->tremDelay);
                    if (deltaTime) {
                        __builtin_memset(&evt, 0, sizeof(evt));
                        evt.type = 22; /* AL_TREM_OSC_EVT */
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(evt.msg.osc.vs, vstate);
#else
#line 504
                        evt.msg.osc.vs = vstate;
#endif
#line 505
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(evt.msg.osc.oscState, oscState);
#else
#line 505
                        evt.msg.osc.oscState = oscState;
#endif
#line 506
                        alEvtqPostEvent(&seqp->evtq, &evt, deltaTime);
                        vstate->flags |= 0x01;
                    }
                }
            }
            tremeloSlot = &vstate->tremelo;
#if RAGE_NATIVE_SETTINGS
            {
                extern u32 n64c_f32_to_u32(f32);
                tremelo = (s32)n64c_f32_to_u32(oscValue);
            }
#else
            if (!(oscValue >= (*(&g_sequenceInitialOscillatorValue + 1)))) {
                tremelo = (s32)oscValue;
            } else {
                tremelo = (s32)(oscValue - (*(&g_sequenceInitialOscillatorValue + 1)));
                tremelo |= 0x80000000;
            }
#endif
            *tremeloSlot = tremelo;
            oscValue = g_sequenceFallbackOscillatorValue;
            if (inst->vibType) {
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET_WORD(seqp->initOsc)) {
#else
#line 521
                if (seqp->initOsc) {
#endif
#line 522
#if __SIZEOF_POINTER__ > 4
                    deltaTime = (*GUEST_GET(seqp->initOsc, ALOscInit))(&oscState, &oscValue, inst->vibType,
#else
#line 522
                    deltaTime = (*seqp->initOsc)(&oscState, &oscValue, inst->vibType,
#endif
#line 523
                                                 inst->vibRate, inst->vibDepth, inst->vibDelay);
                    if (deltaTime) {
                        __builtin_memset(&evt, 0, sizeof(evt));
                        evt.type = 23; /* AL_VIB_OSC_EVT */
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(evt.msg.osc.vs, vstate);
#else
#line 527
                        evt.msg.osc.vs = vstate;
#endif
#line 528
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(evt.msg.osc.oscState, oscState);
#else
#line 528
                        evt.msg.osc.oscState = oscState;
#endif
#line 529
                        evt.msg.osc.chan = chan;
                        alEvtqPostEvent(&seqp->evtq, &evt, deltaTime);
                        vstate->flags |= 0x02;
                    }
                }
            }
            vstate->vibrato = oscValue;
#if __SIZEOF_POINTER__ > 4
            pitch = vstate->pitch * GUEST_GET(seqp->chanState, ALChanState *)[chan].pitchBend * vstate->vibrato;
#else
#line 536
            pitch = vstate->pitch * seqp->chanState[chan].pitchBend * vstate->vibrato;
#endif
#line 537
#if __SIZEOF_POINTER__ > 4
            fxmix = GUEST_GET(seqp->chanState, ALChanState *)[chan].fxmix;
#else
#line 537
            fxmix = seqp->chanState[chan].fxmix;
#endif
#line 538
            pan = __vsPan(vstate, seqp);
            vol = __vsVol(vstate, seqp);
#if __SIZEOF_POINTER__ > 4
            deltaTime = GUEST_GET(sound->envelope, ALEnvelope *)->attackTime;
#else
#line 540
            deltaTime = sound->envelope->attackTime;
#endif
#line 541
#if __SIZEOF_POINTER__ > 4
            alSynStartVoiceParams(GUEST_GET(seqp->drvr, ALSynth *), voice, GUEST_GET(sound->wavetable, ALWaveTable *), pitch, vol, pan, fxmix, deltaTime);
#else
#line 541
            alSynStartVoiceParams(seqp->drvr, voice, sound->wavetable, pitch, vol, pan, fxmix, deltaTime);
#endif
#line 542
            __builtin_memset(&evt, 0, sizeof(evt));
            evt.type = 6; /* AL_SEQP_ENV_EVT */
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(evt.msg.vol.voice, voice);
#else
#line 544
            evt.msg.vol.voice = voice;
#endif
#line 545
#if __SIZEOF_POINTER__ > 4
            evt.msg.vol.vol = GUEST_GET(sound->envelope, ALEnvelope *)->decayVolume;
#else
#line 545
            evt.msg.vol.vol = sound->envelope->decayVolume;
#endif
#line 546
#if __SIZEOF_POINTER__ > 4
            evt.msg.vol.delta = GUEST_GET(sound->envelope, ALEnvelope *)->decayTime;
#else
#line 546
            evt.msg.vol.delta = sound->envelope->decayTime;
#endif
#line 547
#if __SIZEOF_POINTER__ > 4
            deltaTime = GUEST_GET(sound->envelope, ALEnvelope *)->attackTime;
#else
#line 547
            deltaTime = sound->envelope->attackTime;
#endif
#line 548
            alEvtqPostEvent(&seqp->evtq, &evt, deltaTime);
            break;
        }
    case 0x80: /* AL_MIDI_NoteOff */
        vstate = __lookupVoice(seqp, key, chan);
        if (!vstate)
            return;
        if (vstate->phase == 2)
            vstate->phase = 4;
        else {
            vstate->phase = 3;
#if __SIZEOF_POINTER__ > 4
            __seqpReleaseVoice(seqp, &vstate->voice, GUEST_GET(GUEST_GET(vstate->sound, ALSound *)->envelope, ALEnvelope *)->releaseTime);
#else
#line 559
            __seqpReleaseVoice(seqp, &vstate->voice, vstate->sound->envelope->releaseTime);
#endif
#line 560
        }
        break;
    case 0xA0: /* AL_MIDI_PolyKeyPressure */
        vstate = __lookupVoice(seqp, key, chan);
        if (!vstate)
            return;
        vstate->velocity = byte2;
#if __SIZEOF_POINTER__ > 4
        alSynSetVol(GUEST_GET(seqp->drvr, ALSynth *), &vstate->voice, __vsVol(vstate, seqp),
#else
#line 567
        alSynSetVol(seqp->drvr, &vstate->voice, __vsVol(vstate, seqp),
#endif
#line 568
                      __vsDelta(vstate, seqp->curTime));
        break;
    case 0xD0: /* AL_MIDI_ChannelPressure */
#if __SIZEOF_POINTER__ > 4
        for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *)) {
#else
#line 571
        for (vs = seqp->vAllocHead; vs != 0; vs = vs->next) {
#endif
#line 572
            if (vs->channel == chan) {
                vs->velocity = byte1;
#if __SIZEOF_POINTER__ > 4
                alSynSetVol(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice, __vsVol(vs, seqp),
#else
#line 574
                alSynSetVol(seqp->drvr, &vs->voice, __vsVol(vs, seqp),
#endif
#line 575
                              __vsDelta(vs, seqp->curTime));
            }
        }
        break;
    case 0xB0: /* AL_MIDI_ControlChange */
        switch (byte1) {
        case 0x0A: /* AL_MIDI_PAN_CTRL */
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(seqp->chanState, ALChanState *)[chan].pan = byte2;
#else
#line 582
            seqp->chanState[chan].pan = byte2;
#endif
#line 583
#if __SIZEOF_POINTER__ > 4
            for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *)) {
#else
#line 583
            for (vs = seqp->vAllocHead; vs != 0; vs = vs->next) {
#endif
#line 584
                if (vs->channel == chan) {
                    pan = __vsPan(vs, seqp);
#if __SIZEOF_POINTER__ > 4
                    alSynSetPan(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice, pan);
#else
#line 586
                    alSynSetPan(seqp->drvr, &vs->voice, pan);
#endif
#line 587
                }
            }
            break;
        case 0x07: /* AL_MIDI_VOLUME_CTRL */
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(seqp->chanState, ALChanState *)[chan].vol = byte2;
#else
#line 591
            seqp->chanState[chan].vol = byte2;
#endif
#line 592
#if __SIZEOF_POINTER__ > 4
            for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *)) {
#else
#line 592
            for (vs = seqp->vAllocHead; vs != 0; vs = vs->next) {
#endif
#line 593
                if ((vs->channel == chan) && (vs->envPhase != 3)) {
                    vol = __vsVol(vs, seqp);
#if __SIZEOF_POINTER__ > 4
                    alSynSetVol(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice, vol, __vsDelta(vs, seqp->curTime));
#else
#line 595
                    alSynSetVol(seqp->drvr, &vs->voice, vol, __vsDelta(vs, seqp->curTime));
#endif
#line 596
                }
            }
            break;
        case 0x10: /* AL_MIDI_PRIORITY_CTRL */
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(seqp->chanState, ALChanState *)[chan].priority = byte2;
#else
#line 600
            seqp->chanState[chan].priority = byte2;
#endif
#line 601
            break;
        case 0x40: /* AL_MIDI_SUSTAIN_CTRL */
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(seqp->chanState, ALChanState *)[chan].sustain = byte2;
#else
#line 603
            seqp->chanState[chan].sustain = byte2;
#endif
#line 604
#if __SIZEOF_POINTER__ > 4
            for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *)) {
#else
#line 604
            for (vs = seqp->vAllocHead; vs != 0; vs = vs->next) {
#endif
#line 605
                if ((vs->channel == chan) && (vs->phase != 3)) {
                    if (byte2 > 63) {
                        if (vs->phase == 0)
                            vs->phase = 2;
                    } else {
                        if (vs->phase == 2)
                            vs->phase = 0;
                        else if (vs->phase == 4) {
                            vs->phase = 3;
#if __SIZEOF_POINTER__ > 4
                            __seqpReleaseVoice(seqp, &vs->voice, GUEST_GET(GUEST_GET(vs->sound, ALSound *)->envelope, ALEnvelope *)->releaseTime);
#else
#line 614
                            __seqpReleaseVoice(seqp, &vs->voice, vs->sound->envelope->releaseTime);
#endif
#line 615
                        }
                    }
                }
            }
            break;
        case 0x5B: /* AL_MIDI_FX1_CTRL */
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(seqp->chanState, ALChanState *)[chan].fxmix = byte2;
#else
#line 621
            seqp->chanState[chan].fxmix = byte2;
#endif
#line 622
#if __SIZEOF_POINTER__ > 4
            for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *)) {
#else
#line 622
            for (vs = seqp->vAllocHead; vs != 0; vs = vs->next) {
#endif
#line 623
                if (vs->channel == chan)
#if __SIZEOF_POINTER__ > 4
                    alSynSetFXMix(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice, byte2);
#else
#line 624
                    alSynSetFXMix(seqp->drvr, &vs->voice, byte2);
#endif
#line 625
            }
            break;
        case 0x14: /* AL_MIDI_FX_CTRL_0 */
        case 0x15: /* AL_MIDI_FX_CTRL_1 */
        case 0x16: /* AL_MIDI_FX_CTRL_2 */
        case 0x17: /* AL_MIDI_FX_CTRL_3 */
        case 0x18: /* AL_MIDI_FX_CTRL_4 */
        case 0x19: /* AL_MIDI_FX_CTRL_5 */
        case 0x1A: /* AL_MIDI_FX_CTRL_6 */
        case 0x1B: /* AL_MIDI_FX_CTRL_7 */
        case 0x5D: /* AL_MIDI_FX3_CTRL */
        default:
            break;
        }
        break;
    case 0xC0: /* AL_MIDI_ProgramChange */
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(seqp->bank)== 0)
#else
#line 641
        if (seqp->bank == 0)
#endif
#line 642
            __assert(g_sequencePlayerAssertText, g_audioSeqplayerText, 714);
#if __SIZEOF_POINTER__ > 4
        if (key < GUEST_GET(seqp->bank, ALBank *)->instCount) {
#else
#line 643
        if (key < seqp->bank->instCount) {
#endif
#line 644
#if __SIZEOF_POINTER__ > 4
            ALInstrument *inst = GUEST_GET(GUEST_GET(seqp->bank, ALBank *)->instArray[key], ALInstrument *);
#else
#line 644
            ALInstrument *inst = seqp->bank->instArray[key];
#endif
#line 645
            __setInstChanState(seqp, inst, chan);
        }
        break;
    case 0xE0: /* AL_MIDI_PitchBendChange */
        {
            s32 bendVal;
            f32 bendRatio;
            s32 cents;
            bendVal = ((byte2 << 7) + byte1) - 8192;
#if __SIZEOF_POINTER__ > 4
            cents = (GUEST_GET(seqp->chanState, ALChanState *)[chan].bendRange * bendVal) / 8192;
#else
#line 654
            cents = (seqp->chanState[chan].bendRange * bendVal) / 8192;
#endif
#line 655
            bendRatio = alCents2Ratio(cents);
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(seqp->chanState, ALChanState *)[chan].pitchBend = bendRatio;
#else
#line 656
            seqp->chanState[chan].pitchBend = bendRatio;
#endif
#line 657
#if __SIZEOF_POINTER__ > 4
            for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *))
#else
#line 657
            for (vs = seqp->vAllocHead; vs != 0; vs = vs->next)
#endif
#line 658
                if (vs->channel == chan)
#if __SIZEOF_POINTER__ > 4
                    alSynSetPitch(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice, vs->pitch * bendRatio * vs->vibrato);
#else
#line 659
                    alSynSetPitch(seqp->drvr, &vs->voice, vs->pitch * bendRatio * vs->vibrato);
#endif
#line 660
        }
        break;
    default:
        break;
    }
}

/* seqplayer.c */
ALVoiceState *__mapVoice(ALSeqPlayer *sequencePlayer, u8 noteKey, u8 noteVelocity, u8 midiChannel) {
    ALVoiceState *node;
    ALSeqPlayer88 *player = (ALSeqPlayer88 *)sequencePlayer;
    ALVoiceState *next;
    ALVoiceState *tail;

#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(player->vFreeList, ALVoiceState *);
#else
#line 674
    node = player->vFreeList;
#endif
#line 675
    if (node != 0) {
#if __SIZEOF_POINTER__ > 4
        next = GUEST_GET(node->next, ALVoiceState *);
#else
#line 676
        next = node->next;
#endif
#line 677
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(player->vFreeList, next);
#else
#line 677
        player->vFreeList = next;
#endif
#line 678
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(node->next, 0);
#else
#line 678
        node->next = 0;
#endif
#line 679
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(player->vAllocHead)== 0) {
#else
#line 679
        if (player->vAllocHead == 0) {
#endif
#line 680
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(player->vAllocHead, node);
#else
#line 680
            player->vAllocHead = node;
#endif
#line 681
        } else {
#if __SIZEOF_POINTER__ > 4
            tail = GUEST_GET(player->vAllocTail, ALVoiceState *);
#else
#line 682
            tail = player->vAllocTail;
#endif
#line 683
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(tail->next, node);
#else
#line 683
            tail->next = node;
#endif
#line 684
        }
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(player->vAllocTail, node);
#else
#line 685
        player->vAllocTail = node;
#endif
#line 686
        node->channel = midiChannel;
        node->key = noteKey;
        node->velocity = noteVelocity;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(node->voice.clientPrivate, node);
#else
#line 689
        node->voice.clientPrivate = node;
#endif
#line 690
    }
    return node;
}

void Seqplayer_ReleaseSequenceVoice(ALSeqPlayer *voicePool, void *voice) {
    ALVoiceState *node;
    ALVoiceState *prev;

    prev = 0;
#if __SIZEOF_POINTER__ > 4
    node = GUEST_GET(voicePool->vAllocHead, ALVoiceState *);
#else
#line 699
    node = voicePool->vAllocHead;
#endif
#line 700
    while (node != 0) {
        if ((void *)&node->voice == voice) {
            if (prev != 0) {
                prev->next = node->next;
            } else {
                voicePool->vAllocHead = node->next;
            }
#if __SIZEOF_POINTER__ > 4
            if (node == GUEST_GET(voicePool->vAllocTail, ALVoiceState *)) {
#else
#line 707
            if (node == voicePool->vAllocTail) {
#endif
#line 708
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(voicePool->vAllocTail, prev);
#else
#line 708
                voicePool->vAllocTail = prev;
#endif
#line 709
            }
            node->next = voicePool->vFreeList;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(voicePool->vFreeList, node);
#else
#line 711
            voicePool->vFreeList = node;
#endif
#line 712
            return;
        }
        prev = node;
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(node->next, ALVoiceState *);
#else
#line 715
        node = node->next;
#endif
#line 716
    }
}

/* voiceneedsnotekill.c */
s32 __voiceNeedsNoteKill(void *sequencePlayer, s32 targetVoice, s32 releaseDeadline) {
    s32 amount;
    s32 total;
    s32 result;
    char *next;
    char *cur;

    total = 0;
#if __SIZEOF_POINTER__ > 4
    cur = GUEST_GET(((ALSeqPlayer *)sequencePlayer)->evtq.allocList.next, char *);
#else
#line 728
    cur = ((ALSeqPlayer *)sequencePlayer)->evtq.allocList.next;
#endif
#line 729
    result = 1;
    if (cur != 0) {
        do {
            amount = ((ALEventListItem *)cur)->delta;
#if __SIZEOF_POINTER__ > 4
            next = GUEST_GET(((ALEventListItem *)cur)->node.next, char *);
#else
#line 733
            next = ((ALEventListItem *)cur)->node.next;
#endif
#line 734
            total += amount;
#if __SIZEOF_POINTER__ > 4
            if (((ALEventListItem *)cur)->evt.type == 5 && ((s32)GUEST_GET_WORD(((ALEvent *)&((ALEventListItem *)cur)->evt)->msg.note.voice)) == targetVoice) {
#else
#line 735
            if (((ALEventListItem *)cur)->evt.type == 5 && (s32)((ALEvent *)&((ALEventListItem *)cur)->evt)->msg.note.voice == targetVoice) {
#endif
#line 736
                if (releaseDeadline < total) {
                    if (next != 0) {
                        ((ALEventListItem *)next)->delta = ((ALEventListItem *)next)->delta + amount;
                    }
                    alUnlink(cur);
                    alLink(cur, &((ALSeqPlayer *)sequencePlayer)->evtq.freeList.next);
                    goto done;
                }
                result = 0;
                goto done;
            }
            cur = next;
        } while (cur != 0);
    }
done:
    return result;
}

/* __lookupVoice, drafted from ultralib src/audio/seqplayer.c: walk the sequence player's allocated
   voice list for the voice playing a key on a channel that is not being released. */

ALVoiceState *__lookupVoice(ALSeqPlayer *seqp, u8 key, u8 channel)
{
    ALVoiceState *vs;

#if __SIZEOF_POINTER__ > 4
    for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *)) {
#else
#line 761
    for (vs = seqp->vAllocHead; vs != 0; vs = vs->next) {
#endif
#line 762
        if ((vs->key == key) && (vs->channel == channel) &&
            (vs->phase != 3) && (vs->phase != 4))
            return vs;
    }
    return 0;
}

/* seqplayer.c */
/* seqplayer_4.c */

void *__lookupSoundQuick(void *seqPlayer, s32 noteKey, s32 noteVelocity, s32 channelNumber) {
    s32 high;
    s32 low;
    s32 middle;
    u8 x;
    u8 y;
    ALInstrument *table;
    ALSound *entry;
    u8 *bounds;

#if __SIZEOF_POINTER__ > 4
    table = GUEST_GET(GUEST_GET(((ALSeqPlayer *)seqPlayer)->chanState, ALChanState *)[channelNumber & 0xFF].instrument, ALInstrument *);
#else
#line 782
    table = ((ALSeqPlayer *)seqPlayer)->chanState[channelNumber & 0xFF].instrument;
#endif
#line 783
#if __SIZEOF_POINTER__ > 4
    high = table->soundCount;
#else
#line 783
    high = table->soundCount;
#endif
#line 784
    low = 1;
    if (table == 0) {
        __assert(g_sequencePlayerAssertText, g_audioSeqplayerText, 0x376);
    }

    if (high > 0) {
        x = noteKey;
        y = noteVelocity;
        do {
            middle = (low + high) / 2;
#if __SIZEOF_POINTER__ > 4
            entry = GUEST_GET(table->soundArray[middle - 1], ALSound *);
#else
#line 794
            entry = table->soundArray[middle - 1];
#endif
#line 795
#if __SIZEOF_POINTER__ > 4
            bounds = GUEST_GET(entry->keyMap, u8 *);
#else
#line 795
            bounds = (u8 *)entry->keyMap;
#endif
#line 796
            if (x >= bounds[2] && x <= bounds[3] &&
                y >= bounds[0] && y <= bounds[1]) {
                return entry;
            }
            if (x < bounds[2] ||
                (y < bounds[0] && x <= bounds[3])) {
                high = middle - 1;
            } else {
                low = middle + 1;
            }
        } while (low <= high);
    }
    return 0;
}

/* seqplayer_voice_channels.c */

/* __vsVol, drafted from ultralib src/audio/seqplayer.c: combine a voice's tremolo, velocity and
   envelope gain with its sound's sample volume, the player volume and the channel volume. */

s16 __vsVol(ALVoiceState *vs, ALSeqPlayer *seqp)
{
    u32 t1, t2;

    t1 = (vs->tremelo * vs->velocity * vs->envGain) >> 6;
#if __SIZEOF_POINTER__ > 4
    t2 = (GUEST_GET(vs->sound, ALSound *)->sampleVolume * seqp->vol *
#else
#line 821
    t2 = (vs->sound->sampleVolume * seqp->vol *
#endif
#line 822
#if __SIZEOF_POINTER__ > 4
          GUEST_GET(seqp->chanState, ALChanState *)[vs->channel].vol) >> 14;
#else
#line 822
          seqp->chanState[vs->channel].vol) >> 14;
#endif
#line 823

    t1 *= t2;
    t1 >>= 15;

    return (s16)t1;
}

/** Clamp (record - currentTime) at a lower bound of 0x3E8 for negative results. */
int __vsDelta(void *voiceObject, int currentTime) {
    ALVoiceState *voice = voiceObject;
    int v = voice->envEndTime - currentTime;
    if (v >= 0) {
        return v;
    }
    return 0x3E8;
}

s32 __vsPan(void *voiceObject, void *playerObject) {
    ALVoiceState *voice = voiceObject;
    ALSeqPlayer *player = playerObject;
    s32 pan;
    char center = 0x40;
#if __SIZEOF_POINTER__ > 4
    pan = GUEST_GET(player->chanState, ALChanState *)[voice->channel].pan + (GUEST_GET(voice->sound, ALSound *)->samplePan - center);
#else
#line 845
    pan = player->chanState[voice->channel].pan + (voice->sound->samplePan - center);
#endif
#line 846
    if (pan < 0) pan = 0;
    if (pan >= 0x80) pan = 0x7F;
    return pan & 0xFF;
}

void __initFromBank(void *seqPlayer, void *instrumentBank) {
    s32 i;
    ALBank *p;
    void *found;

    p = instrumentBank;
    i = 0;
    do {
#if __SIZEOF_POINTER__ > 4
        found = GUEST_GET(p->instArray[i], void *);
#else
#line 859
        found = p->instArray[i];
#endif
#line 860
        i++;
    } while (found == 0);
    i = 0;
    if (((ALSeqPlayer *)seqPlayer)->maxChannels != 0) {
        do {
            __resetPerfChanState(seqPlayer, i);
            __setInstChanState(seqPlayer, found, i);
            i += 1;
        } while (i < ((ALSeqPlayer *)seqPlayer)->maxChannels);
    }
#if __SIZEOF_POINTER__ > 4
    if (GUEST_GET_WORD(((ALBank *)instrumentBank)->percussion)!= 0) {
#else
#line 870
    if (((ALBank *)instrumentBank)->percussion != 0) {
#endif
#line 871
        __resetPerfChanState(seqPlayer, i);
#if __SIZEOF_POINTER__ > 4
        __setInstChanState(seqPlayer, GUEST_GET(((ALBank *)instrumentBank)->percussion, void *), 9);
#else
#line 872
        __setInstChanState(seqPlayer, ((ALBank *)instrumentBank)->percussion, 9);
#endif
#line 873
    }
}

void __initChanState(void *playerObject) {
    ALSeqPlayer *player = playerObject;
    s32 i;
    s32 off;
    s32 c40, c7f, c5, cc8;
    f32 val;

    i = 0;
    if (player->maxChannels != 0) {
        c40 = 0x40;
        c7f = 0x7F;
        c5 = 5;
        cc8 = 0xC8;
        val = g_sequenceChannelInitialOscillatorValue;
        do {
            off = i << 4;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET_WORD(GUEST_GET(player->chanState, ALChanState *)[i].instrument, 0);
#else
#line 892
            player->chanState[i].instrument = 0;
#endif
#line 893
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(player->chanState, ALChanState *)[i].fxId = 0;
#else
#line 893
            player->chanState[i].fxId = 0;
#endif
#line 894
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(player->chanState, ALChanState *)[i].fxmix = 0;
#else
#line 894
            player->chanState[i].fxmix = 0;
#endif
#line 895
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(player->chanState, ALChanState *)[i].pan = (u8) c40;
#else
#line 895
            player->chanState[i].pan = (u8) c40;
#endif
#line 896
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(player->chanState, ALChanState *)[i].vol = (u8) c7f;
#else
#line 896
            player->chanState[i].vol = (u8) c7f;
#endif
#line 897
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(player->chanState, ALChanState *)[i].priority = (u8) c5;
#else
#line 897
            player->chanState[i].priority = (u8) c5;
#endif
#line 898
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(player->chanState, ALChanState *)[i].sustain = 0;
#else
#line 898
            player->chanState[i].sustain = 0;
#endif
#line 899
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(player->chanState, ALChanState *)[i].bendRange = (u16) cc8;
#else
#line 899
            player->chanState[i].bendRange = (u16) cc8;
#endif
#line 900
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(player->chanState, ALChanState *)[i].pitchBend = val;
#else
#line 900
            player->chanState[i].pitchBend = val;
#endif
#line 901
            i += 1;
        } while (i < (s32) player->maxChannels);
    }
}

/* Initialize one channel of the sequence player's channel table. */
void __resetPerfChanState(void *playerObject, s32 index) {
    ALSeqPlayer *player = playerObject;

#if __SIZEOF_POINTER__ > 4
    GUEST_GET(player->chanState, ALChanState *)[index].fxId = 0;
#else
#line 910
    player->chanState[index].fxId = 0;
#endif
#line 911
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(player->chanState, ALChanState *)[index].fxmix = 0;
#else
#line 911
    player->chanState[index].fxmix = 0;
#endif
#line 912
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(player->chanState, ALChanState *)[index].pan = 0x40;
#else
#line 912
    player->chanState[index].pan = 0x40;
#endif
#line 913
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(player->chanState, ALChanState *)[index].vol = 0x7F;
#else
#line 913
    player->chanState[index].vol = 0x7F;
#endif
#line 914
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(player->chanState, ALChanState *)[index].priority = 5;
#else
#line 914
    player->chanState[index].priority = 5;
#endif
#line 915
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(player->chanState, ALChanState *)[index].sustain = 0;
#else
#line 915
    player->chanState[index].sustain = 0;
#endif
#line 916
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(player->chanState, ALChanState *)[index].bendRange = 0xC8;
#else
#line 916
    player->chanState[index].bendRange = 0xC8;
#endif
#line 917
#if __SIZEOF_POINTER__ > 4
    GUEST_GET(player->chanState, ALChanState *)[index].pitchBend = g_sequenceInitialPitchBend;
#else
#line 917
    player->chanState[index].pitchBend = g_sequenceInitialPitchBend;
#endif
#line 918
}

/* seqplayer.c */

/* Voice events serialize the voice pointer in the first four payload bytes. */
static inline ALVoice *event_voice(ALEvent *event) {
#if __SIZEOF_POINTER__ > 4
    return GUEST_GET(event->msg.note.voice, ALVoice *);
#else
#line 924
    return (ALVoice *)event->msg.note.voice;
#endif
#line 925
}

/** Store a new history slot (pointer + selected byte/word fields) into the ring buffer at seqPlayer+0x60. */
void __setInstChanState(void *seqPlayer, void *selectedInstrument, s32 channelNumber) {
    s32 stride = channelNumber * 0x10;

#if __SIZEOF_POINTER__ > 4
    GUEST_SET((GUEST_PTR((stride + ((s32)GUEST_GET_WORD(((ALSeqPlayer *)seqPlayer)->chanState))), ALChanState *))->instrument, selectedInstrument);
    (GUEST_PTR(((stride + ((s32)GUEST_GET_WORD(((ALSeqPlayer *)seqPlayer)->chanState)))), ALChanState *))->pan = ((ALInstrument *)selectedInstrument)->pan;
    (GUEST_PTR(((stride + ((s32)GUEST_GET_WORD(((ALSeqPlayer *)seqPlayer)->chanState)))), ALChanState *))->vol = ((ALInstrument *)selectedInstrument)->volume;
    (GUEST_PTR(((stride + ((s32)GUEST_GET_WORD(((ALSeqPlayer *)seqPlayer)->chanState)))), ALChanState *))->priority = ((ALInstrument *)selectedInstrument)->priority;
    (GUEST_PTR(((stride + ((s32)GUEST_GET_WORD(((ALSeqPlayer *)seqPlayer)->chanState)))), ALChanState *))->bendRange = (u16)((ALInstrument *)selectedInstrument)->bendRange;
#else
#line 931
    ((ALChanState *)(stride + (s32)((ALSeqPlayer *)seqPlayer)->chanState))->instrument = selectedInstrument;
    ((ALChanState *)((stride + (s32)((ALSeqPlayer *)seqPlayer)->chanState)))->pan = ((ALInstrument *)selectedInstrument)->pan;
    ((ALChanState *)((stride + (s32)((ALSeqPlayer *)seqPlayer)->chanState)))->vol = ((ALInstrument *)selectedInstrument)->volume;
    ((ALChanState *)((stride + (s32)((ALSeqPlayer *)seqPlayer)->chanState)))->priority = ((ALInstrument *)selectedInstrument)->priority;
    ((ALChanState *)((stride + (s32)((ALSeqPlayer *)seqPlayer)->chanState)))->bendRange = (u16)((ALInstrument *)selectedInstrument)->bendRange;
#endif
#line 936
}

void __seqpReleaseVoice(void *seqPlayer, void *releasedVoice, s32 releaseDuration) {
    ALEventListItem *cur;
    ALEventListItem *next;
    ALVoiceState *object;
    s32 type6;
    ALEvent entry;

#if __SIZEOF_POINTER__ > 4
    object = GUEST_GET(((ALVoice *)releasedVoice)->clientPrivate, ALVoiceState *);
#else
#line 945
    object = ((ALVoice *)releasedVoice)->clientPrivate;
#endif
#line 946
    if (object->envPhase == 0) {
#if __SIZEOF_POINTER__ > 4
        cur = GUEST_GET(((ALSeqPlayer *)seqPlayer)->evtq.allocList.next, ALEventListItem *);
#else
#line 947
        cur = (ALEventListItem *)((ALSeqPlayer *)seqPlayer)->evtq.allocList.next;
#endif
#line 948
        if (cur != 0) {
            type6 = 6;
            do {
#if __SIZEOF_POINTER__ > 4
                next = GUEST_GET(cur->node.next, ALEventListItem *);
#else
#line 951
                next = (ALEventListItem *)cur->node.next;
#endif
#line 952
                if (cur->evt.type == type6 &&
                    event_voice(&cur->evt) == releasedVoice) {
                    if (next != 0) {
                        next->delta = next->delta +
                                            cur->delta;
                    }
                    alUnlink(cur);
                    alLink(cur, &((ALSeqPlayer *)seqPlayer)->evtq);
                }
                cur = next;
            } while (cur != 0);
        }
    }
    object->velocity = 0;
    object->envPhase = 3;
    object->envGain = 0;
    object->envEndTime = ((ALSeqPlayer *)seqPlayer)->curTime + releaseDuration;
#if __SIZEOF_POINTER__ > 4
    alSynSetPriority(GUEST_GET(((ALSeqPlayer *)seqPlayer)->drvr, ALSynth *), releasedVoice, 0);
#else
#line 969
    alSynSetPriority(((ALSeqPlayer *)seqPlayer)->drvr, releasedVoice, 0);
#endif
#line 970
#if __SIZEOF_POINTER__ > 4
    alSynSetVol(GUEST_GET(((ALSeqPlayer *)seqPlayer)->drvr, ALSynth *), releasedVoice, 0, releaseDuration);
#else
#line 970
    alSynSetVol(((ALSeqPlayer *)seqPlayer)->drvr, releasedVoice, 0, releaseDuration);
#endif
#line 971
    __builtin_memset(&entry, 0, sizeof(entry));
    entry.type = 5;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(entry.msg.note.voice, releasedVoice);
#else
#line 973
    entry.msg.note.voice = releasedVoice;
#endif
#line 974
    alEvtqPostEvent(&((ALSeqPlayer *)seqPlayer)->evtq, &entry, releaseDuration);
}

void __seqpStopOsc(void *seqPlayer, void *voiceState) {
    ALEventListItem *cur;
    ALEventListItem *next;
    u16 type;
    s32 type16;

#if __SIZEOF_POINTER__ > 4
    cur = GUEST_GET(((ALSeqPlayer *)seqPlayer)->evtq.allocList.next, void *);
#else
#line 983
    cur = (void *)((ALSeqPlayer *)seqPlayer)->evtq.allocList.next;
#endif
#line 984
    if (cur != 0) {
        type16 = 0x16;
        do {
            type = cur->evt.type;
#if __SIZEOF_POINTER__ > 4
            next = GUEST_GET(cur->node.next, void *);
#else
#line 988
            next = (void *)cur->node.next;
#endif
#line 989
            if ((type == 0x16 || type == 0x17) &&
#if __SIZEOF_POINTER__ > 4
                GUEST_GET(((ALEvent *)&cur->evt)->msg.osc.vs, void *)== voiceState) {
#else
#line 990
                ((ALEvent *)&cur->evt)->msg.osc.vs == voiceState) {
#endif
#line 991
#if __SIZEOF_POINTER__ > 4
                GUEST_GET_CB(((ALSeqPlayer *)seqPlayer)->stopOsc, ALOscStop)(
                    GUEST_GET(((ALEvent *)&cur->evt)->msg.osc.oscState, void *));
#else
#line 991
                ((ALSeqPlayer *)seqPlayer)->stopOsc(
                    ((ALEvent *)&cur->evt)->msg.osc.oscState);
#endif
#line 993
                alUnlink(cur);
                if (next != 0) {
                    next->delta = next->delta +
                                        cur->delta;
                }
                alLink(cur, &((ALSeqPlayer *)seqPlayer)->evtq.freeList.next);
                if ((short)type == type16) {
                    ((ALVoiceState *)voiceState)->flags &= 0xFE;
                } else {
                    ((ALVoiceState *)voiceState)->flags &= 0xFD;
                }
                if (((ALVoiceState *)voiceState)->flags == 0) {
                    break;
                }
            }
            cur = next;
        } while (cur != 0);
    }
}

void __postNextSeqEvent(void *seqPlayer) {
    ALEvent referenceEvent;
    s32 deltaTicks;
    s32 remainingLoops;
    void *sequence;

#if __SIZEOF_POINTER__ > 4
    sequence = GUEST_GET(((SequencePlayerEventView *)(seqPlayer))->sequence, void *);
#else
#line 1019
    sequence = ((SequencePlayerEventView *)(seqPlayer))->sequence;
#endif
#line 1020
    if ((((SequencePlayerEventView *)(seqPlayer))->state == 1) && (sequence != 0) &&
        (__alSeqNextDelta(sequence, &deltaTicks) & 0xFF)) {
        if ((((SequencePlayerEventView *)(seqPlayer))->loopCount != 0) &&
            ((alSeqGetTicks(sequence) + deltaTicks) >=
#if __SIZEOF_POINTER__ > 4
             (GUEST_GET(((SequencePlayerEventView *) seqPlayer)->loopEnd, ALSeqMarker *))->curTicks)) {
#else
#line 1024
             ((ALSeqMarker *) ((SequencePlayerEventView *) seqPlayer)->loopEnd)->curTicks)) {
#endif
#line 1025
#if __SIZEOF_POINTER__ > 4
            alSeqSetLoc(sequence, GUEST_GET(((SequencePlayerEventView *)(seqPlayer))->loopStart, ALSeqMarker *));
#else
#line 1025
            alSeqSetLoc(sequence, ((SequencePlayerEventView *)(seqPlayer))->loopStart);
#endif
#line 1026
            remainingLoops = ((SequencePlayerEventView *)(seqPlayer))->loopCount;
            if (remainingLoops != -1) {
                ((SequencePlayerEventView *)(seqPlayer))->loopCount = remainingLoops - 1;
            }
        }
        __builtin_memset(&referenceEvent, 0, sizeof(referenceEvent));
        referenceEvent.type = 0;
        alEvtqPostEvent(&((SequencePlayerEventView *)(seqPlayer))->eventQueue, &referenceEvent,
                      deltaTicks * ((SequencePlayerEventView *)(seqPlayer))->microsecondsPerTick);
    }
}

void __handleMetaMsg(ALSeqPlayer *player, ALEvent *metaEvent) {
    u8 *p = (u8 *)metaEvent;
    int pad[4];

    (void)pad;
    if (p[8] == 0xFF && p[9] == 0x51) {
        Seqplayer_SetTempoMicrosecondsPerTick(player, (f32)((p[0xB] << 0x10) | (p[0xC] << 8) | p[0xD]));
    }
}

/* seqplayer.c */
void Seqplayer_SetTempoMicrosecondsPerTick(ALSeqPlayer *player, f32 tempo) {
    ALSeq *sequence;

#if __SIZEOF_POINTER__ > 4
    sequence = GUEST_GET(player->target, ALSeq *);
#else
#line 1052
    sequence = player->target;
#endif
#line 1053
    if (sequence != 0) {
        player->uspt = (s32)(tempo * sequence->qnpt);
        return;
    }
    player->uspt = 0x1E8;
}

/* seqplayer_data.c */
#if !(defined(VERSION_US_REV1))
const unsigned int g_seqplayer_HandleSequenceMidiEventConstantWords[5] = {
    0x42FE0000, 0x4F000000, 0x3F800000, 0x3F800000, 0x3F800000,
};
#endif

#if defined(VERSION_US_REV1)
const unsigned int k_SeqplayerEncodedWords[3] = {
    0x42FE0000, 0x4F000000, 0x3F800000,
};

/* ROM-grounded data: src/g___initChanStateConstantWords_Seqplayer.c */
const unsigned int g___initChanStateConstantWords[1] = {
    0x3F800000,
};

/* ROM-grounded data: src/g___resetPerfChanStateConstantWords_Seqplayer.c */
const unsigned int g___resetPerfChanStateConstantWords[1] = {
    0x3F800000,
};
#endif
