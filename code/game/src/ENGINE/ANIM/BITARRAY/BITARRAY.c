#include <string.h>

#include "include_asm.h"
#include "COMMON/LOCALDECODERANGE.H"
#include "COMMON/LONE/MOTION_TRACK_DECODE_RANGE_END.H"
#include "SYSTEM/POLYTRAK2_DECODESCALARSAMPLES_DATA.H"
#include "GAME/SOUNDINFO.H"
#include "COMMON/VECTOR4F.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "TYPES.H"
#include "SYSTEM/BITARRAY_SAMPLE_EVALUATION.H"
#include "SYSTEM/POLYTRAK2_INTERPOLATEJOINTQUATERNION.H"
#include "RENDER/GETPACKSECTION.H"
#include "SYSTEM/BITARRAY.H"

/* ROM-grounded data: src/g_motionTranslationQuantizationScale_StorageWords.c */
const float g_motionTranslationQuantizationScale_StorageWords[1] = {
    -2000.0f,
};

/* Reads a sampled track from a stream: parses its header through Polytrak2_InitializePackedCurve, evaluates the track at each whole frame into the first float of consecutive 16-byte output records, and advances the stream cursor past the track's key data. */

extern void Polytrak2_InitializePackedCurve(void *, void *);

extern f32 Polytrak2_SampleAnimationCurve(TrackBitarrayExpandCurveSamples *track, f32 time, s32 unusedFirst, s32 unusedSecond);

#if defined(VERSION_EU)
extern s32 Polytrak2_DecodeTrackSectionsEu(void *, void *, s32, s32, s32, s32);
#elif defined(VERSION_EU_X)
extern s32 Polytrak2_DecodeTrackSectionsEuX(void *, void *, s32, s32, s32, s32);
#elif defined(VERSION_US)
extern s32 Polytrak2_DecodeAndSmoothSampleTracks(void *, void *, s32, s32, s32, s32);
#elif defined(VERSION_US_REV1)
extern s32 Polytrak2_ExpandAnimationTracks(const void *, void *, s32, s32, s32, s32);
#else
extern s32 Polytrak2_DecodeTrackSections(void *, void *, s32, s32, s32, s32);
#endif

extern s32 g_motionTrackDecodeTranslation;

extern s32 g_motionTrackDecodeRotation;

/* Seeks the containing frame in a variable-length stream and reloads it when the frame changes. */

extern void Polytrak2_DecodeCubicSegment(Curve *compressedCurve);

extern f32 g_motionQuantizationRangeAndUnit[2];

void Bitarray_ExpandCurveSamples(uintptr_t *stream, f32 *out, s32 frames)
{
    TrackBitarrayExpandCurveSamples track;
    uintptr_t cursor;
    s32 i;

    cursor = *stream;
    Polytrak2_InitializePackedCurve(&track, &cursor);
    for (i = 0; i < frames; i++) {
        *out = Polytrak2_SampleAnimationCurve(&track, (f32)i, 0, 0);
        out += 4;
    }
    cursor += (uintptr_t)track.stride * (uintptr_t)(track.keys * 4 + 6);
    *stream = cursor;
}

void Bitarray_ReadStridedFloatSamples(uintptr_t *bitCursor, float *sampleRecords, s32 sampleCount)
{
    s32 sample;

    for (sample = 0; sample < sampleCount; sample++) {
        const u32 bits = Polytrak2_ReadBitsAndAdvance(bitCursor, 32);

        memcpy(&sampleRecords[(size_t)sample * 4U], &bits, sizeof bits);
    }
}

s32 Bitarray_ExpandMotionPack(void *sourceMotionPack, void *destinationMotionPack) {
    MotionPackHeader *first;
    void *a;
    void *b;
    void *c;
    void *d;
    s32 one;

    first = GetPackSection(sourceMotionPack, 0);
    a = GetPackSection(sourceMotionPack, 1);
    b = GetPackSection(sourceMotionPack, 2);
    c = GetPackSection(destinationMotionPack, 1);
    d = GetPackSection(destinationMotionPack, 2);

    one = 1;
    g_motionTrackDecodeTranslation = one;
    g_motionTrackDecodeRotation = 0;
    g_motionTrackDecodeRangeStart = g_motionTranslationQuantizationScale;
    g_motionTrackDecodeRangeEnd = (2000.0f);
    g_motionTrackFrameScale = first->f0C;
    if (
#if defined(VERSION_EU)
Polytrak2_DecodeTrackSectionsEu
#elif defined(VERSION_EU_X)
Polytrak2_DecodeTrackSectionsEuX
#elif defined(VERSION_US)
Polytrak2_DecodeAndSmoothSampleTracks
#elif defined(VERSION_US_REV1)
Polytrak2_ExpandAnimationTracks
#else
Polytrak2_DecodeTrackSections
#endif
(a, c, first->n14, 3, first->x, first->z) == 0) {
        return 0;
    }
    g_motionTrackDecodeTranslation = 0;
    g_motionTrackDecodeRotation = one;
    g_motionTrackDecodeRangeStart = g_motionRotationQuantizationScale;
    g_motionTrackDecodeRangeEnd = g_motionRotationDecodeLimit;
    g_motionTrackFrameScale = first->f0C;
    return
#if defined(VERSION_EU)
Polytrak2_DecodeTrackSectionsEu
#elif defined(VERSION_EU_X)
Polytrak2_DecodeTrackSectionsEuX
#elif defined(VERSION_US)
Polytrak2_DecodeAndSmoothSampleTracks
#elif defined(VERSION_US_REV1)
Polytrak2_ExpandAnimationTracks
#else
Polytrak2_DecodeTrackSections
#endif
(b, d, first->n10, 4, first->x, first->z) != 0;
}

/** Return the segment bit address of a curve stream. */
uintptr_t Bitarray_GetCurveBitAddress(char *object) {
    Stream *stream = (void *)object;
    return stream->segmentBitAddress;
}

/* Decodes the segment of a curve that holds a sample. A sample past the last segment selects the last one, so a short or
 * damaged stream is never walked past its end. */
void Bitarray_SeekCurveSegment(Stream *compressedCurve, u32 sampleIndex) {
    const uintptr_t stride = (uintptr_t)(u32)compressedCurve->coefficientBitWidth * 4U + 6U;
    u32 start = compressedCurve->segmentStartSample;
    u32 count = compressedCurve->segmentSampleCount;
    s32 index = compressedCurve->segmentIndex;

    if (sampleIndex >= start && sampleIndex - start < count) {
        return;
    }
    if (sampleIndex < start) {
        index = 0;
        start = 0U;
        count = (u32)Polytrak2_ReadBitsAtAddress(compressedCurve->segmentBitAddress, 6);
    }
    while (sampleIndex >= start + count && index + 1 < compressedCurve->segmentCount) {
        index++;
        start += count;
        count = (u32)Polytrak2_ReadBitsAtAddress(compressedCurve->segmentBitAddress + (uintptr_t)index * stride, 6);
    }
    if (index != compressedCurve->segmentIndex) {
        compressedCurve->segmentStartSample = start;
        compressedCurve->segmentIndex = index;
        Polytrak2_DecodeCubicSegment((Curve *)compressedCurve);
    }
}

/* The bits that keep the error of a unit range under a bound; a bound of zero or below takes the widest field. */
s32 Bitarray_GetQuantizationBitCount(f32 quantizationError)
{
    f32 requiredLevels;
    s32 bitCount = 0;

    if (quantizationError <= 0.0f) {
        return 31;
    }
    if (!(quantizationError < g_motionQuantizationRangeAndUnit[0])) {
        return 0;
    }
    requiredLevels = (g_motionQuantizationRangeAndUnit[1] / (2.0f * quantizationError)) + g_motionQuantizationRangeAndUnit[1];
    while (bitCount < 31 && (f32)(1U << (u32)bitCount) < requiredLevels) {
        bitCount++;
    }
    return bitCount;
}

/** Return the low five bits of the supplied value. */
unsigned int Bitarray_GetWordBitOffset(unsigned int value) {
    return value & 0x1FU;
}

u32 Bitarray_GetRequiredBitCount(s32 value) {
    u32 setBitCount;
    u32 highestSetBit;
    u32 bitIndex;

    setBitCount = 0;
    highestSetBit = 0;
    bitIndex = 0;
    do {
        if ((u32)value & (1U << bitIndex)) {
            setBitCount += 1;
            highestSetBit = bitIndex;
        }
        bitIndex += 1;
    } while (bitIndex < 32U);
    if (setBitCount >= 2U) {
        return highestSetBit + 1;
    }
    return highestSetBit;
}

#if defined(VERSION_US)
unsigned int k_BitarrayEncodedWords[2] = {
    0x04000000, 0x01000400,
};
#endif

/* ROM-grounded data: rodata/unresolved/800C9290 */
const float g_motionRotationQuantizationScale_StorageWords[2] = {
    -1.0f, 1.0f,
};

/* ROM-grounded data: src/g_motionQuantizationRangeAndUnit_StorageWords.c */
const float g_motionQuantizationRangeAndUnit_StorageWords[2] = {
    0.5f, 1.0f,
};
