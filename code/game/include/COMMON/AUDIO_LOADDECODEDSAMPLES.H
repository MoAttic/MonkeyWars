#include "PORT/GUEST_LAYOUT.H"
#line 1
#ifndef COMMON_AUDIO_LOADDECODEDSAMPLES_H
#define COMMON_AUDIO_LOADDECODEDSAMPLES_H
#include "acmd.h"
#include "COMMON/AUDIO_CALLBACKS.H"
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
extern float g_audioTransformSums[];


extern float g_audioSampleMaximum;



struct ALWaveTable_s;

struct ALLoadFilter48_2;
typedef struct ALLoadFilter48_2 ALLoadFilter48_2;



extern float g_audioTransformCoefficientStep;

extern float g_audioTransformCosines[];


extern float g_audioTransformSines[];


struct ALRawLoop;
typedef struct ALRawLoop ALRawLoop;

struct ALRawLoop;
struct ALRawLoop {
    u32 start;
    u32 end;
    u32 count;
};


struct ALADPCMBook;
typedef struct ALADPCMBook ALADPCMBook;

struct ALADPCMBook;
struct ALADPCMBook {
    s32 order;
    s32 npredictors;
    s16 book[1];
};


struct CacheResourceBlockView;



struct ALLoadFilter48_2;
struct ALLoadFilter48_2 {
    ALFilter_s14 filter;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr state;
#else
#line 59
    void *state;
#endif
#line 60
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr lstate;
#else
#line 60
    void *lstate;
#endif
#line 61
    ALRawLoop loop;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr table;
#else
#line 62
    struct ALWaveTable_s *table;
#endif
#line 63
    s32 bookSize;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr dma;
#else
#line 64
    ALDMAproc dma;
#endif
#line 65
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr dmaState;
#else
#line 65
    void *dmaState;
#endif
#line 66
    s32 sample;
    s32 lastsam;
    s32 first;
    s32 memin;
};

extern float g_audioTransformDifferences[];

extern float g_audioSampleNegativeRoundingBias;

extern float g_audioSampleMinimum;

extern float g_audioTransformPrimaryScale;

extern Acmd *Audio_LoadDecodedSamples(ALLoadFilter48_2 *filter, s16 *outp, s32 byteCount, s32 sampleOffset, Acmd *p);

extern float g_audioTransformOutputGain;

extern float g_audioTransformTertiaryScale;

extern float g_audioSamplePositiveRoundingBias;


typedef struct TransformAudioFrame {
    s16 bandScales[16];
    u8 reserved20[0xA0 - 0x20];
    s16 coefficients[256];
} TransformAudioFrame;

typedef struct DecodeState {
    s32 first;
    s32 third;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr source;
#else
#line 98
    void *source;
#endif
#line 99
    s32 second;
    s32 count;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr cursor;
#else
#line 101
    void *cursor;
#endif
#line 102
    u16 frame[336]; /* Packed decoder transport, also consumed as TransformAudioFrame. */
} DecodeState;
extern DecodeState g_audioSampleDecodeState;
extern u16 gPackedBitsLeft;
extern u16 gPackedBitMasks[17];
extern u16 gPackedSignBits[17];
extern u16 gPackedWord;
extern unsigned short g_audioDecodeBitBuffer;
extern unsigned short g_audioDecodeBitsLeft;
extern s16 g_audioDecodeFrameHeaderRead;
extern s16 g_audioTransformTablesInitialized;

/* Dictionary decoder records, shared by the block and phrase streams. */
typedef struct DecodeNode {
    u16 first;
    u16 second;
} DecodeNode;

typedef struct DecodeSample {
    u16 tag;
    u16 value;
} DecodeSample;

typedef struct DecodePhrase {
    u8 pad0[0xA0];
    DecodeSample samples[64];
    s32 count;                     /* 0x1A0 */
    u8 pad1A4[0x14];
} DecodePhrase;

typedef struct DecodeTable {
    u8 pad0[0xE];
    u16 width;
    u8 pad10[0xC];
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr phrases;
#else
#line 136
    DecodePhrase *phrases;          /* 0x1C */
#endif
#line 137
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr tree;
#else
#line 137
    DecodeNode *tree;               /* 0x20 */
#endif
#line 138
} DecodeTable;

typedef struct DecodeBlock {
    s32 kind;
    s32 start;
    s32 length;
    s32 offset;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr table;
#else
#line 145
    DecodeTable *table;
#endif
#line 146
} DecodeBlock;
extern DecodeBlock g_audioDecodeBlock[]; /* Audio_DecodeFrame block list, ends at kind 0 */
extern u16 g_audioDecodeScaleTable[16];        /* Audio_DecodeFrame per-coefficient history */
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_AUDIO_LOADDECODEDSAMPLES_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_AUDIO_LOADDECODEDSAMPLES_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
