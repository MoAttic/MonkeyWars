#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_ALAUXBUS_S_H
#define COMMON_ALAUXBUS_S_H
#include "COMMON/AUDIO_CALLBACKS.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
struct ALAuxBus_s;
typedef struct ALAuxBus_s ALAuxBus_s;


struct ALParam_s1C;
struct ALParam_s1C {
    void *next;
#line 15
    s32 delta;
    s16 type;
    s32 data;
    s32 moredata;
    s32 stillmoredata;
    s32 yetstillmoredata;
};

extern void alSynStopVoice(struct AudioSynthParamSamplesView *synth, void *voice);


struct ALParam_s1C;
typedef struct ALParam_s1C ALParam_s1C;


struct ALFilter_sC;
struct ALFilter_sC {
    void *source;
#line 39
    void *handler;
#line 40
    void *setParam;
#line 41
};

struct ALFilter_sC;
typedef struct ALFilter_sC ALFilter_sC;

struct ALSynth4C;
struct ALSynth4C {
    void *head;
#line 49
    ListLink pFreeList;
    ListLink pAllocList;
    ListLink pLameList;
    s32 paramSamples;
    s32 curSamples;
    void *dma;
#line 55
    void *heap;
#line 56
    void *paramList;
#line 57
    void *mainBus;
#line 58
    void *auxBus;
#line 59
    void *outputFilter;
#line 60
    s32 numPVoices;
    s32 maxAuxBusses;
    s32 outputRate;
    s32 maxOutSamples;
};

typedef void ( *SharedRecV12)(void *, signed int, void *);

struct ALEnvMixer4C;

struct ALSynth;
typedef struct ALSynth ALSynth;

struct ALAuxBus_s;
struct ALAuxBus_s {
    ALFilter_s14 filter;
    s32 sourceCount;
    s32 maxSources;
    void *sources;
#line 79
    char fx[0x4C - 0x20];
};


struct ALSynConfig;
typedef struct ALSynConfig ALSynConfig;

typedef void *( *ALDMANew)(void *);

struct ALSave;
typedef struct ALSave ALSave;

struct ALMainBus_s;
struct ALMainBus_s {
    ALFilter_s14 filter;
    s32 sourceCount;
    s32 maxSources;
    void *sources;
#line 101
};


struct ALSynth4C;
typedef struct ALSynth4C ALSynth4C;

struct ALSynConfig;
struct ALSynConfig {
    s32 maxVVoices;
    s32 maxPVoices;
    s32 maxUpdates;
    s32 maxFXbusses;
    void *dmaproc;
#line 114
    void *heap;
#line 115
    s32 outputRate;
    u8 fxType;
    void *params;
#line 118
};

struct ALGlobals;
struct ALGlobals {
    ALSynth4C drvr;
};

struct PVoice_s;
typedef struct PVoice_s PVoice_s;

struct ALEnvMixer4C;
typedef struct ALEnvMixer4C ALEnvMixer4C;

struct Opaque_ALVoice_s;
struct PVoice_s;

struct ALMainBus_s;
typedef struct ALMainBus_s ALMainBus_s;




struct ALGlobals;
typedef struct ALGlobals ALGlobals;

struct ALSynth;

struct ALSave;
struct ALSave {
    ALFilter_s14 filter;
    s32 dramout;
    s32 first;
};
#if defined(__has_include)
#endif
#endif
