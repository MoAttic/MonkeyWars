#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_ALDELAY28_H
#define COMMON_ALDELAY28_H
#include "COMMON/AUDIO_CALLBACKS.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
extern float g_matrixFixedToFloatScale;

struct ALDelay28;
typedef struct ALDelay28 ALDelay28;

struct CallbackStateC;



struct ALResampler_s28;
struct ALResampler_s28 {
    ALFilter_s14 filter;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr state;
#else
#line 19
    void *state;
#endif
#line 20
    f32 ratio;
    s32 upitch;
    f32 delta;
    s32 first;
};

struct ALFilter_s14_2;
typedef struct ALFilter_s14_2 ALFilter_s14_2;

struct ALFilter_s14_2;
struct ALFilter_s14_2 {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr source;
#else
#line 31
    struct ALFilter_s14_2 *source;
#endif
#line 32
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr handler;
#else
#line 32
    ALCmdHandler handler;
#endif
#line 33
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr setParam;
#else
#line 33
    void *setParam;
#endif
#line 34
    s16 inp;
    s16 outp;
    s32 type;
};

struct ALResampler_s;
struct ALResampler_s {
    ALFilter_s14_2 filter;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr state;
#else
#line 42
    void *state;
#endif
#line 43
    f32 ratio;
    s32 upitch;
    f32 delta;
    s32 first;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr ctrlList;
#else
#line 47
    void *ctrlList;
#endif
#line 48
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr ctrlTail;
#else
#line 48
    void *ctrlTail;
#endif
#line 49
    s32 motion;
};



struct ALResampler_s28;
typedef struct ALResampler_s28 ALResampler_s28;

struct ALDelay28;
struct ALDelay28 {
    u32 input;
    u32 output;
    s16 ffcoef;
    s16 fbcoef;
    s16 gain;
    f32 rsinc;
    f32 rsval;
    s32 rsdelta;
    f32 rsgain;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr lp;
#else
#line 68
    void *lp;
#endif
#line 69
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr rs;
#else
#line 69
    ALResampler_s28 *rs;
#endif
#line 70
};


struct ALResampler_s;
typedef struct ALResampler_s ALResampler_s;

struct AudioReverbParameterStateView;
typedef struct AudioReverbParameterStateView AudioReverbParameterStateView;

struct ALFx;
typedef struct ALFx ALFx;





extern float g_audioResamplerInverseFixedPointUnit;

extern float g_matrixIdentityUnitValue;


extern float g_matrixFloatIdentityUnitValue;

extern float g_matrixFloatToFixedScale;

struct AudioReverbParameterStateView;


struct CallbackStateC;
typedef struct CallbackStateC CallbackStateC;

struct ALFx;
struct ALFx {
    ALFilter_s14 filter;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr base;
#else
#line 104
    s16 *base;
#endif
#line 105
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr input;
#else
#line 105
    s16 *input;
#endif
#line 106
    u32 length;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr delay;
#else
#line 107
    ALDelay28 *delay;
#endif
#line 108
    u8 section_count;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr paramHdl;
#else
#line 109
    void *paramHdl;
#endif
#line 110
};

extern float g_audioResamplerMaximumRatio;

typedef struct ALFilter_u1 {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr source;
#else
#line 115
    struct ALFilter_u1 *source;
#endif
#line 116
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr handler;
#else
#line 116
    ALCmdHandler handler;
#endif
#line 117
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr setParam;
#else
#line 117
    void *setParam;
#endif
#line 118
    s16 inp;
    s16 outp;
    s32 type;
} ALFilter_u1;
extern char g_audioSaveAssertConditionText[];
extern char g_audioSaveText[];
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_ALDELAY28_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_ALDELAY28_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
