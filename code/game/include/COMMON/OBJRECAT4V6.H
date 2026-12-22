#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OBJRECAT4V6_H
#define COMMON_OBJRECAT4V6_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
extern f32 g_initialVoiceUnitScale;

extern float g_spatialSoundRangeSquared;



struct VoiceRecordHolder;









struct VoiceKeyTable;


struct VoiceRecordHolder;
typedef struct VoiceRecordHolder VoiceRecordHolder;






extern int g_peakActiveVoiceCount;

struct IntegerStateB4;






struct VoiceKeyPairTable;


extern float g_distancePitchRestFactor;

struct VoiceKeyTable;
typedef struct VoiceKeyTable VoiceKeyTable;




struct Slots;
struct Slots {
    char pad0[0x60];
    s16 ids[16];
};



extern float g_voicePlaybackTimeThreshold;

struct Slots;
typedef struct Slots Slots;

/* A voice waiting in the context queue; the queue head is a sentinel node inside the context. */


struct ViewChannelUpdateVoicePlayback;



extern float g_voiceAttenuationOutputScale;

struct AudioVoiceControlSlotView;
struct AudioVoiceControlSlotView {
    s32 index;
    s32 state;
    s32 used;
    s32 releaseMarker;
    s32 key;
    char pad14[0x24];
    s16 priority;
    s16 channel;
    char pad3C[0x14];
    s32 flag;
    char pad2[0x50];
    s32 mask;
    s32 value;
    s32 active;
    void *owner;
#line 231
    s32 releaseMarkerB;
    char padB8[0x14];
};

extern float g_voiceDistanceAttenuationConstants[2];


struct AudioVoiceControlSlotView;
typedef struct AudioVoiceControlSlotView AudioVoiceControlSlotView;

struct AudioVoiceFlagsPoolView;
struct AudioVoiceFlagsPoolView {
    void *header;
#line 244
    AudioVoiceControlSlotView slots[17];
};










struct VoiceSecondaryKeyTable;
typedef struct VoiceSecondaryKeyTable VoiceSecondaryKeyTable;


struct VoiceStopKeyTable;

struct VoiceSecondaryKeyTable;

extern float g_distancePitchInitialFactor;



struct AudioVoiceFlagsPoolView;
typedef struct AudioVoiceFlagsPoolView AudioVoiceFlagsPoolView;

extern float g_voicePitchTableBase;


struct Emitter;

extern float g_voicePoolInitialUnitScale;


struct VoiceStopKeyTable;
typedef struct VoiceStopKeyTable VoiceStopKeyTable;


struct IntegerStateB4;
typedef struct IntegerStateB4 IntegerStateB4;


struct ViewChannelUpdateVoicePlayback;
typedef struct ViewChannelUpdateVoicePlayback ViewChannelUpdateVoicePlayback;

extern float g_distancePitchFactorBounds[2];

struct Emitter;
typedef struct Emitter Emitter;


struct VoiceKeyPairTable;
typedef struct VoiceKeyPairTable VoiceKeyPairTable;

#if defined(__has_include)
#endif
#endif
