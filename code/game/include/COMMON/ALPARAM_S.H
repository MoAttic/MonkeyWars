#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_ALPARAM_S_H
#define COMMON_ALPARAM_S_H
#include "TYPES.H"
struct ALParam_s;
typedef struct ALParam_s ALParam_s;


extern float g_audioEnvelopeRateScale;

extern float g_resamplerInitialRatio;

struct ALFilter_s;
typedef struct ALFilter_s ALFilter_s;

struct ALFilter_s;
struct ALFilter_s {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr source;
#else
#line 17
    struct ALFilter_s *source;
#endif
#line 18
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr handler;
#else
#line 18
    void *handler;
#endif
#line 19
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr setParam;
#else
#line 19
    s32 (*setParam)(void *, s32, void *);
#endif
#line 20
    s16 inp;
    s16 outp;
    s32 type;
};

/* Filter parameter / control-update types (libultra AL_FILTER_*). */
enum {
    AL_FILTER_FREE_VOICE = 0,
    AL_FILTER_SET_SOURCE = 1,
    AL_FILTER_ADD_SOURCE = 2,
    AL_FILTER_ADD_UPDATE = 3,
    AL_FILTER_RESET = 4,
    AL_FILTER_SET_WAVETABLE = 5,
    AL_FILTER_SET_DRAM = 6,
    AL_FILTER_SET_PITCH = 7,
    AL_FILTER_SET_UNITY_PITCH = 8,
    AL_FILTER_START = 9,
    AL_FILTER_SET_STATE = 10,
    AL_FILTER_SET_VOLUME = 11,
    AL_FILTER_SET_PAN = 12,
    AL_FILTER_START_VOICE_ALT = 13,
    AL_FILTER_START_VOICE = 14,
    AL_FILTER_STOP_VOICE = 15,
    AL_FILTER_SET_FXAMT = 16
};
struct ALParam_s;
struct ALParam_s {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 47
    struct ALParam_s *next;
#endif
#line 48
    s32 delta;
    s16 type;
    union {
        s32 i;
        f32 f;
#if __SIZEOF_POINTER__ > 4
        N64cGuestPtr p;
#else
#line 53
        void *p;
#endif
#line 54
    } data;
    union {
        s32 i;
        f32 f;
#if __SIZEOF_POINTER__ > 4
        N64cGuestPtr p;
#else
#line 58
        void *p;
#endif
#line 59
    } moredata;
};
/* AL_FILTER_START_VOICE update: optional unity pitch, then the wavetable to start. */
struct ALStartParam;
typedef struct ALStartParam ALStartParam;
struct ALStartParam {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 65
    struct ALParam_s *next;
#endif
#line 66
    s32 delta;
    s16 type;
    s16 unity;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr wave;
#else
#line 69
    void *wave;
#endif
#line 70
};
/* AL_FILTER_FREE_VOICE update: the physical voice to return to the synth driver. */
struct PVoice_s;
struct ALFreeParam;
typedef struct ALFreeParam ALFreeParam;
struct ALFreeParam {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 76
    struct ALParam_s *next;
#endif
#line 77
    s32 delta;
    s16 type;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr pvoice;
#else
#line 79
    struct PVoice_s *pvoice;
#endif
#line 80
};

struct ALEnvMixer;
struct ALFilter_s;
struct ALParam_s;
struct ALEnvMixer {
    ALFilter_s filter;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr state;
#else
#line 87
    void *state;
#endif
#line 88
    s16 pan;
    s16 volume;
    s16 cvolL;
    s16 cvolR;
    s16 dryamt;
    s16 wetamt;
    u16 lratl;
    s16 lratm;
    s16 ltgt;
    u16 rratl;
    s16 rratm;
    s16 rtgt;
    s32 delta;
    s32 segEnd;
    s32 first;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr ctrlList;
#else
#line 103
    struct ALParam_s *ctrlList;
#endif
#line 104
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr ctrlTail;
#else
#line 104
    struct ALParam_s *ctrlTail;
#endif
#line 105
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr sources;
#else
#line 105
    struct ALFilter_s **sources;
#endif
#line 106
    s32 motion;
};

typedef signed short AudioPoleFilterState[4];

struct AudioLowPassFilter;
struct AudioLowPassFilter {
    s16 cutoff;
    s16 gain;
#if __SIZEOF_POINTER__ > 4
    union __attribute__((packed, aligned(4))) {
        s16 taps[16];
        s64 alignment;
    } coefficients;
#else
#line 115
    union {
        s16 taps[16];
        s64 alignment;
    } coefficients;
#endif
#line 119
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr state;
#else
#line 119
    AudioPoleFilterState *state;
#endif
#line 120
    s32 first;
};

struct AudioLowPassFilter;
typedef struct AudioLowPassFilter AudioLowPassFilter;



struct LogTab;
typedef struct LogTab LogTab;

struct LogTab;
struct LogTab {
    f64 v[8];
};
#include "COMMON/AUDIO_ENVELOPE_INTERNAL.H"

struct ALEnvMixer;
typedef struct ALEnvMixer ALEnvMixer;


extern f64 frexp(f64 inputValue, s32 *exponentOut);

extern float g_audioEnvelopeFallbackRate;




/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_ALPARAM_S_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_ALPARAM_S_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
