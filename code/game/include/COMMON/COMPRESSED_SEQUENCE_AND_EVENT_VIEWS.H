#include "PORT/GUEST_LAYOUT.H"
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr curLoc[16];
#else
#line 25
    u8 *curLoc[16];
#endif
#line 26
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr curBUPtr[16];
#else
#line 26
    u8 *curBUPtr[16];
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr context;
#else
#line 51
    void *context;
#endif
#line 52
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr value10;
#else
#line 52
    Lane_ALOscInit value10;
#endif
#line 53
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr value14;
#else
#line 53
    Lane_ALOscUpdate value14;
#endif
#line 54
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr value18;
#else
#line 54
    Lane_ALOscStop value18;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr prev;
#else
#line 82
    struct CompressedSequenceEventNode *prev;
#endif
#line 83
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr next;
#else
#line 83
    struct CompressedSequenceEventNode *next;
#endif
#line 84
    s32 value;
    short type;
};

struct CompressedSequenceEventNode;
struct CompressedSequenceEventQueueHead;
struct CompressedSequenceEventQueueHead {
    char pad0[0x8];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr allocatedEvents;
#else
#line 92
    struct CompressedSequenceEventNode * allocatedEvents;
#endif
#line 93
};

struct CompressedSequenceEventNode;
typedef struct CompressedSequenceEventNode CompressedSequenceEventNode;

struct CompressedSequenceAllocatedEventsView;
struct CompressedSequenceAllocatedEventsView {
    unsigned char padding[80];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr link;
#else
#line 101
    CompressedSequenceEventNode * link;
#endif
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
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr base;
#else
#line 135
    struct ALCMidiHdr *base;
#endif
#line 136
    u32 validTracks;
    f32 qnpt;
    u32 lastTicks;
    u32 lastDeltaTicks;
    u32 deltaFlag;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr curLoc[16];
#else
#line 141
    u8 *curLoc[16];
#endif
#line 142
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr curBUPtr[16];
#else
#line 142
    u8 *curBUPtr[16];
#endif
#line 143
    u8 curBULen[16];
    u8 lastStatus[16];
    u32 evtDeltaTicks[16];
};




struct CompressedSequenceEventLink;
struct CompressedSequenceEventLink {
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr link;
#else
#line 153
    CompressedSequenceEventNode * link;
#endif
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

/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_COMPRESSED_SEQUENCE_AND_EVENT_VIEWS_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_COMPRESSED_SEQUENCE_AND_EVENT_VIEWS_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
