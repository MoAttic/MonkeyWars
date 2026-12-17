#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_OBJRECAT18V1_H
#define COMMON_OBJRECAT18V1_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"


struct SequenceTicksPerQuarterView;
typedef struct SequenceTicksPerQuarterView SequenceTicksPerQuarterView;


extern double g_sequenceTicksToSecondsUnsignedBias;

struct ALEndEvent;

struct ALTempoEvent;



struct ALEvent;




struct ALSeq_s;
typedef struct ALSeq_s ALSeq_s;


extern float g_sequenceQuarterNoteUnit;



struct ALSeqMarker;
struct ALSeqMarker {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr curPtr;
#else
#line 34
    u8 *curPtr;
#endif
#line 35
    s32 lastTicks;
    s32 curTicks;
    s16 lastStatus;
};


struct ALSeq_s;
struct ALSeq_s {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr base;
#else
#line 43
    u8 *base;
#endif
#line 44
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr trackStart;
#else
#line 44
    u8 *trackStart;
#endif
#line 45
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr curPtr;
#else
#line 45
    u8 *curPtr;
#endif
#line 46
    s32 lastTicks;
    s32 len;
    f32 qnpt;
    s16 division;
    s16 lastStatus;
};

struct ALSeqMarker;
typedef struct ALSeqMarker ALSeqMarker;



extern s16 read16(ALSeq_s *sequenceObject);
extern s32 read32(ALSeq_s *sequenceObject);

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_OBJRECAT18V1_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_OBJRECAT18V1_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
