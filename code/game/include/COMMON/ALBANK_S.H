#include "PORT/GUEST_LAYOUT.H"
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr bankArray[1];
#else
#line 11
    ALBank_s *bankArray[1];
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr envelope;
#else
#line 57
    ALEnvelope *envelope;
#endif
#line 58
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr keyMap;
#else
#line 58
    ALKeyMap *keyMap;
#endif
#line 59
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr wavetable;
#else
#line 59
    void *wavetable;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr soundArray[1];
#else
#line 81
    ALSound_s *soundArray[1];
#endif
#line 82
};

struct ALChanState;
struct ALChanState {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr instrument;
#else
#line 86
    ALInstrument *instrument;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr percussion;
#else
#line 120
    ALInstrument *percussion;
#endif
#line 121
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr instArray[1];
#else
#line 121
    ALInstrument *instArray[1];
#endif
#line 122
};

struct ALVoiceState;
typedef struct ALVoiceState ALVoiceState;

struct ALSeqPlayer;

struct SeqplayerVoicePool;
typedef struct SeqplayerVoicePool SeqplayerVoicePool;

extern void alHeapInit(void *heap, u8 *base, s32 byteCount);

typedef signed int ( *Lane_ALOscUpdate)(void *, float *);


struct SeqplayerVoicePool;
struct SeqplayerVoicePool {
    char pad[0x64];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr head;
#else
#line 140
    NodeGskyActivateMessagePool *head;
#endif
#line 141
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr tail;
#else
#line 141
    NodeGskyActivateMessagePool *tail;
#endif
#line 142
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr free;
#else
#line 142
    NodeGskyActivateMessagePool *free;
#endif
#line 143
};



extern float g_sequenceInitialPitchBend;

struct ALVoice_s;




struct ALVoiceState;
struct ALVoiceState {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 156
    struct ALVoiceState *next;
#endif
#line 157
    ALVoice_s voice;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sound;
#else
#line 158
    ALSound_s *sound;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr object;
#else
#line 181
    void *object;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr envelope;
#else
#line 212
    void *envelope;
#endif
#line 213
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr keyMap;
#else
#line 213
    void *keyMap;
#endif
#line 214
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr wavetable;
#else
#line 214
    void *wavetable;
#endif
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
#if __SIZEOF_POINTER__ > 4
    u32 sequence;
    char pad18[8];
#else
#line 226
    void * sequence;
    char pad18[0x24 - 0x18 - sizeof(void*)];
#endif
#line 228
    s32 microsecondsPerTick;
    char pad24[0x2C - 0x24 - sizeof(s32)];
    s32 state;
    char pad2C[0x48 - 0x2C - sizeof(s32)];
    char eventQueue;
    char pad48[0x7C - 0x48 - sizeof(char)];
#if __SIZEOF_POINTER__ > 4
    u32 loopStart;
    char pad7C[0];
    u32 loopEnd;
    char pad80[0];
#else
#line 234
    void * loopStart;
    char pad7C[0x80 - 0x7C - sizeof(void*)];
    char * loopEnd;
    char pad80[0x84 - 0x80 - sizeof(char*)];
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr drvr;
#else
#line 262
    void *drvr;
#endif
#line 263
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr target;
#else
#line 263
    struct ALCSeq_s *target;
#endif
#line 264
    ALMicroTime curTime;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr bank;
#else
#line 265
    ALBank_s *bank;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr chanState;
#else
#line 276
    ALChanState *chanState;
#endif
#line 277
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr vAllocHead;
#else
#line 277
    ALVoiceState *vAllocHead;
#endif
#line 278
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr vAllocTail;
#else
#line 278
    ALVoiceState *vAllocTail;
#endif
#line 279
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr vFreeList;
#else
#line 279
    ALVoiceState *vFreeList;
#endif
#line 280
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr initOsc;
#else
#line 280
    Lane_ALOscInit initOsc;
#endif
#line 281
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr updateOsc;
#else
#line 281
    Lane_ALOscUpdate updateOsc;
#endif
#line 282
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr stopOsc;
#else
#line 282
    Lane_ALOscStop stopOsc;
#endif
#line 283
};
















extern float g_sequenceChannelInitialOscillatorValue;


/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_ALBANK_S_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_ALBANK_S_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
