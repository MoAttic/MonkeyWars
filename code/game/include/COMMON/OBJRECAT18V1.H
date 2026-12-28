#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_OBJRECAT18V1_H
#define COMMON_OBJRECAT18V1_H
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"


struct SequenceTicksPerQuarterView;
typedef struct SequenceTicksPerQuarterView SequenceTicksPerQuarterView;


struct ALEndEvent;

struct ALTempoEvent;


struct ALEvent;


struct ALSeq_s;
typedef struct ALSeq_s ALSeq_s;


struct ALSeqMarker;
struct ALSeqMarker {
    void *curPtr;
#line 35
    s32 lastTicks;
    s32 curTicks;
    s16 lastStatus;
};


struct ALSeq_s;
struct ALSeq_s {
    void *base;
#line 44
    void *trackStart;
#line 45
    void *curPtr;
#line 46
    s32 lastTicks;
    s32 len;
    f32 qnpt;
    s16 division;
    s16 lastStatus;
};

struct ALSeqMarker;
typedef struct ALSeqMarker ALSeqMarker;


#if defined(__has_include)
#endif
#endif
