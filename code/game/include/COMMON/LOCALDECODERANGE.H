#include "PORT/GUEST_LAYOUT.H"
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



extern void Bitarray_ExpandCurveSamples(char **stream, f32 *out, s32 frames);


extern double g_packedRangeUnsignedBias;



struct PolytrakWordAndTripleRecord;
typedef struct PolytrakWordAndTripleRecord PolytrakWordAndTripleRecord;

struct Pack;
struct Pack {
    s32 count;
    s32 offsets[1];
};

extern double g_packedArrayUnsignedBias;

struct Anim;
struct Anim {
    s32 time;
    s16 current;
    s16 next;
    u16 frames;
    u8 blending;
    u8 active;
    s32 length;
#if __SIZEOF_POINTER__ > 4
    N64cGuestPtr resource;
#else
#line 71
    void *resource;
#endif
#line 72
};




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
#if __SIZEOF_POINTER__ > 4
    char padc[4];
    N64cGuestPtr resource;
#else
#line 105
    char padc[4]; void *resource;
#endif
#line 106
} CGameAnimateState_t;
extern f32 Graphu64_InterpolateWrappedValue(f32,f32,f32);
extern s32 Gastate_GetAnimationEventCount(void *);
/* guest layout checks: tools/ci/gen_guest_checks.py */
#if defined(__has_include)
#if __has_include("../PORT/GUEST_CHECKS/INCLUDE_COMMON_LOCALDECODERANGE_H.H")
#include "../PORT/GUEST_CHECKS/INCLUDE_COMMON_LOCALDECODERANGE_H.H"
#endif
#endif
/* end of guest layout checks */
#endif
