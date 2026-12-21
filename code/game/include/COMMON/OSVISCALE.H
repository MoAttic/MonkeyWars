#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OSVISCALE_H
#define COMMON_OSVISCALE_H
#include "acmd.h"
#include "TYPES.H"

struct OSThread_s;
struct OSPiHandle_s;

typedef struct OSDevMgr OSDevMgr;
struct OSDevMgr {
    s32 active;
    void *thread;
#line 13
    void *cmdQueue;
#line 14
    void *evtQueue;
#line 15
    void *acsQueue;
#line 16
    void *dma;
#line 17
    void *edma;
#line 18
};


struct __OSViScale;
struct __OSViScale {
    f32 factor;
    u16 offset;
    u32 scale;
};

extern float g_videoScaleSignedConversionLimit;

struct ViModeContextView;
typedef struct ViModeContextView ViModeContextView;

struct OSMesgQueue;

struct VideoDeviceManager;
struct OSMesgQueue;
struct OSThread;
struct VideoDeviceManager {
    u32 active;
    void *thread;
#line 41
    void *cmdQueue;
#line 42
    void *evtQueue;
#line 43
    void *acsQueue;
#line 44
    void *dma;
#line 45
    void *edma;
#line 46
};




struct OSViCommonRegs;
struct OSViCommonRegs {
    u32 ctrl;
    u32 width;
    u32 burst;
    u32 vSync;
    u32 hSync;
    u32 leap;
    u32 hStart;
    u32 xScale;
    u32 vCurrent;
};

struct VideoContextEventView;
typedef struct VideoContextEventView VideoContextEventView;

extern double g_videoScaleUnsignedBias;


struct OSViFieldRegs;
typedef struct OSViFieldRegs OSViFieldRegs;

struct VideoContextEventView;

struct ViVerticalScaleView;
struct ViVerticalScaleView {
    u16 state;
    unsigned char padding_2[34];
    f32 yScaleFactor;
};


struct OSViMode;
struct ViModeContextView;
struct ViModeContextView {
    u16 state;
    u16 retraceCount;
    void *framep;
#line 89
    void *modep;
#line 90
    u32 control;
};



struct OSViCommonRegs;
typedef struct OSViCommonRegs OSViCommonRegs;

struct OSViFieldRegs;
struct OSViFieldRegs {
    u32 origin;
    u32 yScale;
    u32 vStart;
    u32 vBurst;
    u32 vIntr;
};

struct OSViMode {
    u8 type;
    OSViCommonRegs comRegs;
    OSViFieldRegs fldRegs[2];
};

struct ViVerticalScaleView;
typedef struct ViVerticalScaleView ViVerticalScaleView;


typedef struct OSViMode Modep;

struct OSViMode;
typedef struct OSViMode OSViMode;

struct __OSViScale;
typedef struct __OSViScale __OSViScale;

struct ViSwapContextView;
struct ViSwapContextView {
    u16 state;
    u16 retraceCount;
    void *framep;
#line 130
    void *modep;
#line 131
    u32 control;
    void *msgq;
#line 133
    void *msg;
#line 134
    __OSViScale x;
    __OSViScale y;
};

struct StateosViSetSpecialFeatures;
typedef struct StateosViSetSpecialFeatures StateosViSetSpecialFeatures;

struct StateosViSetSpecialFeatures;
struct StateosViSetSpecialFeatures {
    u16 status;
    u16 pad2;
    u32 word4;
    void *inner;
#line 147
    u32 flags;
};

struct VideoDeviceManager;
typedef struct VideoDeviceManager VideoDeviceManager;

struct ViSwapContextView;
typedef struct ViSwapContextView ViSwapContextView;
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
