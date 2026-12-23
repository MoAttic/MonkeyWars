#include "PORT/PTR_OPS.H"
#line 1
#ifndef COMMON_LOCALDECODERANGE_H
#define COMMON_LOCALDECODERANGE_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/RESIDENT_EVENT_HANDLER.H"
#include "COMMON/STREAM.H"
extern float g_motionRotationQuantizationScale;

extern double g_packedStreamUnsignedBias;


extern float g_motionTranslationQuantizationScale;

extern float g_motionTrackFrameScale;

struct LocalDecodeRange;

struct LocalDecodeRange;
typedef struct LocalDecodeRange LocalDecodeRange;


extern double g_packedScalarUnsignedBias;




struct TrackBitarrayExpandCurveSamples;


struct DecodeArray;

struct BitFieldSource;
typedef struct BitFieldSource BitFieldSource;

struct BitFieldSource;


struct DecodeArray;
typedef struct DecodeArray DecodeArray;



extern void Bitarray_ExpandCurveSamples(uintptr_t *stream, f32 *out, s32 frames);


extern double g_packedRangeUnsignedBias;



struct PolytrakWordAndTripleRecord;
typedef struct PolytrakWordAndTripleRecord PolytrakWordAndTripleRecord;

struct Pack;
struct Pack {
    s32 count;
    s32 offsets[1];
};
/* A count word (4) and an offset table of s32 words (the reader steps 4 bytes per offset): 4 + 4 = 8 with one offset. */
_Static_assert(sizeof(struct Pack) == 8, "pack record");

extern double g_packedArrayUnsignedBias;

#include "COMMON/ANIMATION_TRACK.H"




struct MotionPackHeader;

struct Anim;
typedef struct Anim Anim;

struct Pack;
typedef struct Pack Pack;


struct MotionPackHeader;
typedef struct MotionPackHeader MotionPackHeader;

extern float g_motionRotationDecodeLimit;

struct TrackBitarrayExpandCurveSamples;
typedef struct TrackBitarrayExpandCurveSamples TrackBitarrayExpandCurveSamples;





struct PolytrakWordAndTripleRecord;


typedef struct CGameAnimateState_t {
    f32 time;
    s16 current,next,frames;
    u8 active,blending;
    char padc[4];
    void *resource;
#line 106
} CGameAnimateState_t;
extern f32 Graphu64_InterpolateWrappedValue(f32,f32,f32);
extern s32 Gastate_GetAnimationEventCount(void *);
#if defined(__has_include)
#endif
#endif
