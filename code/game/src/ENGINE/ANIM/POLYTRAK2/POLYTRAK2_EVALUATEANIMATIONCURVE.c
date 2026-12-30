#include <math.h>
#include <string.h>

#include "include_asm.h"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/STREAM.H"
#include "GAME/SOUNDINFO.H"
#include "TYPES.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "SYSTEM/POLYTRAK2_INTERPOLATEJOINTQUATERNION.H"
#include "SYSTEM/POLYTRAK2_DECODESCALARSAMPLES_DATA.H"
#include "ENGINE/ANIM/POLYTRAK2/POLYTRAK2_EVALUATEANIMATIONCURVE.H"

/* Reads one envelope segment from a bitstream, either as raw floats or as scaled table values. */

/* The definition is f32 (MOTION_TRACK_DECODE_RANGE_END.H); passing it as s32 routes the third argument of Polytrak2_ScaleToRange into edi instead of xmm2 on x86_64. */
extern f32 g_motionTrackDecodeRangeEnd;
#line 16

extern void Polytrak2_DecodeCubicSegment(Curve *compressedCurve);

extern void Bitarray_SeekCurveSegment(Stream *compressedCurve, u32 sampleIndex);

/** Reads 32 stream bits as the float they hold. */
static f32 read_float(uint64_t *bits) {
    const u32 word = Polytrak2_ReadBitsAndAdvance(bits, 32);
    f32 value;

    memcpy(&value, &word, sizeof value);
    return value;
}

void Polytrak2_InitializePackedCurve(PackedCurveSegment *curve, uint64_t *stream) {
    uint64_t bits;
    u32 first;
    u32 second;
    f32 lo;
    f32 hi;

    bits = *stream;
    curve->segmentCount = (s32)Polytrak2_ReadBitsAndAdvance(&bits, 6);
    if (g_motionTrackDecodeTranslation != 0) {
        lo = read_float(&bits);
        hi = read_float(&bits);
    } else {
        first = Polytrak2_ReadBitsAndAdvance(&bits, 6);
        second = Polytrak2_ReadBitsAndAdvance(&bits, 6);
        lo = Polytrak2_UnpackUnitValue((f32)first, 6);
        hi = Polytrak2_UnpackUnitValue((f32)second, 6);
        lo = Polytrak2_ScaleToRange(lo, g_motionTrackDecodeRangeStart, g_motionTrackDecodeRangeEnd);
        hi = Polytrak2_ScaleToRange(hi, g_motionTrackDecodeRangeStart, g_motionTrackDecodeRangeEnd);
#line 88
    }
    curve->baseValue = lo;
    curve->valueRange = hi - lo;
    curve->valueBitWidth = (s32)Polytrak2_ReadBitsAndAdvance(&bits, 6);
    curve->segmentIndex = 0;
    curve->segmentStartSample = 0;
    curve->bitStreamAddress = bits;
    Polytrak2_DecodeCubicSegment((Curve *)curve);
    *stream = bits;
}

/* A time before the stream, or that is no number, samples its start. A time past its last segment holds the last sample. */
float Polytrak2_EvaluateAnimationCurve(Stream *stream, float time) {
    f32 local;

    if (!(time > 0.0f)) {
        time = 0.0f;
    } else if (time > 16777216.0f) {
        time = 16777216.0f;
    }
    Bitarray_SeekCurveSegment(stream, (u32)time);
    local = time - (f32)stream->segmentStartSample;
    if (local >= (f32)stream->segmentSampleCount) {
        local = stream->segmentSampleCount > 0U ? (f32)stream->segmentSampleCount - 1.0f : 0.0f;
    }
    return stream->coeff[0] + stream->coeff[1] * local + stream->coeff[2] * local * local +
           stream->coeff[3] * local * local * local;
}

void Polytrak2_WriteQuantizedFloatAndAdvance(uint64_t *stream, Polytrak2QuantizationRange range, f32 value) {
    Polytrak2_WriteQuantizedFloatAtAddress(*stream, range, value);
    *stream += range.value;
}
