#include "LIBAUDIO/libaudio.h"

extern s16 __vsVol(ALVoiceState *, ALSeqPlayer *);

extern s32 __vsDelta(void *, s32);

extern void __seqpReleaseVoice(void *, void *, s32);

extern void __initFromBank(void *, void *);

extern void *__lookupSoundQuick(void *, s32, s32, s32);



extern ALVoiceState *__lookupVoice(ALSeqPlayer *, u8, u8);

extern s32 __vsPan(void *, void *);

extern void __setInstChanState(void *, void *, s32);

void __CSPHandleMIDIMsg(void *object, ALEvent *message);
void __CSPHandleMetaMsg(void *sequencePlayer, CompressedSequenceMetaEvent *metaEvent);
void __CSPHandleNextSeqEvent(void *rawPlayer);
void __CSPPostNextSeqEvent(void *sequencePlayer);
void __setUsptFromTempo(void *sequencePlayer, f32 microsecondsPerQuarter);
void __CSPRepostEvent(void *eventQueue, CompressedSequenceEventNode *repostedEvent);

/* csplayer.c */
void alCSPNew(ALCSPlayer *sequencePlayer, ALSeqpConfig *config) {
    ALSeqPlayer *obj = sequencePlayer;
    InitParams *params = config;
#if __SIZEOF_POINTER__ > 4
    s32 context = ((s32)GUEST_GET_WORD(params->context));
#else
#line 32
    s32 context = GUEST_WORD(int, params->context);
#endif
#line 33
#if __SIZEOF_POINTER__ > 4
    s32 global = GUEST_WORD(s32, GUEST_GET(g_audioGlobals, ALGlobals *));
#else
#line 33
    s32 global = (s32)g_audioGlobals;
#endif
#line 34
    s32 allocation;
    s32 i;

    obj->chanMask = 0xFF;
    obj->uspt = 0x1E8;
    obj->vol = 0x7FFF;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(obj->bank, 0);
#else
#line 40
    obj->bank = 0;
#endif
#line 41
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(obj->target, 0);
#else
#line 41
    obj->target = 0;
#endif
#line 42
    obj->nextDelta = 0;
    obj->state = 0;
    obj->frameTime = 0x3E80;
    obj->curTime = 0;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(obj->drvr, GUEST_PTR(global, ALSynth *));
#else
#line 46
    obj->drvr = GUEST_PTR(global, void *);
#endif
#line 47
    obj->initOsc = params->value10;
    obj->updateOsc = params->value14;
    obj->stopOsc = params->value18;
    obj->nextEvent.type = 9;
    obj->maxChannels = params->kind;
#if __SIZEOF_POINTER__ > 4
    GUEST_SET(obj->chanState, alHeapDBAlloc(0, 0, GUEST_PTR(context, void *), params->kind, 0x10));
    __initChanState(obj);

    allocation = GUEST_WORD(s32, alHeapDBAlloc(0, 0, GUEST_PTR(context, void *), params->count38, 0x38));
#else
#line 52
    obj->chanState = alHeapDBAlloc(0, 0, (void *)context, params->kind, 0x10);
    __initChanState(obj);

    allocation = GUEST_WORD(int, alHeapDBAlloc(0, 0, (void *)context, params->count38, 0x38));
#endif
#line 56
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(obj->vFreeList, 0);
#else
#line 56
    obj->vFreeList = 0;
#endif
#line 57
    i = 0;
    if (params->count38 > 0) {
        {
#if __SIZEOF_POINTER__ > 4
            ALVoiceState *records = GUEST_PTR(allocation, ALVoiceState *);
#else
#line 60
            ALVoiceState *records = (ALVoiceState *)allocation;
#endif
#line 61
            do {
                records->next = obj->vFreeList;
#if __SIZEOF_POINTER__ > 4
                GUEST_SET(obj->vFreeList, records);
#else
#line 63
                obj->vFreeList = records;
#endif
#line 64
                i++;
                records++;
            } while (i < params->count38);
        }
    }

#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(obj->vAllocHead, 0);
#else
#line 70
    obj->vAllocHead = 0;
#endif
#line 71
#if __SIZEOF_POINTER__ > 4
    GUEST_SET_WORD(obj->vAllocTail, 0);
#else
#line 71
    obj->vAllocTail = 0;
#endif
#line 72
#if __SIZEOF_POINTER__ > 4
    allocation = GUEST_WORD(s32, alHeapDBAlloc(0, 0, GUEST_PTR(context, void *), params->count1C, 0x1C));
    alEvtqNew(&obj->evtq, GUEST_PTR(allocation, void *), params->count1C);
#else
#line 72
    allocation = GUEST_WORD(int, alHeapDBAlloc(0, 0, (void *)context, params->count1C, 0x1C));
    alEvtqNew(&obj->evtq, (void *)allocation, params->count1C);
#endif
#line 74
    {
        ALPlayer *node = &obj->node;
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_WORD(node->next, 0);
#else
#line 76
        node->next = 0;
#endif
#line 77
#if __SIZEOF_POINTER__ > 4
        GUEST_SET_CB(node->handler, &__CSPVoiceHandler_Address);
#else
#line 77
        node->handler = &__CSPVoiceHandler_Address;
#endif
#line 78
#if __SIZEOF_POINTER__ > 4
        GUEST_SET(node->clientData, node);
#else
#line 78
        node->clientData = node;
#endif
#line 79
#if __SIZEOF_POINTER__ > 4
        alSynAddPlayer(GUEST_GET(g_audioGlobals, ALGlobals *), node);
#else
#line 79
        alSynAddPlayer(g_audioGlobals, node);
#endif
    }
}

#if defined(VERSION_US)
unsigned int k_csplayerFragment[1] = {
    0x6174615F,
};
#endif

#if defined(VERSION_EU_X)
unsigned int k_CsplayerZeroWords[1] = {
    0x00000000,
};
#endif

#if defined(VERSION_EU)
unsigned int k_csplayerFragment[1] = {
    0x4275C28F,
};
#endif

#if defined(VERSION_DE)
unsigned int k_csplayerFragment[1] = {
    0xAFB60030,
};
#endif

/* CSPLAYER.CPP */
extern const char g_audioCsplayerText[17];

/* csplayer.c */
/* Drain due compact-sequence events and advance to the next event time.
 * Event-kind10 reads the shared short carrier; kind12 uses its two byte
 * carriers for channel and priority. Existing message/voice views are reused. */
ALMicroTime __CSPVoiceHandler(ALSeqPlayer *node)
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
            __CSPHandleNextSeqEvent(seqp);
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
#line 160
            voice = seqp->nextEvent.msg.note.voice;
#endif
#line 161
#if __SIZEOF_POINTER__ > 4
            alSynStopVoice(GUEST_GET(seqp->drvr, ALSynth *), voice);
#else
#line 161
            alSynStopVoice(seqp->drvr, voice);
#endif
#line 162
#if __SIZEOF_POINTER__ > 4
            alSynFreeVoice(GUEST_GET(seqp->drvr, ALSynth *), voice);
#else
#line 162
            alSynFreeVoice(seqp->drvr, voice);
#endif
#line 163
#if __SIZEOF_POINTER__ > 4
            vs = GUEST_GET(voice->clientPrivate, ALVoiceState *);
#else
#line 163
            vs = (ALVoiceState *)voice->clientPrivate;
#endif
#line 164
            if (vs->flags)
                __seqpStopOsc(seqp, vs);
            Seqplayer_ReleaseSequenceVoice((ALSeqPlayer *)seqp, voice);
            break;
        case 6: /* AL_SEQP_ENV_EVT */
#if __SIZEOF_POINTER__ > 4
            voice = GUEST_GET(seqp->nextEvent.msg.vol.voice, ALVoice *);
#else
#line 169
            voice = seqp->nextEvent.msg.vol.voice;
#endif
#line 170
#if __SIZEOF_POINTER__ > 4
            vs = GUEST_GET(voice->clientPrivate, ALVoiceState *);
#else
#line 170
            vs = (ALVoiceState *)voice->clientPrivate;
#endif
#line 171
            if (vs->envPhase == 0)
                vs->envPhase = 1;
            delta = seqp->nextEvent.msg.vol.delta;
            vs->envEndTime = seqp->curTime + delta;
            vs->envGain = seqp->nextEvent.msg.vol.vol;
#if __SIZEOF_POINTER__ > 4
            alSynSetVol(GUEST_GET(seqp->drvr, ALSynth *), voice, __vsVol((ALVoiceState *)vs, (ALSeqPlayer *)seqp), delta);
#else
#line 176
            alSynSetVol(seqp->drvr, voice, __vsVol((ALVoiceState *)vs, (ALSeqPlayer *)seqp), delta);
#endif
#line 177
            break;
        case 22: /* AL_TREM_OSC_EVT */
#if __SIZEOF_POINTER__ > 4
            vs = GUEST_GET(seqp->nextEvent.msg.osc.vs, ALVoiceState *);
#else
#line 179
            vs = seqp->nextEvent.msg.osc.vs;
#endif
#line 180
#if __SIZEOF_POINTER__ > 4
            oscState = GUEST_GET(seqp->nextEvent.msg.osc.oscState, void *);
#else
#line 180
            oscState = seqp->nextEvent.msg.osc.oscState;
#endif
#line 181
#if __SIZEOF_POINTER__ > 4
            delta = (*GUEST_GET(seqp->updateOsc, ALOscUpdate))(oscState, &oscValue);
#else
#line 181
            delta = (*seqp->updateOsc)(oscState, &oscValue);
#endif
#line 182
            tremeloSlot = &vs->tremelo;
            tremelo = (u32)oscValue;
            *tremeloSlot = tremelo;
#if __SIZEOF_POINTER__ > 4
            alSynSetVol(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice, __vsVol((ALVoiceState *)vs, (ALSeqPlayer *)seqp),
#else
#line 185
            alSynSetVol(seqp->drvr, &vs->voice, __vsVol((ALVoiceState *)vs, (ALSeqPlayer *)seqp),
#endif
#line 186
                          __vsDelta(vs, seqp->curTime));
            __builtin_memset(&evt, 0, sizeof(evt));
            evt.type = 22;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(evt.msg.osc.vs, vs);
#else
#line 189
            evt.msg.osc.vs = vs;
#endif
#line 190
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(evt.msg.osc.oscState, oscState);
#else
#line 190
            evt.msg.osc.oscState = oscState;
#endif
#line 191
            alEvtqPostEvent(&seqp->evtq, (ALEvent *)&evt, delta);
            break;
        case 23: /* AL_VIB_OSC_EVT */
#if __SIZEOF_POINTER__ > 4
            vs = GUEST_GET(seqp->nextEvent.msg.osc.vs, ALVoiceState *);
#else
#line 194
            vs = seqp->nextEvent.msg.osc.vs;
#endif
#line 195
#if __SIZEOF_POINTER__ > 4
            oscState = GUEST_GET(seqp->nextEvent.msg.osc.oscState, void *);
#else
#line 195
            oscState = seqp->nextEvent.msg.osc.oscState;
#endif
#line 196
            chan = seqp->nextEvent.msg.osc.chan;
#if __SIZEOF_POINTER__ > 4
            delta = (*GUEST_GET(seqp->updateOsc, ALOscUpdate))(oscState, &oscValue);
#else
#line 197
            delta = (*seqp->updateOsc)(oscState, &oscValue);
#endif
#line 198
            vs->vibrato = oscValue;
#if __SIZEOF_POINTER__ > 4
            alSynSetPitch(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice,
#else
#line 199
            alSynSetPitch(seqp->drvr, &vs->voice,
#endif
#line 200
#if __SIZEOF_POINTER__ > 4
                          vs->pitch * vs->vibrato * GUEST_GET(seqp->chanState, ALChanState *)[chan].pitchBend);
#else
#line 200
                          vs->pitch * vs->vibrato * seqp->chanState[chan].pitchBend);
#endif
#line 201
            __builtin_memset(&evt, 0, sizeof(evt));
            evt.type = 23;
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(evt.msg.osc.vs, vs);
#else
#line 203
            evt.msg.osc.vs = vs;
#endif
#line 204
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(evt.msg.osc.oscState, oscState);
#else
#line 204
            evt.msg.osc.oscState = oscState;
#endif
#line 205
            evt.msg.osc.chan = chan;
            alEvtqPostEvent(&seqp->evtq, (ALEvent *)&evt, delta);
            break;
        case 2:  /* AL_SEQP_MIDI_EVT */
        case 21: /* AL_CSP_NOTEOFF_EVT */
            __CSPHandleMIDIMsg(seqp, (ALEvent *)&seqp->nextEvent);
            break;
        case 7: /* AL_SEQP_META_EVT */
            __CSPHandleMetaMsg(seqp, (CompressedSequenceMetaEvent *)&seqp->nextEvent);
            break;
        case 10: /* AL_SEQP_VOL_EVT */
            seqp->vol = seqp->nextEvent.msg.spvol.vol;
#if __SIZEOF_POINTER__ > 4
            for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *)) {
#else
#line 217
            for (vs = seqp->vAllocHead; vs != 0; vs = vs->next) {
#endif
#line 218
#if __SIZEOF_POINTER__ > 4
                alSynSetVol(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice, __vsVol((ALVoiceState *)vs, (ALSeqPlayer *)seqp),
#else
#line 218
                alSynSetVol(seqp->drvr, &vs->voice, __vsVol((ALVoiceState *)vs, (ALSeqPlayer *)seqp),
#endif
#line 219
                              __vsDelta(vs, seqp->curTime));
            }
            break;
        case 15: /* AL_SEQP_PLAY_EVT */
            if (seqp->state != 1) {
                seqp->state = 1;
                __CSPPostNextSeqEvent(seqp);
            }
            break;
        case 16: /* AL_SEQP_STOP_EVT */
            if (seqp->state == 2) {
#if __SIZEOF_POINTER__ > 4
                for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *)) {
#else
#line 230
                for (vs = seqp->vAllocHead; vs != 0; vs = seqp->vAllocHead) {
#endif
#line 231
#if __SIZEOF_POINTER__ > 4
                    alSynStopVoice(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice);
#else
#line 231
                    alSynStopVoice(seqp->drvr, &vs->voice);
#endif
#line 232
#if __SIZEOF_POINTER__ > 4
                    alSynFreeVoice(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice);
#else
#line 232
                    alSynFreeVoice(seqp->drvr, &vs->voice);
#endif
#line 233
                    if (vs->flags)
                        __seqpStopOsc(seqp, vs);
                    Seqplayer_ReleaseSequenceVoice((ALSeqPlayer *)seqp, &vs->voice);
                }
                seqp->state = 0;
            }
            break;
        case 17: /* AL_SEQP_STOPPING_EVT */
            if (seqp->state == 1) {
                alEvtqFlushType(&seqp->evtq, 0);
                alEvtqFlushType(&seqp->evtq, 21);
                alEvtqFlushType(&seqp->evtq, 2);
#if __SIZEOF_POINTER__ > 4
                for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *)) {
#else
#line 245
                for (vs = seqp->vAllocHead; vs != 0; vs = vs->next) {
#endif
#line 246
#if __SIZEOF_POINTER__ > 4
                    if ((u8)__voiceNeedsNoteKill(seqp, GUEST_WORD(s32, &vs->voice), 50000))
#else
#line 246
                    if ((u8)__voiceNeedsNoteKill(seqp, (s32)&vs->voice, 50000))
#endif
#line 247
                        __seqpReleaseVoice(seqp, &vs->voice, 50000);
                }
                seqp->state = 2;
                __builtin_memset(&evt, 0, sizeof(evt));
                evt.type = 16;
                alEvtqPostEvent(&seqp->evtq, (ALEvent *)&evt, 0x7fffffff);
            }
            break;
        case 12: /* AL_SEQP_PRIORITY_EVT */
            chan = seqp->nextEvent.msg.sppriority.chan;
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(seqp->chanState, ALChanState *)[chan].priority = seqp->nextEvent.msg.sppriority.priority;
#else
#line 257
            seqp->chanState[chan].priority = seqp->nextEvent.msg.sppriority.priority;
#endif
#line 258
            break;
        case 13: /* AL_SEQP_SEQ_EVT */
            if (seqp->state == 1)
                __assert(g_compressedSequencePlayerAssertText, g_audioCsplayerText, 295);
            seqp->target = seqp->nextEvent.msg.spseq.seq;
            __setUsptFromTempo(seqp, 500000.0f);
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET_WORD(seqp->bank))
#else
#line 264
            if (seqp->bank)
#endif
#line 265
#if __SIZEOF_POINTER__ > 4
                __initFromBank(seqp, GUEST_GET(seqp->bank, void *));
#else
#line 265
                __initFromBank(seqp, seqp->bank);
#endif
#line 266
            break;
        case 14: /* AL_SEQP_BANK_EVT */
            if (seqp->state != 0)
                __assert(g_compressedSequencePlayerAssertText, g_audioCsplayerText, 304);
            seqp->bank = seqp->nextEvent.msg.spbank.bank;
#if __SIZEOF_POINTER__ > 4
            __initFromBank(seqp, GUEST_GET(seqp->bank, void *));
#else
#line 271
            __initFromBank(seqp, seqp->bank);
#endif
#line 272
            break;
        case 4: /* AL_SEQ_END_EVT */
        case 3: /* AL_TEMPO_EVT */
        case 1: /* AL_SEQ_MIDI_EVT */
            __assert(g_compressedSequencePlayerAssertText, g_audioCsplayerText, 314);
            break;
        }
        seqp->nextDelta = alEvtqNextEvent(&seqp->evtq, (s16 *)&seqp->nextEvent);
    } while (seqp->nextDelta == 0);
    seqp->curTime += seqp->nextDelta;
    return seqp->nextDelta;
}

/** Dispatch the current object message and forward any resulting value. */
void __CSPHandleNextSeqEvent(void *rawPlayer) {
    ALSeqPlayer *sequencePlayer = rawPlayer;
    ALEvent message;
    ALEvent output;
    s32 value1;
    s32 value2;
    s32 value3;
    ALCSeq *sequence;
    s32 value;
#if __SIZEOF_POINTER__ > 4
    sequence = GUEST_GET(sequencePlayer->target, ALCSeq *);
#else
#line 295
    sequence = sequencePlayer->target;
#endif
#line 296
    if (sequence != 0) {
        alCSeqNextEvent(sequence, &message);
        {
        s32 sw_message_value = (s16)((u16)message.type - 1);
        if ((unsigned int)sw_message_value > 19) {
            goto sw_message_default;
        }
        switch (sw_message_value) {
        case 0: goto sw_message_0;
        case 1: goto sw_message_default;
        case 2: goto sw_message_2;
        case 3: goto sw_message_3;
        case 4: goto sw_message_default;
        case 5: goto sw_message_default;
        case 6: goto sw_message_default;
        case 7: goto sw_message_default;
        case 8: goto sw_message_default;
        case 9: goto sw_message_default;
        case 10: goto sw_message_default;
        case 11: goto sw_message_default;
        case 12: goto sw_message_default;
        case 13: goto sw_message_default;
        case 14: goto sw_message_default;
        case 15: goto sw_message_default;
        case 16: goto sw_message_default;
        case 17: goto sw_message_17;
        case 18: goto sw_message_17;
        case 19: goto sw_message_17;
        }
    }
    do {
        sw_message_0:
            __CSPHandleMIDIMsg(sequencePlayer, &message);
            if (sequencePlayer->state == 1) {
#if __SIZEOF_POINTER__ > 4
                sequence = GUEST_GET(sequencePlayer->target, ALCSeq *);
#else
#line 330
                sequence = sequencePlayer->target;
#endif
#line 331
                if (sequence != 0 && (__alCSeqNextDelta(sequence, &value1) & 0xFF)) {
                    __builtin_memset(&output, 0, sizeof(output));
                    output.type = 0;
                    value = value1;
                    goto send_value;
                }
            }
            break;
        sw_message_2:
            __CSPHandleMetaMsg(sequencePlayer, &message);
            if (sequencePlayer->state == 1) {
#if __SIZEOF_POINTER__ > 4
                sequence = GUEST_GET(sequencePlayer->target, ALCSeq *);
#else
#line 342
                sequence = sequencePlayer->target;
#endif
#line 343
                if (sequence != 0 && (__alCSeqNextDelta(sequence, &value2) & 0xFF)) {
                    __builtin_memset(&output, 0, sizeof(output));
                    output.type = 0;
                    value = value2;
                    goto send_value;
                }
            }
            break;
        sw_message_3:
            sequencePlayer->state = 2;
            __builtin_memset(&message, 0, sizeof(message));
            message.type = 0x10;
            alEvtqPostEvent(&sequencePlayer->evtq, &message, 0x7FFFFFFF);
            break;
        sw_message_17:
        sw_message_18:
        sw_message_19:
            if (sequencePlayer->state == 1) {
#if __SIZEOF_POINTER__ > 4
                sequence = GUEST_GET(sequencePlayer->target, ALCSeq *);
#else
#line 361
                sequence = sequencePlayer->target;
#endif
#line 362
                if (sequence != 0 && (__alCSeqNextDelta(sequence, &value3) & 0xFF)) {
                    __builtin_memset(&output, 0, sizeof(output));
                    output.type = 0;
                    value = value3;
send_value:
                    alEvtqPostEvent(&sequencePlayer->evtq, &output,
                                  value * sequencePlayer->uspt);
                }
            }
            break;
        sw_message_default:
            __assert(g_compressedSequencePlayerAssertText, g_audioCsplayerText, 0x190);
            break;

    } while (0);
    }
}

/* Apply one compact-sequence MIDI message. The existing event storage and
 * callee-specific voice/player views share their measured O32 prefixes. */
void __CSPHandleMIDIMsg(void *object, ALEvent *message)
{
    ALSeqPlayer *seqp = object;
    ALEvent *event = (ALEvent *)message;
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
            f32 pitch, oscValue, initialOscValue;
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
#line 424
            config.priority = seqp->chanState[chan].priority;
#endif
#line 425
            config.fxBus = 0;
            config.unityPitch = 0;
            vstate = __mapVoice(seqp, key, vel, chan);
            if (!vstate)
                return;
            voice = &vstate->voice;
#if __SIZEOF_POINTER__ > 4
            alSynAllocVoice(GUEST_GET(seqp->drvr, ALSynth *), (ALVoice *)voice, &config);
#else
#line 431
            alSynAllocVoice(seqp->drvr, (ALVoice *)voice, &config);
#endif
#line 432
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(vstate->sound, sound);
#else
#line 432
            vstate->sound = sound;
#endif
#line 433
            vstate->envPhase = 0;
#if __SIZEOF_POINTER__ > 4
            if (GUEST_GET(seqp->chanState, ALChanState *)[chan].sustain > 63)
#else
#line 434
            if (seqp->chanState[chan].sustain > 63)
#endif
#line 435
                vstate->phase = 2;
            else
                vstate->phase = 0;
#if __SIZEOF_POINTER__ > 4
            cents = (key - GUEST_GET(sound->keyMap, ALKeyMap *)->keyBase) * 100 + GUEST_GET(sound->keyMap, ALKeyMap *)->detune;
#else
#line 438
            cents = (key - sound->keyMap->keyBase) * 100 + sound->keyMap->detune;
#endif
#line 439
            vstate->pitch = alCents2Ratio(cents);
            initialOscValue = g_compressedSequenceInitialOscillatorValue;
#if __SIZEOF_POINTER__ > 4
            vstate->envGain = GUEST_GET(sound->envelope, ALEnvelope *)->attackVolume;
#else
#line 441
            vstate->envGain = sound->envelope->attackVolume;
#endif
#line 442
#if __SIZEOF_POINTER__ > 4
            vstate->envEndTime = seqp->curTime + GUEST_GET(sound->envelope, ALEnvelope *)->attackTime;
#else
#line 442
            vstate->envEndTime = seqp->curTime + sound->envelope->attackTime;
#endif
#line 443
            vstate->flags = 0;
#if __SIZEOF_POINTER__ > 4
            inst = GUEST_GET(GUEST_GET(seqp->chanState, ALChanState *)[chan].instrument, ALInstrument *);
#else
#line 444
            inst = seqp->chanState[chan].instrument;
#endif
#line 445
            oscValue = initialOscValue;
            if (inst->tremType) {
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET_WORD(seqp->initOsc)) {
#else
#line 447
                if (seqp->initOsc) {
#endif
#line 448
#if __SIZEOF_POINTER__ > 4
                    deltaTime = (*GUEST_GET(seqp->initOsc, ALOscInit))(&oscState, &oscValue, inst->tremType,
#else
#line 448
                    deltaTime = (*seqp->initOsc)(&oscState, &oscValue, inst->tremType,
#endif
#line 449
                                                 inst->tremRate, inst->tremDepth, inst->tremDelay);
                    if (deltaTime) {
                        __builtin_memset(&evt, 0, sizeof(evt));
                        evt.type = 22; /* AL_TREM_OSC_EVT */
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(evt.msg.osc.vs, vstate);
#else
#line 453
                        evt.msg.osc.vs = vstate;
#endif
#line 454
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(evt.msg.osc.oscState, oscState);
#else
#line 454
                        evt.msg.osc.oscState = oscState;
#endif
#line 455
                        alEvtqPostEvent(&seqp->evtq, (ALEvent *)&evt, deltaTime);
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
            if (!(oscValue >= g_compressedSequenceOscillatorMinimum)) {
                tremelo = (s32)oscValue;
            } else {
                tremelo = (s32)(oscValue - g_compressedSequenceOscillatorMinimum);
                tremelo |= 0x80000000;
            }
#endif
            initialOscValue = g_compressedSequenceFallbackOscillatorValue;
            *tremeloSlot = tremelo;
            oscValue = initialOscValue;
            if (inst->vibType) {
#if __SIZEOF_POINTER__ > 4
                if (GUEST_GET_WORD(seqp->initOsc)) {
#else
#line 471
                if (seqp->initOsc) {
#endif
#line 472
#if __SIZEOF_POINTER__ > 4
                    deltaTime = (*GUEST_GET(seqp->initOsc, ALOscInit))(&oscState, &oscValue, inst->vibType,
#else
#line 472
                    deltaTime = (*seqp->initOsc)(&oscState, &oscValue, inst->vibType,
#endif
#line 473
                                                 inst->vibRate, inst->vibDepth, inst->vibDelay);
                    if (deltaTime) {
                        __builtin_memset(&evt, 0, sizeof(evt));
                        evt.type = 23; /* AL_VIB_OSC_EVT */
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(evt.msg.osc.vs, vstate);
#else
#line 477
                        evt.msg.osc.vs = vstate;
#endif
#line 478
#if __SIZEOF_POINTER__ > 4
                        GUEST_SET(evt.msg.osc.oscState, oscState);
#else
#line 478
                        evt.msg.osc.oscState = oscState;
#endif
#line 479
                        evt.msg.osc.chan = chan;
                        alEvtqPostEvent(&seqp->evtq, (ALEvent *)&evt, deltaTime);
                        vstate->flags |= 0x02;
                    }
                }
            }
            vstate->vibrato = oscValue;
#if __SIZEOF_POINTER__ > 4
            pitch = vstate->pitch * GUEST_GET(seqp->chanState, ALChanState *)[chan].pitchBend * vstate->vibrato;
#else
#line 486
            pitch = vstate->pitch * seqp->chanState[chan].pitchBend * vstate->vibrato;
#endif
#line 487
#if __SIZEOF_POINTER__ > 4
            fxmix = GUEST_GET(seqp->chanState, ALChanState *)[chan].fxmix;
#else
#line 487
            fxmix = seqp->chanState[chan].fxmix;
#endif
#line 488
            pan = __vsPan(vstate, seqp);
            vol = __vsVol((ALVoiceState *)vstate, (ALSeqPlayer *)seqp);
#if __SIZEOF_POINTER__ > 4
            deltaTime = GUEST_GET(sound->envelope, ALEnvelope *)->attackTime;
#else
#line 490
            deltaTime = sound->envelope->attackTime;
#endif
#line 491
#if __SIZEOF_POINTER__ > 4
            alSynStartVoiceParams(GUEST_GET(seqp->drvr, ALSynth *), (ALVoice *)voice, GUEST_GET(sound->wavetable, ALWaveTable *), pitch, vol, pan, fxmix, deltaTime);
#else
#line 491
            alSynStartVoiceParams(seqp->drvr, (ALVoice *)voice, sound->wavetable, pitch, vol, pan, fxmix, deltaTime);
#endif
#line 492
            __builtin_memset(&evt, 0, sizeof(evt));
            evt.type = 6; /* AL_SEQP_ENV_EVT */
#if __SIZEOF_POINTER__ > 4
            GUEST_SET(evt.msg.vol.voice, voice);
#else
#line 494
            evt.msg.vol.voice = voice;
#endif
#line 495
#if __SIZEOF_POINTER__ > 4
            evt.msg.vol.vol = GUEST_GET(sound->envelope, ALEnvelope *)->decayVolume;
#else
#line 495
            evt.msg.vol.vol = sound->envelope->decayVolume;
#endif
#line 496
#if __SIZEOF_POINTER__ > 4
            evt.msg.vol.delta = GUEST_GET(sound->envelope, ALEnvelope *)->decayTime;
#else
#line 496
            evt.msg.vol.delta = sound->envelope->decayTime;
#endif
#line 497
            alEvtqPostEvent(&seqp->evtq, (ALEvent *)&evt, deltaTime);
            if (midi->duration) {
                __builtin_memset(&evt, 0, sizeof(evt));
                evt.type = 21; /* AL_CSP_NOTEOFF_EVT */
                evt.msg.midi.status = chan | 0x80;
                evt.msg.midi.byte1 = key;
                evt.msg.midi.byte2 = 0;
                deltaTime = seqp->uspt * midi->duration;
                alEvtqPostEvent(&seqp->evtq, (ALEvent *)&evt, deltaTime);
            }
            break;
        }
    case 0x80: /* AL_MIDI_NoteOff */
        vstate = (ALVoiceState *)__lookupVoice((ALSeqPlayer *)seqp, key, chan);
        if (!vstate)
            return;
        if (vstate->phase == 2)
            vstate->phase = 4;
        else {
            vstate->phase = 3;
#if __SIZEOF_POINTER__ > 4
            __seqpReleaseVoice(seqp, &vstate->voice, GUEST_GET(GUEST_GET(vstate->sound, ALSound *)->envelope, ALEnvelope *)->releaseTime);
#else
#line 517
            __seqpReleaseVoice(seqp, &vstate->voice, vstate->sound->envelope->releaseTime);
#endif
#line 518
        }
        break;
    case 0xA0: /* AL_MIDI_PolyKeyPressure */
        vstate = (ALVoiceState *)__lookupVoice((ALSeqPlayer *)seqp, key, chan);
        if (!vstate)
            return;
        vstate->velocity = byte2;
#if __SIZEOF_POINTER__ > 4
        alSynSetVol(GUEST_GET(seqp->drvr, ALSynth *), &vstate->voice, __vsVol((ALVoiceState *)vstate, (ALSeqPlayer *)seqp),
#else
#line 525
        alSynSetVol(seqp->drvr, &vstate->voice, __vsVol((ALVoiceState *)vstate, (ALSeqPlayer *)seqp),
#endif
#line 526
                      __vsDelta(vstate, seqp->curTime));
        break;
    case 0xD0: /* AL_MIDI_ChannelPressure */
#if __SIZEOF_POINTER__ > 4
        for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *)) {
#else
#line 529
        for (vs = seqp->vAllocHead; vs != 0; vs = vs->next) {
#endif
#line 530
            if (vs->channel == chan) {
                vs->velocity = byte1;
#if __SIZEOF_POINTER__ > 4
                alSynSetVol(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice, __vsVol((ALVoiceState *)vs, (ALSeqPlayer *)seqp),
#else
#line 532
                alSynSetVol(seqp->drvr, &vs->voice, __vsVol((ALVoiceState *)vs, (ALSeqPlayer *)seqp),
#endif
#line 533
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
#line 540
            seqp->chanState[chan].pan = byte2;
#endif
#line 541
#if __SIZEOF_POINTER__ > 4
            for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *)) {
#else
#line 541
            for (vs = seqp->vAllocHead; vs != 0; vs = vs->next) {
#endif
#line 542
                if (vs->channel == chan) {
                    pan = __vsPan(vs, seqp);
#if __SIZEOF_POINTER__ > 4
                    alSynSetPan(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice, pan);
#else
#line 544
                    alSynSetPan(seqp->drvr, &vs->voice, pan);
#endif
#line 545
                }
            }
            break;
        case 0x07: /* AL_MIDI_VOLUME_CTRL */
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(seqp->chanState, ALChanState *)[chan].vol = byte2;
#else
#line 549
            seqp->chanState[chan].vol = byte2;
#endif
#line 550
#if __SIZEOF_POINTER__ > 4
            for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *)) {
#else
#line 550
            for (vs = seqp->vAllocHead; vs != 0; vs = vs->next) {
#endif
#line 551
                if ((vs->channel == chan) && (vs->envPhase != 3)) {
                    vol = __vsVol((ALVoiceState *)vs, (ALSeqPlayer *)seqp);
#if __SIZEOF_POINTER__ > 4
                    alSynSetVol(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice, vol, __vsDelta(vs, seqp->curTime));
#else
#line 553
                    alSynSetVol(seqp->drvr, &vs->voice, vol, __vsDelta(vs, seqp->curTime));
#endif
#line 554
                }
            }
            break;
        case 0x10: /* AL_MIDI_PRIORITY_CTRL */
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(seqp->chanState, ALChanState *)[chan].priority = byte2;
#else
#line 558
            seqp->chanState[chan].priority = byte2;
#endif
#line 559
            break;
        case 0x40: /* AL_MIDI_SUSTAIN_CTRL */
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(seqp->chanState, ALChanState *)[chan].sustain = byte2;
#else
#line 561
            seqp->chanState[chan].sustain = byte2;
#endif
#line 562
#if __SIZEOF_POINTER__ > 4
            for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *)) {
#else
#line 562
            for (vs = seqp->vAllocHead; vs != 0; vs = vs->next) {
#endif
#line 563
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
#line 572
                            __seqpReleaseVoice(seqp, &vs->voice, vs->sound->envelope->releaseTime);
#endif
#line 573
                        }
                    }
                }
            }
            break;
        case 0x5B: /* AL_MIDI_FX1_CTRL */
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(seqp->chanState, ALChanState *)[chan].fxmix = byte2;
#else
#line 579
            seqp->chanState[chan].fxmix = byte2;
#endif
#line 580
#if __SIZEOF_POINTER__ > 4
            for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *)) {
#else
#line 580
            for (vs = seqp->vAllocHead; vs != 0; vs = vs->next) {
#endif
#line 581
                if (vs->channel == chan)
#if __SIZEOF_POINTER__ > 4
                    alSynSetFXMix(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice, byte2);
#else
#line 582
                    alSynSetFXMix(seqp->drvr, &vs->voice, byte2);
#endif
#line 583
            }
            break;
        default:
            break;
        }
        break;
    case 0xC0: /* AL_MIDI_ProgramChange */
#if __SIZEOF_POINTER__ > 4
        if (GUEST_GET_WORD(seqp->bank)== 0)
#else
#line 590
        if (seqp->bank == 0)
#endif
#line 591
            __assert(g_compressedSequencePlayerAssertText, g_audioCsplayerText, 711);
#if __SIZEOF_POINTER__ > 4
        if (key < GUEST_GET(seqp->bank, ALBank *)->instCount) {
#else
#line 592
        if (key < seqp->bank->instCount) {
#endif
#line 593
#if __SIZEOF_POINTER__ > 4
            ALInstrument *inst = GUEST_GET(GUEST_GET(seqp->bank, ALBank *)->instArray[key], ALInstrument *);
#else
#line 593
            ALInstrument *inst = seqp->bank->instArray[key];
#endif
#line 594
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
#line 604
            cents = (seqp->chanState[chan].bendRange * bendVal) / 8192;
#endif
#line 605
            bendRatio = alCents2Ratio(cents);
#if __SIZEOF_POINTER__ > 4
            GUEST_GET(seqp->chanState, ALChanState *)[chan].pitchBend = bendRatio;
#else
#line 606
            seqp->chanState[chan].pitchBend = bendRatio;
#endif
#line 607
#if __SIZEOF_POINTER__ > 4
            for (vs = GUEST_GET(seqp->vAllocHead, ALVoiceState *); vs != 0; vs = GUEST_GET(vs->next, ALVoiceState *))
#else
#line 607
            for (vs = seqp->vAllocHead; vs != 0; vs = vs->next)
#endif
#line 608
                if (vs->channel == chan)
#if __SIZEOF_POINTER__ > 4
                    alSynSetPitch(GUEST_GET(seqp->drvr, ALSynth *), &vs->voice, vs->pitch * bendRatio * vs->vibrato);
#else
#line 609
                    alSynSetPitch(seqp->drvr, &vs->voice, vs->pitch * bendRatio * vs->vibrato);
#endif
#line 610
        }
        break;
    default:
        break;
    }
}

void __CSPHandleMetaMsg(void *sequencePlayer, CompressedSequenceMetaEvent *metaEvent) {
    s32 padding[4];
    s32 total = 0;
    CompressedSequenceEventNode *head = 0;
    s32 scale;
    CompressedSequenceEventNode *node;
    CompressedSequenceEventNode *next;
    if (metaEvent->status == 0xFF) {
        if (metaEvent->metaType != 0x51) {
            return;
        }
        scale = ((CompressedSequenceTempoAndQueueView *)(sequencePlayer))->uspt;
        __setUsptFromTempo(sequencePlayer,
                      (f32)((metaEvent->tempoHigh << 16) | (metaEvent->tempoMid << 8) | metaEvent->tempoLow));
#if __SIZEOF_POINTER__ > 4
        node = GUEST_GET(((struct CompressedSequenceAllocatedEventsView *) ((char *) sequencePlayer))->link, CompressedSequenceEventNode *);
#else
#line 631
        node = ((struct CompressedSequenceAllocatedEventsView *) ((char *) sequencePlayer))->link;
#endif
#line 632
        while (node != 0) {
#if __SIZEOF_POINTER__ > 4
            next = GUEST_GET(((struct CompressedSequenceEventLink *) ((char *) node))->link, CompressedSequenceEventNode *);
#else
#line 633
            next = ((struct CompressedSequenceEventLink *) ((char *) node))->link;
#endif
#line 634
            total += node->value;
            if (node->type == 0x15) {
                s32 node_total;
                alUnlink((ListLink *)node);
                if (head != 0) {
                    alLink(node, head);
                } else {
                    head = node;
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET_WORD(node->prev, 0);
#else
#line 642
                    node->prev = 0;
#endif
#line 643
#if __SIZEOF_POINTER__ > 4
                    GUEST_SET_WORD(node->next, 0);
#else
#line 643
                    node->next = 0;
#endif
#line 644
                }
                node_total = total;
                if (next != 0) {
                    total -= node->value;
                    next->value += node->value;
                }
                node->value = node_total;
            }
            node = next;
        }
        node = head;
        while (node != 0) {
#if __SIZEOF_POINTER__ > 4
            next = GUEST_GET(node->prev, CompressedSequenceEventNode *);
#else
#line 656
            next = node->prev;
#endif
#line 657
            node->value = (node->value / scale) * ((CompressedSequenceTempoAndQueueView *)(sequencePlayer))->uspt;
            __CSPRepostEvent(&((CompressedSequenceTempoAndQueueView *)(sequencePlayer))->evtq, node);
            node = next;
        }
    }
}

void __CSPPostNextSeqEvent(void *sequencePlayer) {
    ALSeqPlayer *player = sequencePlayer;
    ALEvent event;
    s32 result;
    ALCSeq *sequence;

    if (player->state == 1) {
#if __SIZEOF_POINTER__ > 4
        sequence = GUEST_GET(player->target, ALCSeq *);
#else
#line 671
        sequence = player->target;
#endif
#line 672
        if (sequence != 0 && (__alCSeqNextDelta(sequence, &result) & 0xFF)) {
            __builtin_memset(&event, 0, sizeof(event));
            event.type = 0;
            alEvtqPostEvent(&player->evtq, &event, result * player->uspt);
        }
    }
}

void __CSPRepostEvent(void *eventQueue, CompressedSequenceEventNode *repostedEvent) {
    CompressedSequenceEventQueueHead *object = eventQueue;
    s32 saved;
    CompressedSequenceEventNode **link;
    CompressedSequenceEventNode *node;
    s32 value;
    s32 node_value;

    saved = osSetIntMask(1);
    link = &object->allocatedEvents;
    if (link != 0) {
loop:
        node = *link;
        if (node == 0) {
            goto insert;
        }
        value = repostedEvent->value;
        node_value = node->value;
        if (value < node_value) {
            node->value = node_value - value;
insert:
            alLink(repostedEvent, link);
            goto done;
        }
        repostedEvent->value = value - node_value;
        link = (CompressedSequenceEventNode **)*link;
        if (link != 0) {
            goto loop;
        }
    }
done:
    osSetIntMask(saved);
}

void __setUsptFromTempo(void *sequencePlayer, f32 microsecondsPerQuarter) {
    ALSeqPlayer *player = sequencePlayer;
    ALCSeq *targetValue;

#if __SIZEOF_POINTER__ > 4
    targetValue = GUEST_GET(player->target, ALCSeq *);
#else
#line 718
    targetValue = player->target;
#endif
#line 719
    if (targetValue != 0) {
        player->uspt = (s32)(microsecondsPerQuarter * targetValue->qnpt);
        return;
    }
    player->uspt = 0x1E8;
}

#if !(defined(VERSION_US_REV1))
const unsigned int k_CsplayerEncodedWords[3] = {
    0x42FE0000, 0x4F000000, 0x3F800000,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/g___CSPHandleMIDIMsgConstantWords_Csplayer.c */
const unsigned int g___CSPHandleMIDIMsgConstantWords[3] = {
    0x42FE0000, 0x4F000000, 0x3F800000,
};
#endif
