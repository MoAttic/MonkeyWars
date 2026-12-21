#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_ALBANK_S_H
#define COMMON_ALBANK_S_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
struct ALBank_s;
typedef struct ALBank_s ALBank_s;
/* Relocated bank-file header read by the sound context initializer. */
typedef struct ALBankFile {
    s16 revision;
    s16 bankCount;
    void *bankArray[1];
#line 12
} ALBankFile;


struct ALKeyMap;
struct ALKeyMap {
    u8 velocityMin;
    u8 velocityMax;
    u8 keyMin;
    u8 keyMax;
    u8 keyBase;
    s8 detune;
};

struct ALVoiceState;








struct ALInstrument;
typedef struct ALInstrument ALInstrument;

struct ALSound_s;
typedef struct ALSound_s ALSound_s;

struct ALKeyMap;
typedef struct ALKeyMap ALKeyMap;

struct ALEnvelope;
struct ALEnvelope {
    s32 attackTime;
    s32 decayTime;
    s32 releaseTime;
    u8 attackVolume;
    u8 decayVolume;
};

struct ALEnvelope;
typedef struct ALEnvelope ALEnvelope;

struct ALSound_s;
struct ALSound_s {
    void *envelope;
#line 58
    void *keyMap;
#line 59
    void *wavetable;
#line 60
    u8 samplePan;
    u8 sampleVolume;
    u8 flags;
};

struct ALInstrument;
struct ALInstrument {
    u8 volume;
    u8 pan;
    u8 priority;
    u8 flags;
    u8 tremType;
    u8 tremRate;
    u8 tremDepth;
    u8 tremDelay;
    u8 vibType;
    u8 vibRate;
    u8 vibDepth;
    u8 vibDelay;
    s16 bendRange;
    s16 soundCount;
    void *soundArray[1];
#line 82
};

struct ALChanState;
struct ALChanState {
    void *instrument;
#line 87
    s16 bendRange;
    u8 fxId;
    u8 pan;
    u8 priority;
    u8 vol;
    u8 fxmix;
    u8 sustain;
    f32 pitchBend;
};


struct ALSeqPlayer;
typedef struct ALSeqPlayer ALSeqPlayer;




struct SequencePlayerEventView;
typedef struct SequencePlayerEventView SequencePlayerEventView;

struct ALSeqPlayer;



struct ALSeqPlayer;


struct ALBank_s;
struct ALBank_s {
    s16 instCount;
    u8 flags;
    u8 pad;
    s32 sampleRate;
    void *percussion;
#line 121
    void *instArray[1];
#line 122
};

struct ALVoiceState;
typedef struct ALVoiceState ALVoiceState;

struct ALSeqPlayer;

struct SeqplayerVoicePool;
typedef struct SeqplayerVoicePool SeqplayerVoicePool;

extern void rw_audio_heap_init(void *heap, u8 *base, s32 byteCount);

typedef signed int ( *Lane_ALOscUpdate)(void *, float *);


struct SeqplayerVoicePool;
struct SeqplayerVoicePool {
    char pad[0x64];
    void *head;
#line 141
    void *tail;
#line 142
    void *free;
#line 143
};



extern float g_sequenceInitialPitchBend;

struct ALVoice_s;




struct ALVoiceState;
struct ALVoiceState {
    void *next;
#line 157
    ALVoice_s voice;
    void *sound;
#line 159
    s32 envEndTime;
    f32 pitch;
    f32 vibrato;
    u8 envGain;
    u8 channel;
    u8 key;
    u8 velocity;
    u8 envPhase;
    u8 phase;
    u8 tremelo;
    u8 flags;
};

struct ALOscEvent;
struct ALVoiceState;



struct SeqplayerVoiceEvent;
struct SeqplayerVoiceEvent {
    s16 type;
    s16 pad;
    void *object;
#line 182
    s32 unused;
};


struct ALVoiceState;



struct ALVoiceState;

typedef signed int ( *Lane_ALOscInit)(void * *, float *, unsigned char, unsigned char, unsigned char, unsigned char);



struct SeqplayerVoiceEvent;
typedef struct SeqplayerVoiceEvent SeqplayerVoiceEvent;


typedef void ( *Lane_ALOscStop)(void *);





struct ALSeqPlayer;
struct ALVoiceState;


struct ALSound;
struct ALSound {
    void *envelope;
#line 213
    void *keyMap;
#line 214
    void *wavetable;
#line 215
    u8 samplePan;
    u8 sampleVolume;
    u8 flags;
};
struct ALSound;
struct ALVoiceState;


struct SequencePlayerEventView;
struct SequencePlayerEventView {
    char pad0[0x18];
    u32 sequence;
    char pad18[8];
#line 228
    s32 microsecondsPerTick;
    char pad24[0x2C - 0x24 - sizeof(s32)];
    s32 state;
    char pad2C[0x48 - 0x2C - sizeof(s32)];
    char eventQueue;
    char pad48[0x7C - 0x48 - sizeof(char)];
    u32 loopStart;
    char pad7C[0];
    u32 loopEnd;
    char pad80[0];
#line 238
    s32 loopCount;
};


typedef int ALMicroTime;

struct ALChanState;
typedef struct ALChanState ALChanState;

struct ALNoteEvent;

struct ALOscEvent;

struct ALVolumeEvent;

struct ALNoteEvent;
struct ALVoice_s;


struct ALEvent;

struct ALSeqPlayer;
struct ALSeqPlayer {
    ALPlayer_s node;
    void *drvr;
#line 263
    void *target;
#line 264
    ALMicroTime curTime;
    void *bank;
#line 266
    s32 uspt;
    s32 nextDelta;
    s32 state;
    u16 chanMask;
    s16 vol;
    u8 maxChannels;
    u8 debugFlags;
    ALEvent nextEvent;
    ALEventQueue evtq;
    ALMicroTime frameTime;
    void *chanState;
#line 277
    void *vAllocHead;
#line 278
    void *vAllocTail;
#line 279
    void *vFreeList;
#line 280
    void *initOsc;
#line 281
    void *updateOsc;
#line 282
    void *stopOsc;
#line 283
};
















extern float g_sequenceChannelInitialOscillatorValue;


#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
