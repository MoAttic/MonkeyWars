#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_COMPRESSED_SEQUENCE_AND_EVENT_VIEWS_H
#define COMMON_COMPRESSED_SEQUENCE_AND_EVENT_VIEWS_H
#include "TYPES.H"
#include "COMMON/ALBANK_S.H"
#include "COMMON/ITEMRECAT20V1.H"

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



extern double g_compressedTicksToSecondsTempoUnsignedBias;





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

struct CompressedSequenceEventNode;
typedef struct CompressedSequenceEventNode CompressedSequenceEventNode;







extern float g_compressedSecondsToTicksMicrosecondScale;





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


extern double g_compressedSecondsToTicksTempoUnsignedBias;

struct ALCSeqMarker;
typedef struct ALCSeqMarker ALCSeqMarker;





extern double g_compressedSecondsToTicksDivisionUnsignedBias;


#if defined(__has_include)
#endif
#endif
