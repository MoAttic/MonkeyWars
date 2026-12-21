#include "PORT/PTR_OPS.H"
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
    void *state;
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
    void *source;
#line 32
    void *handler;
#line 33
    void *setParam;
#line 34
    s16 inp;
    s16 outp;
    s32 type;
};

struct ALResampler_s;
struct ALResampler_s {
    ALFilter_s14_2 filter;
    void *state;
#line 43
    f32 ratio;
    s32 upitch;
    f32 delta;
    s32 first;
    void *ctrlList;
#line 48
    void *ctrlTail;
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
    void *lp;
#line 69
    void *rs;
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
    void *base;
#line 105
    void *input;
#line 106
    u32 length;
    void *delay;
#line 108
    u8 section_count;
    void *paramHdl;
#line 110
};

extern float g_audioResamplerMaximumRatio;

typedef struct ALFilter_u1 {
    void *source;
#line 116
    void *handler;
#line 117
    void *setParam;
#line 118
    s16 inp;
    s16 outp;
    s32 type;
} ALFilter_u1;
extern char g_audioSaveAssertConditionText[];
extern char g_audioSaveText[];
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
