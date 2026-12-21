#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_RECORD_H
#define COMMON_RECORD_H
#include "TYPES.H"
#include "COMMON/FRUSTUM.H"
struct Tree;



extern uintptr_t g_frameHeapLowCursor;






struct RecordENGCreateNumericWidget;
typedef struct RecordENGCreateNumericWidget RecordENGCreateNumericWidget;

extern uintptr_t g_frameHeapLowMarks[16];


extern int g_uiFrameCounter;

struct RecordENGCreateNumericWidget;
struct RecordENGCreateNumericWidget {
    s32 words_00[3];
    s16 replacedMarker;
    s16 classId;
    s32 words_10[7];
    s32 fields_2C[5];
    s32 reservedWord;
    void *childWidget;
#line 33
    s32 repeatCount;
    s32 maximumValue;
    s32 minimumValue;
    s32 wrapEnabled;
    s32 value;
    s32 stepState;
    s32 valueText[3];
};








extern const char g_numericWidgetValueFormat[];
#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
