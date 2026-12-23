#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_ANIMATION_H
#define COMMON_ANIMATION_H
#include "TYPES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
struct FlickerUpdateState;
struct FlickerUpdateState {
    char header[__builtin_offsetof(struct Element, defaultFocus)];
    s32 flickering;
    s32 entryCount;
    s32 entryValues[5];
    s32 entryHoldCounts[5];
    s32 entryIndex;
    void *target;
#line 18
    s32 timer;
    s32 restoreValue;
    s32 armed;
};


struct ResourceSmpFlickerCreateFlickerWidget;

extern float g_fadeWidgetInitialScale;

struct FrameSequence;



extern float g_fadeWidgetInitialProgress;

struct FrameSequence;

struct Triple;

struct FlickerUpdateState;
typedef struct FlickerUpdateState FlickerUpdateState;


extern f32 g_fadeProgressRetreatStep;
extern f32 g_fadeProgressHorizontalMaximum;
extern f32 g_fadeProgressHorizontalAdvanceStep;
#if defined(__has_include)
#endif
#endif
