#include "PORT/GUEST_LAYOUT.H"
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr thread;
#else
#line 12
    struct OSThread_s *thread;
#endif
#line 13
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr cmdQueue;
#else
#line 13
    OSMesgQueue *cmdQueue;
#endif
#line 14
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr evtQueue;
#else
#line 14
    OSMesgQueue *evtQueue;
#endif
#line 15
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr acsQueue;
#else
#line 15
    OSMesgQueue *acsQueue;
#endif
#line 16
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr dma;
#else
#line 16
    s32 (*dma)(s32, u32, void *, u32);
#endif
#line 17
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr edma;
#else
#line 17
    s32 (*edma)(struct OSPiHandle_s *, s32, u32, void *, u32);
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr thread;
#else
#line 40
    struct OSThread *thread;
#endif
#line 41
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr cmdQueue;
#else
#line 41
    struct OSMesgQueue *cmdQueue;
#endif
#line 42
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr evtQueue;
#else
#line 42
    struct OSMesgQueue *evtQueue;
#endif
#line 43
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr acsQueue;
#else
#line 43
    struct OSMesgQueue *acsQueue;
#endif
#line 44
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr dma;
#else
#line 44
    s32 (*dma)(s32, u32, void *, u32);
#endif
#line 45
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr edma;
#else
#line 45
    s32 (*edma)(void *, s32, u32, void *, u32);
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr framep;
#else
#line 88
    void *framep;
#endif
#line 89
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr modep;
#else
#line 89
    struct OSViMode *modep;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr framep;
#else
#line 129
    void *framep;
#endif
#line 130
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr modep;
#else
#line 130
    struct OSViMode *modep;
#endif
#line 131
    u32 control;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr msgq;
#else
#line 132
    void *msgq;
#endif
#line 133
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr msg;
#else
#line 133
    void *msg;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr inner;
#else
#line 146
    Awords *inner;
#endif
#line 147
    u32 flags;
};

struct VideoDeviceManager;
typedef struct VideoDeviceManager VideoDeviceManager;

struct ViSwapContextView;
typedef struct ViSwapContextView ViSwapContextView;
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_OSVISCALE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_OSVISCALE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
