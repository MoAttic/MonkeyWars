#include "PORT/STORAGE_VIEW.H"
#include "PORT/GUEST_LAYOUT.H"
#line 1
/* The decomp audio library's declarations (PROVENANCE.md "Audio library"), imported once from
 * the decomp headers at a80567951d0260e66b662293814362c77a1c4f4f for us-rev1: only what the library units name. */
#ifndef LIBAUDIO_LIBAUDIO_H
#define LIBAUDIO_LIBAUDIO_H
typedef unsigned char u8;
typedef unsigned short u16;
typedef unsigned int u32;
typedef signed char s8;
typedef short s16;
typedef int s32;
typedef long long s64;
typedef float f32;
typedef double f64;
typedef u32 OSIntMask;
extern OSIntMask osSetIntMask(OSIntMask);
extern u32 osVirtualToPhysical(void*);
#define _SHIFTL(v,s,w) ((unsigned int) (((unsigned int)(v) & ((0x01 << (w)) - 1)) << (s)))
#define A_ADPCM 1
#define A_CLEARBUFF 2
#define A_ENVMIXER 3
#define A_LOADBUFF 4
#define A_RESAMPLE 5
#define A_SAVEBUFF 6
#define A_SEGMENT 7
#define A_SETBUFF 8
#define A_SETVOL 9
#define A_DMEMMOVE 10
#define A_LOADADPCM 11
#define A_MIXER 12
#define A_INTERLEAVE 13
#define A_SETLOOP 15
typedef struct{ unsigned int cmd:8; unsigned int flags:8; unsigned int gain:16; unsigned int addr; } Aadpcm;
typedef struct{ unsigned int cmd:8; unsigned int flags:8; unsigned int gain:16; unsigned int addr; } Apolef;
typedef struct{ unsigned int cmd:8; unsigned int flags:8; unsigned int pad1:16; unsigned int addr; } Aenvelope;
typedef struct{ unsigned int cmd:8; unsigned int pad1:8; unsigned int dmem:16; unsigned int pad2:16; unsigned int count:16; } Aclearbuff;
typedef struct{ unsigned int cmd:8; unsigned int pad1:8; unsigned int pad2:16; unsigned int inL:16; unsigned int inR:16; } Ainterleave;
typedef struct{ unsigned int cmd:8; unsigned int pad1:24; unsigned int addr; } Aloadbuff;
typedef struct{ unsigned int cmd:8; unsigned int flags:8; unsigned int pad1:16; unsigned int addr; } Aenvmixer;
typedef struct{ unsigned int cmd:8; unsigned int flags:8; unsigned int gain:16; unsigned int dmemi:16; unsigned int dmemo:16; } Amixer;
typedef struct{ unsigned int cmd:8; unsigned int flags:8; unsigned int pitch:16; unsigned int addr; } Aresample;
typedef struct{ unsigned int cmd:8; unsigned int flags:8; unsigned int pad1:16; unsigned int addr; } Areverb;
typedef struct{ unsigned int cmd:8; unsigned int pad1:24; unsigned int addr; } Asavebuff;
typedef struct{ unsigned int cmd:8; unsigned int pad1:24; unsigned int pad2:2; unsigned int number:4; unsigned int base:24; } Asegment;
typedef struct{ unsigned int cmd:8; unsigned int flags:8; unsigned int dmemin:16; unsigned int dmemout:16; unsigned int count:16; } Asetbuff;
typedef struct{ unsigned int cmd:8; unsigned int flags:8; unsigned int vol:16; unsigned int voltgt:16; unsigned int volrate:16; } Asetvol;
typedef struct{ unsigned int cmd:8; unsigned int pad1:8; unsigned int dmemin:16; unsigned int dmemout:16; unsigned int count:16; } Admemmove;
typedef struct{ unsigned int cmd:8; unsigned int pad1:8; unsigned int count:16; unsigned int addr; } Aloadadpcm;
typedef struct{ unsigned int cmd:8; unsigned int pad1:8; unsigned int pad2:16; unsigned int addr; } Asetloop;
typedef struct{ unsigned int w0; unsigned int w1; } Awords;
typedef union{ Awords words; Aadpcm adpcm; Apolef polef; Aclearbuff clearbuff; Aenvelope envelope; Ainterleave interleave; Aloadbuff loadbuff; Aenvmixer envmixer; Aresample resample; Areverb reverb; Asavebuff savebuff; Asegment segment; Asetbuff setbuff; Asetvol setvol; Admemmove dmemmove; Aloadadpcm loadadpcm; Amixer mixer; Asetloop setloop; long long int force_union_align; } Acmd;
typedef short ADPCM_STATE[16];
#define aADPCMdec(pkt,f,s) { Acmd *_a = (Acmd *)pkt; _a->words.w0 = _SHIFTL(A_ADPCM, 24, 8) | _SHIFTL(f, 16, 8); _a->words.w1 = (unsigned int)(s); }
#define aClearBuffer(pkt,d,c) { Acmd *_a = (Acmd *)pkt; _a->words.w0 = _SHIFTL(A_CLEARBUFF, 24, 8) | _SHIFTL(d, 0, 24); _a->words.w1 = (unsigned int)(c); }
#define aEnvMixer(pkt,f,s) { Acmd *_a = (Acmd *)pkt; _a->words.w0 = _SHIFTL(A_ENVMIXER, 24, 8) | _SHIFTL(f, 16, 8); _a->words.w1 = (unsigned int)(s); }
#define aInterleave(pkt,l,r) { Acmd *_a = (Acmd *)pkt; _a->words.w0 = _SHIFTL(A_INTERLEAVE, 24, 8); _a->words.w1 = _SHIFTL(l, 16, 16) | _SHIFTL(r, 0, 16); }
#define aLoadBuffer(pkt,s) { Acmd *_a = (Acmd *)pkt; _a->words.w0 = _SHIFTL(A_LOADBUFF, 24, 8); _a->words.w1 = (unsigned int)(s); }
#define aMix(pkt,f,g,i,o) { Acmd *_a = (Acmd *)pkt; _a->words.w0 = (_SHIFTL(A_MIXER, 24, 8) | _SHIFTL(f, 16, 8) | _SHIFTL(g, 0, 16)); _a->words.w1 = _SHIFTL(i,16, 16) | _SHIFTL(o, 0, 16); }
#define aResample(pkt,f,p,s) { Acmd *_a = (Acmd *)pkt; _a->words.w0 = (_SHIFTL(A_RESAMPLE, 24, 8) | _SHIFTL(f, 16, 8) | _SHIFTL(p, 0, 16)); _a->words.w1 = (unsigned int)(s); }
#define aSaveBuffer(pkt,s) { Acmd *_a = (Acmd *)pkt; _a->words.w0 = _SHIFTL(A_SAVEBUFF, 24, 8); _a->words.w1 = (unsigned int)(s); }
#define aSegment(pkt,s,b) { Acmd *_a = (Acmd *)pkt; _a->words.w0 = _SHIFTL(A_SEGMENT, 24, 8); _a->words.w1 = _SHIFTL(s, 24, 8) | _SHIFTL(b, 0, 24); }
#define aSetBuffer(pkt,f,i,o,c) { Acmd *_a = (Acmd *)pkt; _a->words.w0 = (_SHIFTL(A_SETBUFF, 24, 8) | _SHIFTL(f, 16, 8) | _SHIFTL(i, 0, 16)); _a->words.w1 = _SHIFTL(o, 16, 16) | _SHIFTL(c, 0, 16); }
#define aSetVolume(pkt,f,v,t,r) { Acmd *_a = (Acmd *)pkt; _a->words.w0 = (_SHIFTL(A_SETVOL, 24, 8) | _SHIFTL(f, 16, 16) | _SHIFTL(v, 0, 16)); _a->words.w1 = _SHIFTL(t, 16, 16) | _SHIFTL(r, 0, 16); }
#define aSetLoop(pkt,a) { Acmd *_a = (Acmd *)pkt; _a->words.w0 = _SHIFTL(A_SETLOOP, 24, 8); _a->words.w1 = (unsigned int)(a); }
#define aDMEMMove(pkt,i,o,c) { Acmd *_a = (Acmd *)pkt; _a->words.w0 = _SHIFTL(A_DMEMMOVE, 24, 8) | _SHIFTL(i, 0, 24); _a->words.w1 = _SHIFTL(o, 16, 16) | _SHIFTL(c, 0, 16); }
#define aLoadADPCM(pkt,c,d) { Acmd *_a = (Acmd *)pkt; _a->words.w0 = _SHIFTL(A_LOADADPCM, 24, 8) | _SHIFTL(c, 0, 24); _a->words.w1 = (unsigned int) d; }
typedef s32 ALMicroTime;
typedef u8 ALPan;
#if __SIZEOF_POINTER__ > 4
typedef struct ALLink_s{ N64cGuestPtr next; N64cGuestPtr prev; } ALLink;
#else
#line 69
typedef struct ALLink_s{ struct ALLink_s*next; struct ALLink_s*prev; } ALLink;
#endif
#line 70
void alUnlink(ALLink*element);
void alLink(ALLink*element, ALLink*after);
typedef s32(*ALDMAproc)(s32 addr, s32 len, void*state);
typedef ALDMAproc(*ALDMANew)(void*state);
void alCopy(void*src, void*dest, s32 len);
#if __SIZEOF_POINTER__ > 4
typedef struct{ N64cGuestPtr base; N64cGuestPtr cur; s32 len; s32 count; } ALHeap;
#else
#line 75
typedef struct{ u8*base; u8*cur; s32 len; s32 count; } ALHeap;
#endif
#line 76
void alHeapInit(ALHeap*hp, u8*base, s32 len);
void*alHeapDBAlloc(u8*file, s32 line, ALHeap*hp, s32 num, s32 size);
typedef u8 ALFxId;
typedef void*ALFxRef;
typedef struct{ s32 order; s32 npredictors; s16 book[1]; } ALADPCMBook;
typedef struct{ u32 start; u32 end; u32 count; ADPCM_STATE state; } ALADPCMloop;
typedef struct{ u32 start; u32 end; u32 count; } ALRawLoop;
typedef struct{ ALMicroTime attackTime; ALMicroTime decayTime; ALMicroTime releaseTime; u8 attackVolume; u8 decayVolume; } ALEnvelope;
typedef struct{ u8 velocityMin; u8 velocityMax; u8 keyMin; u8 keyMax; u8 keyBase; s8 detune; } ALKeyMap;
#if __SIZEOF_POINTER__ > 4
typedef struct{ N64cGuestPtr loop; N64cGuestPtr book; } ALADPCMWaveInfo;
#else
#line 85
typedef struct{ ALADPCMloop*loop; ALADPCMBook*book; } ALADPCMWaveInfo;
#endif
#line 86
#if __SIZEOF_POINTER__ > 4
typedef struct{ N64cGuestPtr loop; } ALRAWWaveInfo;
#else
#line 86
typedef struct{ ALRawLoop*loop; } ALRAWWaveInfo;
#endif
#line 87
#if __SIZEOF_POINTER__ > 4
typedef struct ALWaveTable_s{ N64cGuestPtr base; s32 len; u8 type; u8 flags; union{ ALADPCMWaveInfo adpcmWave; ALRAWWaveInfo rawWave; } waveInfo; } ALWaveTable;
#else
#line 87
typedef struct ALWaveTable_s{ u8*base; s32 len; u8 type; u8 flags; union{ ALADPCMWaveInfo adpcmWave; ALRAWWaveInfo rawWave; } waveInfo; } ALWaveTable;
#endif
#line 88
#if __SIZEOF_POINTER__ > 4
typedef struct ALSound_s{ N64cGuestPtr envelope; N64cGuestPtr keyMap; N64cGuestPtr wavetable; ALPan samplePan; u8 sampleVolume; u8 flags; } ALSound;
#else
#line 88
typedef struct ALSound_s{ ALEnvelope*envelope; ALKeyMap*keyMap; ALWaveTable*wavetable; ALPan samplePan; u8 sampleVolume; u8 flags; } ALSound;
#endif
#line 89
#if __SIZEOF_POINTER__ > 4
typedef struct{ u8 volume; ALPan pan; u8 priority; u8 flags; u8 tremType; u8 tremRate; u8 tremDepth; u8 tremDelay; u8 vibType; u8 vibRate; u8 vibDepth; u8 vibDelay; s16 bendRange; s16 soundCount; N64cGuestPtr soundArray[1]; } ALInstrument;
#else
#line 89
typedef struct{ u8 volume; ALPan pan; u8 priority; u8 flags; u8 tremType; u8 tremRate; u8 tremDepth; u8 tremDelay; u8 vibType; u8 vibRate; u8 vibDepth; u8 vibDelay; s16 bendRange; s16 soundCount; ALSound*soundArray[1]; } ALInstrument;
#endif
#line 90
#if __SIZEOF_POINTER__ > 4
typedef struct ALBank_s{ s16 instCount; u8 flags; u8 pad; s32 sampleRate; N64cGuestPtr percussion; N64cGuestPtr instArray[1]; } ALBank;
#else
#line 90
typedef struct ALBank_s{ s16 instCount; u8 flags; u8 pad; s32 sampleRate; ALInstrument*percussion; ALInstrument*instArray[1]; } ALBank;
#endif
#line 91
typedef ALMicroTime(*ALVoiceHandler)(void*);
#if __SIZEOF_POINTER__ > 4
typedef struct{ s32 maxVVoices; s32 maxPVoices; s32 maxUpdates; s32 maxFXbusses; N64cGuestPtr dmaproc; N64cGuestPtr heap; s32 outputRate; ALFxId fxType; N64cGuestPtr params; } ALSynConfig;
#else
#line 92
typedef struct{ s32 maxVVoices; s32 maxPVoices; s32 maxUpdates; s32 maxFXbusses; void*dmaproc; ALHeap*heap; s32 outputRate; ALFxId fxType; s32*params; } ALSynConfig;
#endif
#line 93
#if __SIZEOF_POINTER__ > 4
typedef struct ALPlayer_s{ N64cGuestPtr next; N64cGuestPtr clientData; N64cGuestPtr handler; ALMicroTime callTime; s32 samplesLeft; } ALPlayer;
#else
#line 93
typedef struct ALPlayer_s{ struct ALPlayer_s*next; void*clientData; ALVoiceHandler handler; ALMicroTime callTime; s32 samplesLeft; } ALPlayer;
#endif
#line 94
#if __SIZEOF_POINTER__ > 4
typedef struct ALVoice_s{ ALLink node; N64cGuestPtr pvoice; N64cGuestPtr table; N64cGuestPtr clientPrivate; s16 state; s16 priority; s16 fxBus; s16 unityPitch; } ALVoice;
#else
#line 94
typedef struct ALVoice_s{ ALLink node; struct PVoice_s*pvoice; ALWaveTable*table; void*clientPrivate; s16 state; s16 priority; s16 fxBus; s16 unityPitch; } ALVoice;
#endif
#line 95
typedef struct ALVoiceConfig_s{ s16 priority; s16 fxBus; u8 unityPitch; } ALVoiceConfig;
#if __SIZEOF_POINTER__ > 4
typedef struct{ N64cGuestPtr head; ALLink pFreeList; ALLink pAllocList; ALLink pLameList; s32 paramSamples; s32 curSamples; N64cGuestPtr dma; N64cGuestPtr heap; N64cGuestPtr paramList; N64cGuestPtr mainBus; N64cGuestPtr auxBus; N64cGuestPtr outputFilter; s32 numPVoices; s32 maxAuxBusses; s32 outputRate; s32 maxOutSamples; } ALSynth;
#else
#line 96
typedef struct{ ALPlayer*head; ALLink pFreeList; ALLink pAllocList; ALLink pLameList; s32 paramSamples; s32 curSamples; ALDMANew dma; ALHeap*heap; struct ALParam_s*paramList; struct ALMainBus_s*mainBus; struct ALAuxBus_s*auxBus; struct ALFilter_s*outputFilter; s32 numPVoices; s32 maxAuxBusses; s32 outputRate; s32 maxOutSamples; } ALSynth;
#endif
#line 97
void alSynNew(ALSynth*s, ALSynConfig*config);
void alSynDelete(ALSynth*s);
void alSynAddPlayer(ALSynth*s, ALPlayer*client);
s32 alSynAllocVoice(ALSynth*s, ALVoice*v, ALVoiceConfig*vc);
void alSynFreeVoice(ALSynth*s, ALVoice*voice);
void alSynStartVoice(ALSynth*s, ALVoice*voice, ALWaveTable*w);
void alSynStartVoiceParams(ALSynth*s, ALVoice*voice, ALWaveTable*w, f32 pitch, s16 vol, ALPan pan, u8 fxmix, ALMicroTime t);
void alSynStopVoice(ALSynth*s, ALVoice*voice);
void alSynSetVol(ALSynth*s, ALVoice*v, s16 vol, ALMicroTime delta);
void alSynSetPitch(ALSynth*s, ALVoice*voice, f32 ratio);
void alSynSetPan(ALSynth*s, ALVoice*voice, ALPan pan);
void alSynSetFXMix(ALSynth*s, ALVoice*voice, u8 fxmix);
void alSynSetPriority(ALSynth*s, ALVoice*voice, s16 priority);
ALFxRef*alSynAllocFX(ALSynth*s, s16 bus, ALSynConfig*c, ALHeap*hp);
typedef struct{ ALSynth drvr; } ALGlobals;
void alInit(ALGlobals*glob, ALSynConfig*c);
void alClose(ALGlobals*glob);
Acmd*alAudioFrame(Acmd*cmdList, s32*cmdLen, s16*outBuf, s32 outLen);
enum ALMsg{ AL_SEQ_REF_EVT, AL_SEQ_MIDI_EVT, AL_SEQP_MIDI_EVT, AL_TEMPO_EVT, AL_SEQ_END_EVT, AL_NOTE_END_EVT, AL_SEQP_ENV_EVT, AL_SEQP_META_EVT, AL_SEQP_PROG_EVT, AL_SEQP_API_EVT, AL_SEQP_VOL_EVT, AL_SEQP_LOOP_EVT, AL_SEQP_PRIORITY_EVT, AL_SEQP_SEQ_EVT, AL_SEQP_BANK_EVT, AL_SEQP_PLAY_EVT, AL_SEQP_STOP_EVT, AL_SEQP_STOPPING_EVT, AL_TRACK_END, AL_CSP_LOOPSTART, AL_CSP_LOOPEND, AL_CSP_NOTEOFF_EVT, AL_TREM_OSC_EVT, AL_VIB_OSC_EVT} ;
#if __SIZEOF_POINTER__ > 4
typedef struct{ N64cGuestPtr curPtr; s32 lastTicks; s32 curTicks; s16 lastStatus; } ALSeqMarker;
#else
#line 116
typedef struct{ u8*curPtr; s32 lastTicks; s32 curTicks; s16 lastStatus; } ALSeqMarker;
#endif
#line 117
typedef struct{ s32 ticks; u8 status; u8 byte1; u8 byte2; u32 duration; } ALMIDIEvent;
typedef struct{ s32 ticks; u8 status; u8 type; u8 len; u8 byte1; u8 byte2; u8 byte3; } ALTempoEvent;
typedef struct{ s32 ticks; u8 status; u8 type; u8 len; } ALEndEvent;
#if __SIZEOF_POINTER__ > 4
typedef struct{ N64cGuestPtr voice; } ALNoteEvent;
#else
#line 120
typedef struct{ struct ALVoice_s*voice; } ALNoteEvent;
#endif
#line 121
#if __SIZEOF_POINTER__ > 4
typedef struct{ N64cGuestPtr voice; ALMicroTime delta; u8 vol; } ALVolumeEvent;
#else
#line 121
typedef struct{ struct ALVoice_s*voice; ALMicroTime delta; u8 vol; } ALVolumeEvent;
#endif
#line 122
typedef struct{ s16 vol; } ALSeqpVolEvent;
#if __SIZEOF_POINTER__ > 4
typedef struct{ N64cGuestPtr start; N64cGuestPtr end; s32 count; } ALSeqpLoopEvent;
#else
#line 123
typedef struct{ ALSeqMarker*start; ALSeqMarker*end; s32 count; } ALSeqpLoopEvent;
#endif
#line 124
typedef struct{ u8 chan; u8 priority; } ALSeqpPriorityEvent;
#if __SIZEOF_POINTER__ > 4
typedef struct{ N64cGuestPtr seq; } ALSeqpSeqEvent;
#else
#line 125
typedef struct{ void*seq; } ALSeqpSeqEvent;
#endif
#line 126
#if __SIZEOF_POINTER__ > 4
typedef struct{ N64cGuestPtr bank; } ALSeqpBankEvent;
#else
#line 126
typedef struct{ ALBank*bank; } ALSeqpBankEvent;
#endif
#line 127
#if __SIZEOF_POINTER__ > 4
typedef struct{ N64cGuestPtr vs; N64cGuestPtr oscState; u8 chan; } ALOscEvent;
#else
#line 127
typedef struct{ struct ALVoiceState_s*vs; void*oscState; u8 chan; } ALOscEvent;
#endif
#line 128
typedef struct{ s16 type; union{ ALMIDIEvent midi; ALTempoEvent tempo; ALEndEvent end; ALNoteEvent note; ALVolumeEvent vol; ALSeqpLoopEvent loop; ALSeqpVolEvent spvol; ALSeqpPriorityEvent sppriority; ALSeqpSeqEvent spseq; ALSeqpBankEvent spbank; ALOscEvent osc; } msg; } ALEvent;
typedef struct{ ALLink node; ALMicroTime delta; ALEvent evt; } ALEventListItem;
typedef struct{ ALLink freeList; ALLink allocList; s32 eventCount; } ALEventQueue;
void alEvtqNew(ALEventQueue*evtq, ALEventListItem*items, s32 itemCount);
ALMicroTime alEvtqNextEvent(ALEventQueue*evtq, ALEvent*evt);
void alEvtqPostEvent(ALEventQueue*evtq, ALEvent*evt, ALMicroTime delta);
void alEvtqFlush(ALEventQueue*evtq);
void alEvtqFlushType(ALEventQueue*evtq, s16 type);
#if __SIZEOF_POINTER__ > 4
typedef struct ALVoiceState_s{ N64cGuestPtr next; ALVoice voice; N64cGuestPtr sound; ALMicroTime envEndTime; f32 pitch; f32 vibrato; u8 envGain; u8 channel; u8 key; u8 velocity; u8 envPhase; u8 phase; u8 tremelo; u8 flags; } ALVoiceState;
#else
#line 136
typedef struct ALVoiceState_s{ struct ALVoiceState_s*next; ALVoice voice; ALSound*sound; ALMicroTime envEndTime; f32 pitch; f32 vibrato; u8 envGain; u8 channel; u8 key; u8 velocity; u8 envPhase; u8 phase; u8 tremelo; u8 flags; } ALVoiceState;
#endif
#line 137
#if __SIZEOF_POINTER__ > 4
typedef struct{ N64cGuestPtr instrument; s16 bendRange; ALFxId fxId; ALPan pan; u8 priority; u8 vol; u8 fxmix; u8 sustain; f32 pitchBend; } ALChanState;
#else
#line 137
typedef struct{ ALInstrument*instrument; s16 bendRange; ALFxId fxId; ALPan pan; u8 priority; u8 vol; u8 fxmix; u8 sustain; f32 pitchBend; } ALChanState;
#endif
#line 138
#if __SIZEOF_POINTER__ > 4
typedef struct ALSeq_s{ N64cGuestPtr base; N64cGuestPtr trackStart; N64cGuestPtr curPtr; s32 lastTicks; s32 len; f32 qnpt; s16 division; s16 lastStatus; } ALSeq;
#else
#line 138
typedef struct ALSeq_s{ u8*base; u8*trackStart; u8*curPtr; s32 lastTicks; s32 len; f32 qnpt; s16 division; s16 lastStatus; } ALSeq;
#endif
#line 139
typedef struct{ u32 trackOffset[16]; u32 division; } ALCMidiHdr;
#if __SIZEOF_POINTER__ > 4
typedef struct ALCSeq_s{ N64cGuestPtr base; u32 validTracks; f32 qnpt; u32 lastTicks; u32 lastDeltaTicks; u32 deltaFlag; N64cGuestPtr curLoc[16]; N64cGuestPtr curBUPtr[16]; u8 curBULen[16]; u8 lastStatus[16]; u32 evtDeltaTicks[16]; } ALCSeq;
#else
#line 140
typedef struct ALCSeq_s{ ALCMidiHdr*base; u32 validTracks; f32 qnpt; u32 lastTicks; u32 lastDeltaTicks; u32 deltaFlag; u8*curLoc[16]; u8*curBUPtr[16]; u8 curBULen[16]; u8 lastStatus[16]; u32 evtDeltaTicks[16]; } ALCSeq;
#endif
#line 141
#if __SIZEOF_POINTER__ > 4
typedef struct{ u32 validTracks; s32 lastTicks; u32 lastDeltaTicks; N64cGuestPtr curLoc[16]; N64cGuestPtr curBUPtr[16]; u8 curBULen[16]; u8 lastStatus[16]; u32 evtDeltaTicks[16]; } ALCSeqMarker;
#else
#line 141
typedef struct{ u32 validTracks; s32 lastTicks; u32 lastDeltaTicks; u8*curLoc[16]; u8*curBUPtr[16]; u8 curBULen[16]; u8 lastStatus[16]; u32 evtDeltaTicks[16]; } ALCSeqMarker;
#endif
#line 142
#if __SIZEOF_POINTER__ > 4
typedef struct{ s32 maxVoices; s32 maxEvents; u8 maxChannels; u8 debugFlags; N64cGuestPtr heap; N64cGuestPtr initOsc; N64cGuestPtr updateOsc; N64cGuestPtr stopOsc; } ALSeqpConfig;
#else
#line 142
typedef struct{ s32 maxVoices; s32 maxEvents; u8 maxChannels; u8 debugFlags; ALHeap*heap; void*initOsc; void*updateOsc; void*stopOsc; } ALSeqpConfig;
#endif
#line 143
typedef ALMicroTime(*ALOscInit)(void**oscState, f32*initVal, u8 oscType, u8 oscRate, u8 oscDepth, u8 oscDelay);
typedef ALMicroTime(*ALOscUpdate)(void*oscState, f32*updateVal);
typedef void(*ALOscStop)(void*oscState);
#if __SIZEOF_POINTER__ > 4
typedef struct{ ALPlayer node; N64cGuestPtr drvr; N64cGuestPtr target; ALMicroTime curTime; N64cGuestPtr bank; s32 uspt; s32 nextDelta; s32 state; u16 chanMask; s16 vol; u8 maxChannels; u8 debugFlags; ALEvent nextEvent; ALEventQueue evtq; ALMicroTime frameTime; N64cGuestPtr chanState; N64cGuestPtr vAllocHead; N64cGuestPtr vAllocTail; N64cGuestPtr vFreeList; N64cGuestPtr initOsc; N64cGuestPtr updateOsc; N64cGuestPtr stopOsc; N64cGuestPtr loopStart; N64cGuestPtr loopEnd; s32 loopCount; } ALSeqPlayer;
#else
#line 146
typedef struct{ ALPlayer node; ALSynth*drvr; ALSeq*target; ALMicroTime curTime; ALBank*bank; s32 uspt; s32 nextDelta; s32 state; u16 chanMask; s16 vol; u8 maxChannels; u8 debugFlags; ALEvent nextEvent; ALEventQueue evtq; ALMicroTime frameTime; ALChanState*chanState; ALVoiceState*vAllocHead; ALVoiceState*vAllocTail; ALVoiceState*vFreeList; ALOscInit initOsc; ALOscUpdate updateOsc; ALOscStop stopOsc; ALSeqMarker*loopStart; ALSeqMarker*loopEnd; s32 loopCount; } ALSeqPlayer;
#endif
#line 147
#if __SIZEOF_POINTER__ > 4
typedef struct{ ALPlayer node; N64cGuestPtr drvr; N64cGuestPtr target; ALMicroTime curTime; N64cGuestPtr bank; s32 uspt; s32 nextDelta; s32 state; u16 chanMask; s16 vol; u8 maxChannels; u8 debugFlags; ALEvent nextEvent; ALEventQueue evtq; ALMicroTime frameTime; N64cGuestPtr chanState; N64cGuestPtr vAllocHead; N64cGuestPtr vAllocTail; N64cGuestPtr vFreeList; N64cGuestPtr initOsc; N64cGuestPtr updateOsc; N64cGuestPtr stopOsc; } ALCSPlayer;
#else
#line 147
typedef struct{ ALPlayer node; ALSynth*drvr; ALCSeq*target; ALMicroTime curTime; ALBank*bank; s32 uspt; s32 nextDelta; s32 state; u16 chanMask; s16 vol; u8 maxChannels; u8 debugFlags; ALEvent nextEvent; ALEventQueue evtq; ALMicroTime frameTime; ALChanState*chanState; ALVoiceState*vAllocHead; ALVoiceState*vAllocTail; ALVoiceState*vFreeList; ALOscInit initOsc; ALOscUpdate updateOsc; ALOscStop stopOsc; } ALCSPlayer;
#endif
#line 148
void alSeqNew(ALSeq*seq, u8*ptr, s32 len);
void alSeqNextEvent(ALSeq*seq, ALEvent*event);
s32 alSeqGetTicks(ALSeq*seq);
f32 alSeqTicksToSec(ALSeq*seq, s32 ticks, s32 tempo);
u32 alSeqSecToTicks(ALSeq*seq, f32 sec, u32 tempo);
void alSeqNewMarker(ALSeq*seq, ALSeqMarker*m, u32 ticks);
void alSeqSetLoc(ALSeq*seq, ALSeqMarker*marker);
void alSeqGetLoc(ALSeq*seq, ALSeqMarker*marker);
void alCSeqNew(ALCSeq*seq, u8*ptr);
void alCSeqNextEvent(ALCSeq*seq, ALEvent*evt);
s32 alCSeqGetTicks(ALCSeq*seq);
f32 alCSeqTicksToSec(ALCSeq*seq, s32 ticks, s32 tempo);
u32 alCSeqSecToTicks(ALCSeq*seq, f32 sec, s32 tempo);
void alCSeqNewMarker(ALCSeq*seq, ALCSeqMarker*m, u32 ticks);
void alCSeqSetLoc(ALCSeq*seq, ALCSeqMarker*marker);
void alCSeqGetLoc(ALCSeq*seq, ALCSeqMarker*marker);
f32 alCents2Ratio(s32 cents);
void alSeqpNew(ALSeqPlayer*seqp, ALSeqpConfig*config);
void alCSPNew(ALCSPlayer*seqp, ALSeqpConfig*config);
void alCSPSetSeq(ALCSPlayer*seqp, ALCSeq*seq);
void alCSPPlay(ALCSPlayer*seqp);
void alCSPStop(ALCSPlayer*seqp);
s32 alCSPGetState(ALCSPlayer*seqp);
void alCSPSetBank(ALCSPlayer*seqp, ALBank*b);
void alCSPSetVol(ALCSPlayer*seqp, s16 vol);
void alCSPSetChlFXMix(ALCSPlayer*seqp, u8 chan, u8 fxmix);
#if __SIZEOF_POINTER__ > 4
typedef struct{ s32 maxSounds; s32 maxEvents; N64cGuestPtr heap; } ALSndpConfig;
#else
#line 174
typedef struct{ s32 maxSounds; s32 maxEvents; ALHeap*heap; } ALSndpConfig;
#endif
#line 175
#if __SIZEOF_POINTER__ > 4
typedef struct{ ALPlayer node; ALEventQueue evtq; ALEvent nextEvent; N64cGuestPtr drvr; s32 target; N64cGuestPtr sndState; s32 maxSounds; ALMicroTime frameTime; ALMicroTime nextDelta; ALMicroTime curTime; } ALSndPlayer;
#else
#line 175
typedef struct{ ALPlayer node; ALEventQueue evtq; ALEvent nextEvent; ALSynth*drvr; s32 target; void*sndState; s32 maxSounds; ALMicroTime frameTime; ALMicroTime nextDelta; ALMicroTime curTime; } ALSndPlayer;
#endif
#line 176
typedef s16 ALSndId;
void alSndpNew(ALSndPlayer*sndp, ALSndpConfig*c);
ALSndId alSndpAllocate(ALSndPlayer*sndp, ALSound*sound);
void alSndpDeallocate(ALSndPlayer*sndp, ALSndId id);
void alSndpSetSound(ALSndPlayer*sndp, ALSndId id);
void alSndpPlay(ALSndPlayer*sndp);
void alSndpStop(ALSndPlayer*sndp);
void alSndpSetVol(ALSndPlayer*sndp, s16 vol);
void alSndpSetPitch(ALSndPlayer*sndp, f32 pitch);
void alSndpSetPan(ALSndPlayer*sndp, ALPan pan);
void alSndpSetPriority(ALSndPlayer*sndp, ALSndId id, u8 priority);
void alSndpSetFXMix(ALSndPlayer*sndp, u8 mix);
s32 alSndpGetState(ALSndPlayer*sndp);
extern char __CSPVoiceHandler_Address;
extern void __CSPHandleNextSeqEvent(void*rawPlayer);
extern void __CSPPostNextSeqEvent(void*sequencePlayer);
extern s32 __voiceNeedsNoteKill(void*voice, s32 targetVoice, s32 releaseDeadline);
extern void __seqpStopOsc(void*seqPlayer, void*voiceState);
extern void __setUsptFromTempo(void*sequencePlayer, f32 tempo);
typedef Acmd*(*ALCmdHandler)(void*, short*, int, int, Acmd*);
typedef int(*ALSetParam)(void*, int, void*);
#if __SIZEOF_POINTER__ > 4
struct ListLink{ N64cGuestPtr next; N64cGuestPtr prev; } ;
#else
#line 197
struct ListLink{ struct ListLink*next; struct ListLink*prev; } ;
#endif
#line 198
typedef struct ListLink ListLink;
#if __SIZEOF_POINTER__ > 4
struct ALFilter_s14{ N64cGuestPtr source; N64cGuestPtr handler; N64cGuestPtr setParam; s16 inp; s16 outp; s32 type; } ;
#else
#line 199
struct ALFilter_s14{ struct ALFilter_s14*source; ALCmdHandler handler; void*setParam; s16 inp; s16 outp; s32 type; } ;
#endif
#line 200
typedef struct ALFilter_s14 ALFilter_s14;
struct FrontendArchiveHandleView;
typedef struct FrontendArchiveHandleView FrontendArchiveHandleView;
struct FrontendArchiveHandleView{ char pad0[0x2C]; int archiveHandle; } ;
struct ALLoadFilter48_2;
typedef struct ALLoadFilter48_2 ALLoadFilter48_2;
#if __SIZEOF_POINTER__ > 4
struct ALLoadFilter48_2{ ALFilter_s14 filter; N64cGuestPtr state; N64cGuestPtr lstate; ALRawLoop loop; N64cGuestPtr table; s32 bookSize; N64cGuestPtr dma; N64cGuestPtr dmaState; s32 sample; s32 lastsam; s32 first; s32 memin; } ;
#else
#line 206
struct ALLoadFilter48_2{ ALFilter_s14 filter; void*state; void*lstate; ALRawLoop loop; struct ALWaveTable_s*table; s32 bookSize; ALDMAproc dma; void*dmaState; s32 sample; s32 lastsam; s32 first; s32 memin; } ;
#endif
#line 207
typedef struct RestAudioFourByteDoubleConstant{ double value; } __attribute__((packed, aligned(4)))RestAudioFourByteDoubleConstant;
#define RW_MIN_LT(a,b) ((a) < (b) ? (a) : (b))
#if __SIZEOF_POINTER__ > 4
struct ALPlayer_s14{ N64cGuestPtr next; N64cGuestPtr clientData; N64cGuestPtr handler; s32 callTime; s32 samplesLeft; } ;
#else
#line 209
struct ALPlayer_s14{ struct ALPlayer_s14*next; void*clientData; ALVoiceHandler handler; s32 callTime; s32 samplesLeft; } ;
#endif
#line 210
typedef struct ALPlayer_s14 ALPlayer_s14;
#if __SIZEOF_POINTER__ > 4
struct AudioVoiceChannelFilterView{ N64cGuestPtr source; N64cGuestPtr handler; N64cGuestPtr setParam; } ;
#else
#line 211
struct AudioVoiceChannelFilterView{ struct AudioVoiceChannelFilterView*source; void*handler; ALSetParam setParam; } ;
#endif
#line 212
typedef struct AudioVoiceChannelFilterView AudioVoiceChannelFilterView;
#if __SIZEOF_POINTER__ > 4
struct AudioAllocatedPhysicalVoiceView{ ListLink node; N64cGuestPtr vvoice; N64cGuestPtr channelKnob; char pad10[0xD8-0x10]; s32 offset; } ;
#else
#line 213
struct AudioAllocatedPhysicalVoiceView{ ListLink node; struct ALVoice_s*vvoice; struct AudioVoiceChannelFilterView*channelKnob; char pad10[0xD8-0x10]; s32 offset; } ;
#endif
#line 214
struct ALPlayer_s14;
struct ALSynthalSndpNew;
#if __SIZEOF_POINTER__ > 4
struct ALSynthalSndpNew{ N64cGuestPtr head; } ;
#else
#line 216
struct ALSynthalSndpNew{ struct ALPlayer_s14*head; } ;
#endif
#line 217
struct ALGlobalsalSndpNew;
typedef struct ALGlobalsalSndpNew ALGlobalsalSndpNew;
struct ALSoundState;
typedef struct ALSoundState ALSoundState;
typedef struct ALSynthalSndpNew ALSynthalSndpNew;
struct ALGlobalsalSndpNew{ ALSynthalSndpNew drvr; } ;
#if __SIZEOF_POINTER__ > 4
struct ALSoundState{ ALVoice voice; N64cGuestPtr sound; s16 priority; f32 pitch; s32 state; s16 vol; u8 pan; u8 fxMix; } ;
#else
#line 223
struct ALSoundState{ ALVoice voice; void*sound; s16 priority; f32 pitch; s32 state; s16 vol; u8 pan; u8 fxMix; } ;
#endif
#line 224
struct Clip;
extern char g_Playerai_ApplyLinkedProjectileStatusAddressEu[];
extern float g_playerSecondaryLightRadius;
extern const float g_audioResamplerAssertText;
extern float g_compressedSequenceInitialOscillatorValue;
extern float g_compressedSequenceOscillatorMinimum;
extern float g_compressedSequenceFallbackOscillatorValue;
extern float g_soundPlayerSlotInitialValue;
extern double g_soundPlayerDelayConversionLimit;
extern double g_effectDelayLengthUnsignedBias;
extern float g_effectResamplerInitialValue;
extern double g_effectLowPassCoefficientScale;
extern float g_reverbModulationRateScale;
struct SoundPlayerWordParameterEvent;
struct SoundPlayerWordParameterEvent{ s16 f0; s32 f4; f32 f8; } ;
union ALSndpEvent;
union ALSndpEvent{ ALEvent msg; struct{ s16 type; GUEST_PTR_FIELD(void*) state; } common; } ;
struct SoundPlayerByteParameterEvent;
typedef struct SoundPlayerByteParameterEvent SoundPlayerByteParameterEvent;
typedef union ALSndpEvent ALSndpEvent;
struct SoundPlayerByteParameterEvent{ s16 f0; s32 f4; s8 f8; } ;
typedef struct SoundPlayerWordParameterEvent SoundPlayerWordParameterEvent;
struct SequencePlayerEventView;
typedef struct SequencePlayerEventView SequencePlayerEventView;
typedef signed int(*Lane_ALOscUpdate)(void*, float*);
extern float g_sequenceInitialPitchBend;
struct SeqplayerVoiceEvent;
#if __SIZEOF_POINTER__ > 4
struct SeqplayerVoiceEvent{ s16 type; s16 pad; N64cGuestPtr object; s32 unused; } ;
#else
#line 251
struct SeqplayerVoiceEvent{ s16 type; s16 pad; void*object; s32 unused; } ;
#endif
#line 252
typedef signed int(*Lane_ALOscInit)(void**, float*, unsigned char, unsigned char, unsigned char, unsigned char);
typedef struct SeqplayerVoiceEvent SeqplayerVoiceEvent;
typedef void(*Lane_ALOscStop)(void*);
#if __SIZEOF_POINTER__ > 4
struct SequencePlayerEventView{ char pad0[0x18]; N64cGuestPtr sequence; char pad18[GUEST_PAD(0x24-0x18-sizeof(N64cGuestPtr))]; s32 microsecondsPerTick; char pad24[GUEST_PAD(0x2C-0x24-sizeof(s32))]; s32 state; char pad2C[GUEST_PAD(0x48-0x2C-sizeof(s32))]; char eventQueue; char pad48[GUEST_PAD(0x7C-0x48-sizeof(char))]; N64cGuestPtr loopStart; char pad7C[GUEST_PAD(0x80-0x7C-sizeof(N64cGuestPtr))]; N64cGuestPtr loopEnd; char pad80[GUEST_PAD(0x84-0x80-sizeof(N64cGuestPtr))]; s32 loopCount; } ;
#else
#line 255
struct SequencePlayerEventView{ char pad0[0x18]; void*sequence; char pad18[GUEST_PAD(0x24-0x18-sizeof(void*))]; s32 microsecondsPerTick; char pad24[GUEST_PAD(0x2C-0x24-sizeof(s32))]; s32 state; char pad2C[GUEST_PAD(0x48-0x2C-sizeof(s32))]; char eventQueue; char pad48[GUEST_PAD(0x7C-0x48-sizeof(char))]; void*loopStart; char pad7C[GUEST_PAD(0x80-0x7C-sizeof(void*))]; char*loopEnd; char pad80[GUEST_PAD(0x84-0x80-sizeof(char*))]; s32 loopCount; } ;
#endif
#line 256
extern float g_sequenceChannelInitialOscillatorValue;
extern double g_sequenceTicksToSecondsUnsignedBias;
extern float g_sequenceQuarterNoteUnit;
extern s16 read16(ALSeq*sequenceObject);
extern s32 read32(ALSeq*sequenceObject);
struct ALParam_s;
typedef struct ALParam_s ALParam_s;
extern float g_audioEnvelopeRateScale;
extern float g_resamplerInitialRatio;
struct ALFilter_s;
typedef struct ALFilter_s ALFilter_s;
#if __SIZEOF_POINTER__ > 4
struct ALFilter_s{ N64cGuestPtr source; N64cGuestPtr handler; N64cGuestPtr setParam; s16 inp; s16 outp; s32 type; } ;
#else
#line 267
struct ALFilter_s{ struct ALFilter_s*source; void*handler; s32(*setParam)(void*, s32, void*); s16 inp; s16 outp; s32 type; } ;
#endif
#line 268
enum{ AL_FILTER_FREE_VOICE=0, AL_FILTER_SET_SOURCE=1, AL_FILTER_ADD_SOURCE=2, AL_FILTER_ADD_UPDATE=3, AL_FILTER_RESET=4, AL_FILTER_SET_WAVETABLE=5, AL_FILTER_SET_DRAM=6, AL_FILTER_SET_PITCH=7, AL_FILTER_SET_UNITY_PITCH=8, AL_FILTER_START=9, AL_FILTER_SET_STATE=10, AL_FILTER_SET_VOLUME=11, AL_FILTER_SET_PAN=12, AL_FILTER_START_VOICE_ALT=13, AL_FILTER_START_VOICE=14, AL_FILTER_STOP_VOICE=15, AL_FILTER_SET_FXAMT=16} ;
#if __SIZEOF_POINTER__ > 4
struct ALParam_s{ N64cGuestPtr next; s32 delta; s16 type; union{ s32 i; f32 f; N64cGuestPtr p; } data; union{ s32 i; f32 f; N64cGuestPtr p; } moredata; } ;
#else
#line 269
struct ALParam_s{ struct ALParam_s*next; s32 delta; s16 type; union{ s32 i; f32 f; void*p; } data; union{ s32 i; f32 f; void*p; } moredata; } ;
#endif
#line 270
struct ALStartParam;
typedef struct ALStartParam ALStartParam;
#if __SIZEOF_POINTER__ > 4
struct ALStartParam{ N64cGuestPtr next; s32 delta; s16 type; s16 unity; N64cGuestPtr wave; } ;
#else
#line 272
struct ALStartParam{ struct ALParam_s*next; s32 delta; s16 type; s16 unity; void*wave; } ;
#endif
#line 273
struct PVoice_s;
struct ALFreeParam;
typedef struct ALFreeParam ALFreeParam;
#if __SIZEOF_POINTER__ > 4
struct ALFreeParam{ N64cGuestPtr next; s32 delta; s16 type; N64cGuestPtr pvoice; } ;
#else
#line 276
struct ALFreeParam{ struct ALParam_s*next; s32 delta; s16 type; struct PVoice_s*pvoice; } ;
#endif
#line 277
struct ALEnvMixer;
#if __SIZEOF_POINTER__ > 4
struct ALEnvMixer{ ALFilter_s filter; N64cGuestPtr state; s16 pan; s16 volume; s16 cvolL; s16 cvolR; s16 dryamt; s16 wetamt; u16 lratl; s16 lratm; s16 ltgt; u16 rratl; s16 rratm; s16 rtgt; s32 delta; s32 segEnd; s32 first; N64cGuestPtr ctrlList; N64cGuestPtr ctrlTail; N64cGuestPtr sources; s32 motion; } ;
#else
#line 278
struct ALEnvMixer{ ALFilter_s filter; void*state; s16 pan; s16 volume; s16 cvolL; s16 cvolR; s16 dryamt; s16 wetamt; u16 lratl; s16 lratm; s16 ltgt; u16 rratl; s16 rratm; s16 rtgt; s32 delta; s32 segEnd; s32 first; struct ALParam_s*ctrlList; struct ALParam_s*ctrlTail; struct ALFilter_s**sources; s32 motion; } ;
#endif
#line 279
typedef signed short AudioPoleFilterState[4];
struct AudioLowPassFilter;
#if __SIZEOF_POINTER__ > 4
struct AudioLowPassFilter{ s16 cutoff; s16 gain; union{ s16 taps[16]; s64 alignment; } __attribute__((aligned(8))) coefficients; N64cGuestPtr state; s32 first; } ;
#else
#line 281
struct AudioLowPassFilter{ s16 cutoff; s16 gain; union{ s16 taps[16]; s64 alignment; } __attribute__((aligned(8))) coefficients; AudioPoleFilterState*state; s32 first; } ;
#endif
#line 282
typedef struct AudioLowPassFilter AudioLowPassFilter;
struct LogTab;
typedef struct LogTab LogTab;
struct LogTab{ f64 v[8]; } ;
extern s16 _getRate(f64 vol, f64 tgt, s32 count, u16*ratel);
extern f64 _ldexpf(f64 value, s32 shift);
extern f32 _getVol(f32 initialVolume, s32 sampleCount, s32 rateInteger, s32 rateFraction);
typedef struct ALEnvMixer ALEnvMixer;
extern f64 frexp(f64 inputValue, s32*exponentOut);
extern float g_audioEnvelopeFallbackRate;
struct ALDelay28;
struct ALResampler_s28;
typedef struct ALDelay28 ALDelay28;
struct CallbackStateC;
#if __SIZEOF_POINTER__ > 4
struct ALResampler_s28{ ALFilter_s14 filter; N64cGuestPtr state; f32 ratio; s32 upitch; f32 delta; s32 first; } ;
#else
#line 296
struct ALResampler_s28{ ALFilter_s14 filter; void*state; f32 ratio; s32 upitch; f32 delta; s32 first; } ;
#endif
#line 297
struct ALFilter_s14_2;
typedef struct ALFilter_s14_2 ALFilter_s14_2;
#if __SIZEOF_POINTER__ > 4
struct ALFilter_s14_2{ N64cGuestPtr source; N64cGuestPtr handler; N64cGuestPtr setParam; s16 inp; s16 outp; s32 type; } ;
#else
#line 299
struct ALFilter_s14_2{ struct ALFilter_s14_2*source; ALCmdHandler handler; void*setParam; s16 inp; s16 outp; s32 type; } ;
#endif
#line 300
struct ALResampler_s;
#if __SIZEOF_POINTER__ > 4
struct ALResampler_s{ ALFilter_s14_2 filter; N64cGuestPtr state; f32 ratio; s32 upitch; f32 delta; s32 first; N64cGuestPtr ctrlList; N64cGuestPtr ctrlTail; s32 motion; } ;
#else
#line 301
struct ALResampler_s{ ALFilter_s14_2 filter; void*state; f32 ratio; s32 upitch; f32 delta; s32 first; void*ctrlList; void*ctrlTail; s32 motion; } ;
#endif
#line 302
typedef struct ALResampler_s28 ALResampler_s28;
#if __SIZEOF_POINTER__ > 4
struct ALDelay28{ u32 input; u32 output; s16 ffcoef; s16 fbcoef; s16 gain; f32 rsinc; f32 rsval; s32 rsdelta; f32 rsgain; N64cGuestPtr lp; N64cGuestPtr rs; } ;
#else
#line 303
struct ALDelay28{ u32 input; u32 output; s16 ffcoef; s16 fbcoef; s16 gain; f32 rsinc; f32 rsval; s32 rsdelta; f32 rsgain; void*lp; struct ALResampler_s28*rs; } ;
#endif
#line 304
typedef struct ALResampler_s ALResampler_s;
struct AudioReverbParameterStateView;
typedef struct AudioReverbParameterStateView AudioReverbParameterStateView;
struct ALFx;
typedef struct ALFx ALFx;
extern float g_audioResamplerInverseFixedPointUnit;
typedef struct CallbackStateC CallbackStateC;
#if __SIZEOF_POINTER__ > 4
struct ALFx{ ALFilter_s14 filter; N64cGuestPtr base; N64cGuestPtr input; u32 length; N64cGuestPtr delay; u8 section_count; N64cGuestPtr paramHdl; } ;
#else
#line 311
struct ALFx{ ALFilter_s14 filter; s16*base; s16*input; u32 length; struct ALDelay28*delay; u8 section_count; void*paramHdl; } ;
#endif
#line 312
extern float g_audioResamplerMaximumRatio;
#if __SIZEOF_POINTER__ > 4
typedef struct ALFilter_u1{ N64cGuestPtr source; N64cGuestPtr handler; N64cGuestPtr setParam; s16 inp; s16 outp; s32 type; } ALFilter_u1;
#else
#line 313
typedef struct ALFilter_u1{ struct ALFilter_u1*source; ALCmdHandler handler; void*setParam; s16 inp; s16 outp; s32 type; } ALFilter_u1;
#endif
#line 314
extern char g_audioSaveAssertConditionText[];
extern const unsigned char g_audioSaveText[];
struct ALSoundStatehandleEvent;
extern s32 alResamplePull_Address;
extern char alLoadParam_Address;
extern s32 alAuxBusParam_Address;
extern s32 alMainBusParam_Address;
extern s32 alAuxBusPull_Address;
extern const float g_sequenceSignedTickConversionLimit;
extern const float g_sequenceInitialOscillatorValue;
extern const f64 g_audioFrexpRestoreSignThreshold;
extern const float g_reverbModulationWrapLimits;
extern f32 g_centsToPitchRatioConstants[];
extern const f64 g_audioFrexpLowerLimit;
extern f32 g_audioSampleTimeConstants[2];
extern s32 alResampleParam_Address;
extern const f64 g_audioFrexpZero;
extern const double g_compressedMarkerDivisionUnsignedBias;
extern float g_audioResamplerFixedPointUnit;
extern const f64 g_lowPassFixedPointScale;
extern const char g_audioCsplayerText[];
extern f32 g_audioRoundedSampleTimeConstants[2];
extern char Weapon_FireStateEnterCallbackEntry[];
extern float g_reverbDeltaScale;
extern char alAdpcmPull_Address;
extern float g_reverbRatioBase;
extern s32 alSaveParam_Address;
extern const float g_sequenceFallbackOscillatorValue;
extern const f64 g_audioFrexpHalvingScale;
extern const f64 g_lowPassCoefficientScale;
extern const double g_sequenceSecondsToTicksUnsignedBias;
extern const float g_compressedMarkerQuarterNoteUnit;
extern float g_reverbUnityRatio;
extern const float g_reverbModulationCenter;
extern char g_compressedSequencePlayerAssertText[];
extern s32 alMainBusPull_Address;
extern const f64 g_audioFrexpUpperLimit;
extern s32 alSavePull_Address;
struct ALDelayAudioSetEffectParameter;
typedef struct ALDelayAudioSetEffectParameter ALDelayAudioSetEffectParameter;
struct ALEnvMixer_s;
typedef struct ALEnvMixer_s ALEnvMixer_s;
struct EffectFilterState;
typedef struct EffectFilterState EffectFilterState;
struct ALSeqPlayer88;
typedef struct ALSeqPlayer88 ALSeqPlayer88;
union ALSndpEventhandleEvent;
typedef union ALSndpEventhandleEvent ALSndpEventhandleEvent;
typedef struct ALSoundStatehandleEvent ALSoundStatehandleEvent;
struct SoundPlayerSlotPool;
typedef struct SoundPlayerSlotPool SoundPlayerSlotPool;
struct SoundPlayerSlot;
typedef struct SoundPlayerSlot SoundPlayerSlot;
#if __SIZEOF_POINTER__ > 4
struct ALDelayAudioSetEffectParameter{ u32 input; u32 output; s16 ffcoef; s16 fbcoef; s16 gain; f32 rsinc; f32 rsval; s32 rsdelta; f32 rsgain; N64cGuestPtr lp; N64cGuestPtr rs; } ;
#else
#line 367
struct ALDelayAudioSetEffectParameter{ u32 input; u32 output; s16 ffcoef; s16 fbcoef; s16 gain; f32 rsinc; f32 rsval; s32 rsdelta; f32 rsgain; struct Clip*lp; void*rs; } ;
#endif
#line 368
#if __SIZEOF_POINTER__ > 4
struct ALEnvMixer_s{ ALFilter_s14_2 filter; N64cGuestPtr state; s16 pan; s16 volume; s16 cvolL; s16 cvolR; s16 dryamt; s16 wetamt; u16 lratl; s16 lratm; s16 ltgt; u16 rratl; s16 rratm; s16 rtgt; s32 delta; s32 segEnd; s32 first; N64cGuestPtr ctrlList; N64cGuestPtr ctrlTail; N64cGuestPtr sources; s32 motion; } ;
#else
#line 368
struct ALEnvMixer_s{ ALFilter_s14_2 filter; void*state; s16 pan; s16 volume; s16 cvolL; s16 cvolR; s16 dryamt; s16 wetamt; u16 lratl; s16 lratm; s16 ltgt; u16 rratl; s16 rratm; s16 rtgt; s32 delta; s32 segEnd; s32 first; void*ctrlList; void*ctrlTail; struct ALFilter_s14_2**sources; s32 motion; } ;
#endif
#line 369
struct Opaque_ALSeq_s;
typedef struct Opaque_ALSeq_s Opaque_ALSeq;
#if __SIZEOF_POINTER__ > 4
struct ALSeqPlayer88{ char node[20]; N64cGuestPtr drvr; N64cGuestPtr target; s32 curTime; N64cGuestPtr bank; s32 uspt; s32 nextDelta; s32 state; u16 chanMask; s16 vol; u8 maxChannels; u8 debugFlags; ALEvent nextEvent; ALEventQueue evtq; s32 frameTime; N64cGuestPtr chanState; N64cGuestPtr vAllocHead; N64cGuestPtr vAllocTail; N64cGuestPtr vFreeList; N64cGuestPtr initOsc; N64cGuestPtr updateOsc; N64cGuestPtr stopOsc; N64cGuestPtr loopStart; N64cGuestPtr loopEnd; s32 loopCount; } ;
#else
#line 371
struct ALSeqPlayer88{ char node[20]; void*drvr; Opaque_ALSeq*target; s32 curTime; void*bank; s32 uspt; s32 nextDelta; s32 state; u16 chanMask; s16 vol; u8 maxChannels; u8 debugFlags; ALEvent nextEvent; ALEventQueue evtq; s32 frameTime; void*chanState; void*vAllocHead; void*vAllocTail; void*vFreeList; void*initOsc; void*updateOsc; void*stopOsc; ALSeqMarker*loopStart; ALSeqMarker*loopEnd; s32 loopCount; } ;
#endif
#line 372
#if __SIZEOF_POINTER__ > 4
struct ALSoundStatehandleEvent{ ALVoice voice; N64cGuestPtr sound; s16 priority; f32 pitch; s32 state; s16 vol; u8 pan; u8 fxMix; } ;
#else
#line 372
struct ALSoundStatehandleEvent{ ALVoice voice; ALSound*sound; s16 priority; f32 pitch; s32 state; s16 vol; u8 pan; u8 fxMix; } ;
#endif
#line 373
union ALSndpEventhandleEvent{ ALEvent msg; struct{ s16 type; GUEST_PTR_FIELD(struct ALSoundStatehandleEvent*) state; } common; struct{ s16 type; GUEST_PTR_FIELD(struct ALSoundStatehandleEvent*) state; s16 vol; } vol; struct{ s16 type; GUEST_PTR_FIELD(struct ALSoundStatehandleEvent*) state; f32 pitch; } pitch; struct{ s16 type; GUEST_PTR_FIELD(struct ALSoundStatehandleEvent*) state; u8 pan; } pan; struct{ s16 type; GUEST_PTR_FIELD(struct ALSoundStatehandleEvent*) state; u8 mix; } fx; } ;
#if __SIZEOF_POINTER__ > 4
struct SoundPlayerSlot{ char pad0[0x1C]; N64cGuestPtr owner; s16 state; char pad22[2]; f32 value; s32 timer; s16 amount; u8 flags; u8 extra; } ;
#else
#line 374
struct SoundPlayerSlot{ char pad0[0x1C]; void*owner; s16 state; char pad22[2]; f32 value; s32 timer; s16 amount; u8 flags; u8 extra; } ;
#endif
#line 375
#if __SIZEOF_POINTER__ > 4
struct SoundPlayerSlotPool{ char pad0[0x40]; N64cGuestPtr slots; s32 count; } ;
#else
#line 375
struct SoundPlayerSlotPool{ char pad0[0x40]; struct SoundPlayerSlot*slots; s32 count; } ;
#endif
#line 376
extern Acmd*alRaw16Pull(void*filter, s16*outp, s32 outCount, s32 sampleOffset, Acmd*p);
extern char alRaw16Pull_Address;
extern char Audio_LoadDecodedSamples_Address;
extern u32 Sound_GetCachedAudioBlockAddress(void*book, s32 size);
extern Acmd*_decodeChunk(Acmd*ptr, ALLoadFilter48_2*f, s32 tsam, s32 nbytes, s16 outp, s16 inp, u32 flags);
struct ALFilter_s14;
struct ALAuxBus_s;
typedef struct ALAuxBus_s ALAuxBus_s;
struct ALLoadFilter;
typedef struct ALLoadFilter ALLoadFilter;
struct ALParam_s1C;
#if __SIZEOF_POINTER__ > 4
struct ALParam_s1C{ N64cGuestPtr next; s32 delta; s16 type; s32 data; s32 moredata; s32 stillmoredata; s32 yetstillmoredata; } ;
#else
#line 387
struct ALParam_s1C{ struct ALParam_s1C*next; s32 delta; s16 type; s32 data; s32 moredata; s32 stillmoredata; s32 yetstillmoredata; } ;
#endif
#line 388
struct ALResampler;
typedef struct ALResampler ALResampler;
typedef struct ALParam_s1C ALParam_s1C;
struct ALLoadFilter{ char pad[0x48]; } ;
struct ALFilter_sC;
#if __SIZEOF_POINTER__ > 4
struct ALFilter_sC{ N64cGuestPtr source; N64cGuestPtr handler; N64cGuestPtr setParam; } ;
#else
#line 393
struct ALFilter_sC{ struct ALFilter_sC*source; ALCmdHandler handler; ALSetParam setParam; } ;
#endif
#line 394
typedef struct ALFilter_sC ALFilter_sC;
struct ALSynth4C;
#if __SIZEOF_POINTER__ > 4
struct ALSynth4C{ N64cGuestPtr head; ListLink pFreeList; ListLink pAllocList; ListLink pLameList; s32 paramSamples; s32 curSamples; N64cGuestPtr dma; N64cGuestPtr heap; N64cGuestPtr paramList; N64cGuestPtr mainBus; N64cGuestPtr auxBus; N64cGuestPtr outputFilter; s32 numPVoices; s32 maxAuxBusses; s32 outputRate; s32 maxOutSamples; } ;
#else
#line 396
struct ALSynth4C{ struct ALPlayer_s14*head; ListLink pFreeList; ListLink pAllocList; ListLink pLameList; s32 paramSamples; s32 curSamples; void*dma; void*heap; void*paramList; void*mainBus; void*auxBus; struct ALFilter_sC*outputFilter; s32 numPVoices; s32 maxAuxBusses; s32 outputRate; s32 maxOutSamples; } ;
#endif
#line 397
struct ALEnvMixer4C;
#if __SIZEOF_POINTER__ > 4
struct ALAuxBus_s{ ALFilter_s14 filter; s32 sourceCount; s32 maxSources; N64cGuestPtr sources; char fx[0x4C-0x20]; } ;
#else
#line 398
struct ALAuxBus_s{ ALFilter_s14 filter; s32 sourceCount; s32 maxSources; struct ALFilter_s14**sources; char fx[0x4C-0x20]; } ;
#endif
#line 399
struct ALResampler{ char pad[0x34]; } ;
struct ALSave;
typedef struct ALSave ALSave;
struct ALMainBus_s;
#if __SIZEOF_POINTER__ > 4
struct ALMainBus_s{ ALFilter_s14 filter; s32 sourceCount; s32 maxSources; N64cGuestPtr sources; } ;
#else
#line 403
struct ALMainBus_s{ ALFilter_s14 filter; s32 sourceCount; s32 maxSources; struct ALFilter_s14**sources; } ;
#endif
#line 404
typedef struct ALSynth4C ALSynth4C;
typedef struct PVoice_s PVoice_s;
typedef struct ALEnvMixer4C ALEnvMixer4C;
struct Opaque_ALVoice_s;
typedef struct ALMainBus_s ALMainBus_s;
struct AudioStopVoiceUpdate;
typedef struct AudioStopVoiceUpdate AudioStopVoiceUpdate;
struct AudioStopVoiceUpdate{ s32 next; char pad0[0x4-0x0-sizeof(s32)]; s32 delta; char pad4[0x8-0x4-sizeof(s32)]; s16 type; } ;
struct ALSave{ ALFilter_s14 filter; s32 dramout; s32 first; } ;
s32 alAuxBusParam(struct ALAuxBus_s*bus, s32 operation, s32 source);
struct Buf16b;
struct Buf16b{ s16 count; s16 _pad2; s16 value; s16 _pad6; s32 _pad8; s32 _padC; } ;
struct Buf16c;
typedef struct Buf16c Buf16c;
struct Buf16c{ s16 count; s16 _pad2; s32 zero; s8 f8; s8 f9; s8 fA; s8 _padB; s32 _padC; } ;
typedef struct Buf16b Buf16b;
#ifndef LIBAUDIO_HIDE_Seqplayer_ProcessSequenceEvents_Address
extern char Seqplayer_ProcessSequenceEvents_Address;
#endif
struct CompressedSequenceMetaEvent;
typedef struct CompressedSequenceMetaEvent CompressedSequenceMetaEvent;
extern float g_compressedSecondsToTicksSignedLimit;
extern double g_compressedTicksToSecondsDivisionUnsignedBias;
struct InitParams;
#if __SIZEOF_POINTER__ > 4
struct InitParams{ s32 count38; s32 count1C; u8 kind; u8 debugFlags; u8 pad0A[2]; N64cGuestPtr context; N64cGuestPtr value10; N64cGuestPtr value14; N64cGuestPtr value18; } ;
#else
#line 428
struct InitParams{ s32 count38; s32 count1C; u8 kind; u8 debugFlags; u8 pad0A[2]; void*context; Lane_ALOscInit value10; Lane_ALOscUpdate value14; Lane_ALOscStop value18; } ;
#endif
#line 429
extern double g_compressedTicksToSecondsTempoUnsignedBias;
struct CompressedSequenceTempoAndQueueView;
typedef struct CompressedSequenceTempoAndQueueView CompressedSequenceTempoAndQueueView;
struct CompressedSequenceEventQueueHead;
typedef struct CompressedSequenceEventQueueHead CompressedSequenceEventQueueHead;
struct CompressedSequenceEventLink;
typedef struct CompressedSequenceEventLink CompressedSequenceEventLink;
extern double g_compressedSequenceDivisionUnsignedBias;
struct CompressedSequenceEventNode;
#if __SIZEOF_POINTER__ > 4
struct CompressedSequenceEventNode{ N64cGuestPtr prev; N64cGuestPtr next; s32 value; short type; } ;
#else
#line 438
struct CompressedSequenceEventNode{ struct CompressedSequenceEventNode*prev; struct CompressedSequenceEventNode*next; s32 value; short type; } ;
#endif
#line 439
#if __SIZEOF_POINTER__ > 4
struct CompressedSequenceEventQueueHead{ char pad0[0x8]; N64cGuestPtr allocatedEvents; } ;
#else
#line 439
struct CompressedSequenceEventQueueHead{ char pad0[0x8]; struct CompressedSequenceEventNode*allocatedEvents; } ;
#endif
#line 440
typedef struct CompressedSequenceEventNode CompressedSequenceEventNode;
struct CompressedSequenceAllocatedEventsView;
#if __SIZEOF_POINTER__ > 4
struct CompressedSequenceAllocatedEventsView{ unsigned char padding[80]; N64cGuestPtr link; } ;
#else
#line 442
struct CompressedSequenceAllocatedEventsView{ unsigned char padding[80]; struct CompressedSequenceEventNode*link; } ;
#endif
#line 443
typedef struct InitParams InitParams;
extern float g_compressedSecondsToTicksMicrosecondScale;
struct DecodeResult;
struct DecodeResult{ s16 type; u8 pad2[6]; u8 status; u8 first_data; u8 second_data; u8 extra1; u32 extra2; } ;
typedef struct CompressedSequenceAllocatedEventsView CompressedSequenceAllocatedEventsView;
extern float g_compressedTicksToSecondsMicrosecondScale;
#if __SIZEOF_POINTER__ > 4
struct CompressedSequenceEventLink{ N64cGuestPtr link; } ;
#else
#line 449
struct CompressedSequenceEventLink{ struct CompressedSequenceEventNode*link; } ;
#endif
#line 450
extern float g_compressedSequenceQuarterNoteUnit;
struct CompressedSequenceMetaEvent{ s16 type; u8 pad2[6]; u8 status; u8 metaType; u8 padA; u8 tempoHigh; u8 tempoMid; u8 tempoLow; u8 padE[2]; } ;
extern double g_compressedSecondsToTicksTempoUnsignedBias;
typedef struct DecodeResult DecodeResult;
extern double g_compressedSecondsToTicksDivisionUnsignedBias;
struct CompressedSequenceTempoAndQueueView{ char pad0[0x24]; s32 uspt; char pad24[0x48-0x24-sizeof(s32)]; char evtq; } ;
extern s32 __alCSeqNextDelta(ALCSeq*seq, s32*result);
struct ALCSeq_s;
s32 __alCSeqGetTrackEvent(struct ALCSeq_s*state, u32 index, struct DecodeResult*result);
u8 __getTrackByte(struct ALCSeq_s*seq, u32 track);
s32 __readVarLen(struct ALCSeq_s*seq, s32 track);
extern void __initChanState(void*);
extern void Seqplayer_ReleaseSequenceVoice(ALSeqPlayer*voicePool, void*voice);
void __CSPHandleMIDIMsg(void*object, ALEvent*message);
extern void __assert(const char*exp, const char*filename, s32 line);
#ifndef LIBAUDIO_HIDE_g_audioGlobals
#if __SIZEOF_POINTER__ > 4
extern N64cGuestPtr g_audioGlobals;
#else
#line 870
extern GUEST_PTR_FIELD(void *) g_audioGlobals;
#define g_audioGlobals STORAGE_VIEW(g_audioGlobals, ALGlobals*)
#endif
#endif
struct ListLink;
struct ALVoiceState_s*__mapVoice(ALSeqPlayer*sequencePlayer, u8 noteKey, u8 noteVelocity, u8 midiChannel);
extern void _handleEvent(ALSndPlayer*sndp, union ALSndpEvent*event);
extern s32 _sndpVoiceHandler(void*node);
extern s32 readVarLen(ALSeq*);
extern const float g_sequenceMicrosecondScale;
extern s32 readVarLen(struct ALSeq_s*sequence);
extern void init_lpfilter(AudioLowPassFilter*lp);
#ifndef LIBAUDIO_HIDE_alFilterNew
extern void alFilterNew(void*filterStorage, void*handler, void*setParam, int filterType);
#endif
void alEnvmixerNew(struct ALEnvMixer*envelopeMixer, ALHeap*heap);
void alFxNew(struct ALFx*r, ALSynConfig*c, ALHeap*hp);
void alResampleNew(struct ALResampler_s*resampler, s32 heap);
struct AudioStartVoiceUpdate;
typedef struct AudioStartVoiceUpdate AudioStartVoiceUpdate;
struct AudioVolumeControlUpdate;
typedef struct AudioVolumeControlUpdate AudioVolumeControlUpdate;
struct AudioVoicePriorityView;
struct AudioVoicePriorityView{ char pad0[0x16]; unsigned short priority; } ;
struct ALStartParamAlt;
#if __SIZEOF_POINTER__ > 4
struct ALStartParamAlt{ N64cGuestPtr next; s32 delta; s16 type; s16 unity; f32 pitch; s16 volume; u8 pan; u8 fxMix; s32 samples; N64cGuestPtr wave; } ;
#else
#line 489
struct ALStartParamAlt{ struct ALParam_s*next; s32 delta; s16 type; s16 unity; f32 pitch; s16 volume; u8 pan; u8 fxMix; s32 samples; void*wave; } ;
#endif
#line 490
typedef struct ALStartParamAlt ALStartParamAlt;
typedef struct AudioVoicePriorityView AudioVoicePriorityView;
struct AudioStartVoiceUpdate{ s32 next; s32 delta; s16 type; u16 unity; s32 wave; } ;
struct AudioVolumeControlUpdate{ s32 next; char pad0[0x4-0x0-sizeof(s32)]; s32 delta; char pad4[0x8-0x4-sizeof(s32)]; s16 type; char pad8[0xC-0x8-sizeof(s16)]; s32 volume; char padC[0x10-0xC-sizeof(s32)]; s32 samples; } ;
struct ALEnvMixer4C{ char pad[0x4C]; } ;
#if __SIZEOF_POINTER__ > 4
struct PVoice_s{ ListLink node; N64cGuestPtr vvoice; N64cGuestPtr channelKnob; ALLoadFilter decoder; ALResampler resampler; ALEnvMixer4C envmixer; s32 offset; } ;
#else
#line 495
struct PVoice_s{ ListLink node; struct Opaque_ALVoice_s*vvoice; ALFilter_s14*channelKnob; ALLoadFilter decoder; ALResampler resampler; ALEnvMixer4C envmixer; s32 offset; } ;
#endif
#line 496
extern void*__allocParam(void);
extern void __freeParam(void*parameterStorage);
extern void _freePVoice(s32 synthesizer, s32 listLink);
extern s32 _timeToSamples(ALSynth*synth, s32 microseconds);
extern const char s_audioEnvText[];
extern void*_filterBuffer(void*audioLowPassFilter, s32 dmemBuffer, s32 sampleCount, void*awords);
extern f32 _getDelta(ALDelay28*d, s32 count);
extern Acmd*_loadBuffer(ALFx*, s16*, s32, s32, Acmd*);
extern const double g_reverbDelayFloatConversionBias;
extern const float g_reverbGainLengthScale;
#if __SIZEOF_POINTER__ > 4
struct EffectFilterState{ ALFilter_s14 filter; N64cGuestPtr base; N64cGuestPtr input; u32 length; N64cGuestPtr delay; u8 section_count; N64cGuestPtr paramHdl; } ;
#else
#line 506
struct EffectFilterState{ ALFilter_s14 filter; s16*base; s16*input; u32 length; struct ALDelayAudioSetEffectParameter*delay; u8 section_count; void*paramHdl; } ;
#endif
#line 507
extern const unsigned char g_audioResamplerSourceText[];
extern int alFxParam(int*filter, int paramId, int param);
#if __SIZEOF_POINTER__ > 4
struct CallbackStateC{ unsigned char padding_0[8]; N64cGuestPtr callback; } ;
#else
#line 509
struct CallbackStateC{ unsigned char padding_0[8]; void(*callback)(void*, s32, s32); } ;
#endif
#line 510
struct AudioReverbParameterStateView{ char pad0[0x18]; s32 ratio; char pad18[0x1C-0x18-sizeof(s32)]; s32 upitch; char pad1C[0x20-0x1C-sizeof(s32)]; s32 delta; char pad20[0x24-0x20-sizeof(s32)]; s32 first; char pad24[0x30-0x24-sizeof(s32)]; s32 motion; } ;
extern char g_sequencePlayerAssertText[];
extern const char g_audioSeqplayerText[18];
extern void Seqplayer_HandleSequenceMidiEvent(ALSeqPlayer*, ALEvent*);
extern void __handleMetaMsg(ALSeqPlayer*, ALEvent*);
#ifndef LIBAUDIO_HIDE___alSeqNextDelta
extern int __alSeqNextDelta(struct ALSeq_s*, s32*);
#endif
#ifndef LIBAUDIO_HIDE_postNextSeqEvent
#if __SIZEOF_POINTER__ > 4
static inline void postNextSeqEvent(ALSeqPlayer*seqp){ ALEvent evt; s32 deltaTicks; struct ALSeq_s*seq=GUEST_GET(seqp->target, struct ALSeq_s*); if((seqp->state!=1)||(seq==0))return; if(!__alSeqNextDelta(seq, &deltaTicks))return; if(seqp->loopCount){ if(alSeqGetTicks(seq)+deltaTicks>=GUEST_GET(seqp->loopEnd, ALSeqMarker*)->curTicks){ alSeqSetLoc(seq, GUEST_GET(seqp->loopStart, ALSeqMarker*)); if(seqp->loopCount!=-1)seqp->loopCount--; } } __builtin_memset(&evt, 0, sizeof(evt)); evt.type=0; alEvtqPostEvent(&seqp->evtq, &evt, deltaTicks*seqp->uspt); }
#else
#line 519
static inline void postNextSeqEvent(ALSeqPlayer*seqp){ ALEvent evt; s32 deltaTicks; struct ALSeq_s*seq=seqp->target; if((seqp->state!=1)||(seq==0))return; if(!__alSeqNextDelta(seq, &deltaTicks))return; if(seqp->loopCount){ if(alSeqGetTicks(seq)+deltaTicks>=seqp->loopEnd->curTicks){ alSeqSetLoc(seq, seqp->loopStart); if(seqp->loopCount!=-1)seqp->loopCount--; } } __builtin_memset(&evt, 0, sizeof(evt)); evt.type=0; alEvtqPostEvent(&seqp->evtq, &evt, deltaTicks*seqp->uspt); }
#endif
#line 520
#endif
s32 alResampleParam(void*resampler, s32 parameterId, s32 parameterValue);
typedef struct ALSave_u1{ ALFilter_u1 filter; s32 dramout; s32 first; } ALSave_u1;
extern void __postNextSeqEvent(void*seqPlayer);
s32 _DivS32ByF32(s32 val, f32 div);
extern const f32 g_soundPlayerMinPitch;
extern const char g_soundPlayerAssertText[];
extern const char g_audioSndplayerSourceText[];
struct AudioPhysicalVoiceStealView;
typedef struct AudioPhysicalVoiceStealView AudioPhysicalVoiceStealView;
struct AudioFreeVoiceUpdateView;
typedef struct AudioFreeVoiceUpdateView AudioFreeVoiceUpdateView;
struct AudioVoiceAllocationUpdate;
typedef struct AudioVoiceAllocationUpdate AudioVoiceAllocationUpdate;
struct AudioIntegerControlUpdate;
typedef struct AudioIntegerControlUpdate AudioIntegerControlUpdate;
#if __SIZEOF_POINTER__ > 4
struct AudioFreeVoiceUpdateView{ char pad0[0x4]; s32 delta; char pad4[0x8-0x4-sizeof(s32)]; s16 type; char pad8[0xC-0x8-sizeof(s16)]; N64cGuestPtr pvoice; } ;
#else
#line 536
struct AudioFreeVoiceUpdateView{ char pad0[0x4]; s32 delta; char pad4[0x8-0x4-sizeof(s32)]; s16 type; char pad8[0xC-0x8-sizeof(s16)]; void*pvoice; } ;
#endif
#line 537
struct AudioPitchControlUpdate;
typedef struct AudioPitchControlUpdate AudioPitchControlUpdate;
struct AudioAllocatedPhysicalVoiceView;
typedef struct AudioAllocatedPhysicalVoiceView AudioAllocatedPhysicalVoiceView;
#if __SIZEOF_POINTER__ > 4
struct AudioVoiceAllocationUpdate{ N64cGuestPtr next; s32 delta; s16 type; union{ f32 f; s32 i; } data; union{ f32 f; s32 i; } moredata; } ;
#else
#line 541
struct AudioVoiceAllocationUpdate{ struct AudioVoiceAllocationUpdate*next; s32 delta; s16 type; union{ f32 f; s32 i; } data; union{ f32 f; s32 i; } moredata; } ;
#endif
#line 542
struct SoundPlayerEventStateView;
struct SoundPlayerEventStateView{ u8 padding000[0x14]; ALEventQueue events; u8 padding028[0x14]; s32 frameSampleCount; s32 eventTime; } ;
struct AudioIntegerControlUpdate{ s32 next; char pad0[0x4-0x0-sizeof(s32)]; s32 delta; char pad4[0x8-0x4-sizeof(s32)]; s16 type; char pad8[0xC-0x8-sizeof(s16)]; s32 value; } ;
struct Limit;
#if __SIZEOF_POINTER__ > 4
struct AudioPhysicalVoiceStealView{ N64cGuestPtr next; char pad4[4]; N64cGuestPtr vvoice; char padC[0xCC]; s32 offset; } ;
#else
#line 546
struct AudioPhysicalVoiceStealView{ struct AudioPhysicalVoiceStealView*next; char pad4[4]; struct Limit*vvoice; char padC[0xCC]; s32 offset; } ;
#endif
#line 547
struct AudioPitchControlUpdate{ s32 next; char pad0[0x4-0x0-sizeof(s32)]; s32 delta; char pad4[0x8-0x4-sizeof(s32)]; s16 type; char pad8[0xC-0x8-sizeof(s16)]; f32 pitch; } ;
typedef struct SoundPlayerEventStateView SoundPlayerEventStateView;
struct Limit{ char pad[0x16]; s16 limit; } ;
s32 _allocatePVoice(void*synth, void**selectedVoice, s16 requestedPriority);
#ifndef LIBAUDIO_HIDE_alLoadParam
extern s32 alLoadParam(void*, s32, struct ALWaveTable_s*);
#endif
#ifndef LIBAUDIO_HIDE_alEnvmixerParam
extern s32 alEnvmixerParam(void*, s32, void*);
#endif
extern s32 __nextSampleTime(ALSynth4C*drvr, ALPlayer_s14**client);
extern const char s_audioSynthesizerText[];
#ifndef LIBAUDIO_HIDE_alSaveParam
s32 alSaveParam(struct ALSave*saveFilter, s32 parameterId, struct ALFilter_s14*parameterValue);
#endif
#if __SIZEOF_POINTER__ > 4
struct CompressedSequenceCursorView{ unsigned char padding[24]; N64cGuestPtr value; } ;
#else
#line 562
struct CompressedSequenceCursorView{ unsigned char padding[24]; void*value; } ;
#endif
#line 563
struct CompressedSequenceByteView{ u8 value; } ;
typedef char libaudio_mips_layout_AudioLowPassFilter_coefficients[GUEST_LAYOUT(__builtin_offsetof(AudioLowPassFilter, coefficients) == 8 && sizeof(AudioLowPassFilter) == 48) ? 1 : -1];
typedef char libaudio_mips_layout_AudioLowPassFilter_state[GUEST_LAYOUT(__builtin_offsetof(AudioLowPassFilter, state) == 40 && sizeof(AudioLowPassFilter) == 48) ? 1 : -1];
#endif
