#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_ALAUXBUS_S_H
#define COMMON_ALAUXBUS_S_H
#include "COMMON/AUDIO_CALLBACKS.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
struct ALAuxBus_s;
typedef struct ALAuxBus_s ALAuxBus_s;

struct ALLoadFilter;
typedef struct ALLoadFilter ALLoadFilter;

struct ALParam_s1C;
struct ALParam_s1C {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 14
    struct ALParam_s1C *next;
#endif
#line 15
    s32 delta;
    s16 type;
    s32 data;
    s32 moredata;
    s32 stillmoredata;
    s32 yetstillmoredata;
};

extern void alSynStopVoice(struct AudioSynthParamSamplesView *synth, void *voice);

struct ALResampler;
typedef struct ALResampler ALResampler;

struct ALParam_s1C;
typedef struct ALParam_s1C ALParam_s1C;

struct ALLoadFilter;
struct ALLoadFilter {
    char pad[0x48];
};

struct ALFilter_sC;
struct ALFilter_sC {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr source;
#else
#line 38
    struct ALFilter_sC *source;
#endif
#line 39
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr handler;
#else
#line 39
    ALCmdHandler handler;
#endif
#line 40
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr setParam;
#else
#line 40
    ALSetParam setParam;
#endif
#line 41
};

struct ALFilter_sC;
typedef struct ALFilter_sC ALFilter_sC;

struct ALSynth4C;
struct ALSynth4C {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr head;
#else
#line 48
    ALPlayer_s14 *head;
#endif
#line 49
    ListLink pFreeList;
    ListLink pAllocList;
    ListLink pLameList;
    s32 paramSamples;
    s32 curSamples;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr dma;
#else
#line 54
    void *dma;
#endif
#line 55
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr heap;
#else
#line 55
    void *heap;
#endif
#line 56
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr paramList;
#else
#line 56
    void *paramList;
#endif
#line 57
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr mainBus;
#else
#line 57
    void *mainBus;
#endif
#line 58
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr auxBus;
#else
#line 58
    void *auxBus;
#endif
#line 59
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr outputFilter;
#else
#line 59
    ALFilter_sC *outputFilter;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sources;
#else
#line 78
    ALFilter_s14 **sources;
#endif
#line 79
    char fx[0x4C - 0x20];
};

struct ALResampler;
struct ALResampler {
    char pad[0x34];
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sources;
#else
#line 100
    ALFilter_s14 **sources;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr dmaproc;
#else
#line 113
    void *dmaproc;
#endif
#line 114
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr heap;
#else
#line 114
    ALHeap *heap;
#endif
#line 115
    s32 outputRate;
    u8 fxType;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr params;
#else
#line 117
    s32 *params;
#endif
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

struct AudioStopVoiceUpdate;
typedef struct AudioStopVoiceUpdate AudioStopVoiceUpdate;


struct AudioStopVoiceUpdate;
struct AudioStopVoiceUpdate {
    s32 next;
    char pad0[0x4 - 0x0 - sizeof(s32)];
    s32 delta;
    char pad4[0x8 - 0x4 - sizeof(s32)];
    s16 type;
};

struct ALGlobals;
typedef struct ALGlobals ALGlobals;

struct ALSynth;

struct ALSave;
struct ALSave {
    ALFilter_s14 filter;
    s32 dramout;
    s32 first;
};
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_ALAUXBUS_S_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_ALAUXBUS_S_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
