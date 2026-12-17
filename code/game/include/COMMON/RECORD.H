#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_RECORD_H
#define COMMON_RECORD_H
#include "TYPES.H"
#include "COMMON/FRUSTUM.H"
struct Tree;



extern int g_frameHeapLowCursor;






struct RecordN64EngCreateNumericWidget;
typedef struct RecordN64EngCreateNumericWidget RecordN64EngCreateNumericWidget;

extern int g_frameHeapLowMarks[16];


extern int g_n64UiFrameCounter;

struct RecordN64EngCreateNumericWidget;
struct RecordN64EngCreateNumericWidget {
    s32 words_00[3];
    s16 replacedMarker;
    s16 classId;
    s32 words_10[7];
    s32 fields_2C[5];
    s32 reservedWord;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr childWidget;
#else
#line 32
    struct RecordN64EngCreateNumericWidget *childWidget;
#endif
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
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_RECORD_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_RECORD_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
