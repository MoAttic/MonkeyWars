#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_COMPRESSED_SEQUENCE_AND_EVENT_VIEWS_H
#define COMMON_COMPRESSED_SEQUENCE_AND_EVENT_VIEWS_H
#include "TYPES.H"
#include "COMMON/ALBANK_S.H"
#include "COMMON/ITEMRECAT20V1.H"
struct CompressedSequenceMetaEvent;
typedef struct CompressedSequenceMetaEvent CompressedSequenceMetaEvent;

extern float g_compressedSecondsToTicksSignedLimit;







struct ALCSeq_s;
typedef struct ALCSeq_s ALCSeq_s;

struct ALCSeqMarker;
struct ALCSeqMarker {
    u32 validTracks;
    s32 lastTicks;
    u32 lastDeltaTicks;
    void *curLoc[16];
#line 26
    void *curBUPtr[16];
#line 27
    u8 curBULen[16];
    u8 lastStatus[16];
    u32 evtDeltaTicks[16];
};




struct ALCMidiHdr;
struct ALCMidiHdr {
    u32 trackOffset[16];
    u32 division;
};

extern double g_compressedTicksToSecondsDivisionUnsignedBias;


struct InitParams;
struct InitParams {
    s32 count38;
    s32 count1C;
    u8 kind;
    u8 debugFlags;
    u8 pad0A[2];
    void *context;
#line 52
    void *value10;
#line 53
    void *value14;
#line 54
    void *value18;
#line 55
};

extern double g_compressedTicksToSecondsTempoUnsignedBias;

struct CompressedSequenceTempoAndQueueView;
typedef struct CompressedSequenceTempoAndQueueView CompressedSequenceTempoAndQueueView;

struct CompressedSequenceEventQueueHead;
typedef struct CompressedSequenceEventQueueHead CompressedSequenceEventQueueHead;



struct CompressedSequenceEventLink;
typedef struct CompressedSequenceEventLink CompressedSequenceEventLink;

extern double g_compressedSequenceDivisionUnsignedBias;



struct ALCMidiHdr;
typedef struct ALCMidiHdr ALCMidiHdr;




struct CompressedSequenceEventNode;
struct CompressedSequenceEventNode {
    void *prev;
#line 83
    void *next;
#line 84
    s32 value;
    short type;
};

struct CompressedSequenceEventNode;
struct CompressedSequenceEventQueueHead;
struct CompressedSequenceEventQueueHead {
    char pad0[0x8];
    void *allocatedEvents;
#line 93
};

struct CompressedSequenceEventNode;
typedef struct CompressedSequenceEventNode CompressedSequenceEventNode;

struct CompressedSequenceAllocatedEventsView;
struct CompressedSequenceAllocatedEventsView {
    unsigned char padding[80];
    void *link;
#line 102
};





struct InitParams;
typedef struct InitParams InitParams;

extern float g_compressedSecondsToTicksMicrosecondScale;

struct DecodeResult;
struct DecodeResult {
    s16 type;
    u8 pad2[6];
    u8 status;
    u8 first_data;
    u8 second_data;
    u8 extra1;
    u32 extra2;
};



struct CompressedSequenceAllocatedEventsView;
typedef struct CompressedSequenceAllocatedEventsView CompressedSequenceAllocatedEventsView;

extern float g_compressedTicksToSecondsMicrosecondScale;


struct ALCMidiHdr;
struct ALCSeq_s;
struct ALCSeq_s {
    void *base;
#line 136
    u32 validTracks;
    f32 qnpt;
    u32 lastTicks;
    u32 lastDeltaTicks;
    u32 deltaFlag;
    void *curLoc[16];
#line 142
    void *curBUPtr[16];
#line 143
    u8 curBULen[16];
    u8 lastStatus[16];
    u32 evtDeltaTicks[16];
};




struct CompressedSequenceEventLink;
struct CompressedSequenceEventLink {
    void *link;
#line 154
};






extern float g_compressedSequenceQuarterNoteUnit;

struct CompressedSequenceMetaEvent;
struct CompressedSequenceMetaEvent {
    s16 type;
    u8 pad2[6];
    u8 status;
    u8 metaType;
    u8 padA;
    u8 tempoHigh;
    u8 tempoMid;
    u8 tempoLow;
    u8 padE[2];
};

extern double g_compressedSecondsToTicksTempoUnsignedBias;

struct ALCSeqMarker;
typedef struct ALCSeqMarker ALCSeqMarker;


struct DecodeResult;
typedef struct DecodeResult DecodeResult;



extern double g_compressedSecondsToTicksDivisionUnsignedBias;

struct CompressedSequenceTempoAndQueueView;
struct CompressedSequenceTempoAndQueueView {
    char pad0[0x24];
    s32 uspt;
    char pad24[0x48 - 0x24 - sizeof(s32)];
    char evtq;
};

#if defined(__has_include)
#endif
/* end of guest layout checks */
#endif
