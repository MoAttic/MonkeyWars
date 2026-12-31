#include <string.h>
#include "COMMON/HOST_LIBC.H"
#include "COMMON/STREAM.H"
#include "COMMON/LONE/MOTION_TRACK_DECODE_RANGE_END.H"
#include "GAME/SOUNDINFO.H"
#include "TYPES.H"
#include "SYSTEM/POLYTRAK2_INTERPOLATEJOINTQUATERNION.H"
#include "RENDER/GETPACKSECTION.H"
#include "PORT/ANIM_CLIP.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "ENGINE/ANIM/POLYTRAK2/POLYTRAK2_REBUILDEXPANDEDANIMATIONRESOURCE.H"

/* Resource blocks store a count and relative offsets; unused entries carry
 * the resource builder's DEADBEEF sentinel. */
typedef struct ResourceBlock { s32 count; s32 offset[]; } ResourceBlock;

#define BLOCK_EMPTY ((s32)0xDEADBEEFU)

typedef struct ResourceHandle { void *block; s32 bytes; } ResourceHandle;

typedef struct CAnimCompInfo {
    s32 channels;
    s32 frames;
    s32 flags;
    f32 duration;
    s32 rotations;
    s32 translations;
    f32 frameCount;
    f32 frameStep;
} CAnimCompInfo;
/* Eight 4 byte members (six s32 and two f32) with no pad: 8 * 4 = 32. */
_Static_assert(sizeof(CAnimCompInfo) == 32, "animation compression info record");

extern s32 Ppdecom_UnpackResource(void **, s32);

extern void *GetSizedPackSection(void *, s32, s32 *);

extern void *Cache_AllocResourceBlock(s32, void *, s32);

extern void Cache_ReplaceResourceBlock(s32, void **, void *);

extern s32 Polytrak2_ExpandAnimationTracks(const void *, void *, s32, s32, s32, s32);

extern const f32 g_expandedAnimationInitialFrameStep, g_expandedTranslationRangeStart, g_expandedTranslationRangeEnd;

extern const f32 g_expandedRotationRangeStart, g_expandedRotationRangeEnd;

extern f32 g_motionTrackFrameScale;

extern void Cache_ReleaseResource(void *cacheContext, void *resource);
extern s32 g_motionTrackDecodeRotation, g_motionTrackDecodeTranslation;

static inline void resource_begin(ResourceBlock *block, s32 count, s32 bytes) {
    s32 i;

    block->count = count;
    block->offset[0] = bytes;
    for (i = 1; i <= count; i++) {
        block->offset[i] = BLOCK_EMPTY;
    }
}

static inline char *resource_reserve(ResourceBlock *block, s32 bytes) {
    /* The first slot always holds where the first section starts. */
    s32 i = 1;

    while (i <= block->count && block->offset[i] != BLOCK_EMPTY) {
        i++;
    }
    block->offset[i] = block->offset[i - 1] + bytes;
    return (char *)block + block->offset[i - 1];
}

static inline void resource_copy(ResourceBlock *block, void *from, s32 bytes) {
    char *destination = resource_reserve(block, bytes);
    if (from != 0) memcpy(destination, from, (size_t)bytes);
}

static inline s32 motion_storage(s32 channels, s32 frames) {
    const s32 data = channels * 16;
    const s32 offsets = (s32)(((u32)channels * 4U + 15U) & ~7U);

    return data * frames + offsets;
}

static inline int count_within(s32 count, s32 most) {
    return count >= 0 && count <= most;
}

/** Tells whether the counts of a motion header describe a motion this build can hold. */
static inline int motion_counts_valid(const CAnimCompInfo *header) {
    return count_within(header->frames, (s32)PACK_ANIM_MAX_FRAMES) &&
           count_within(header->translations, (s32)PACK_ANIM_MAX_CHANNELS) &&
           count_within(header->rotations, (s32)PACK_ANIM_MAX_CHANNELS);
}

/* Rebuild the resource motion blocks, then replace the original handle. */
void Polytrak2_RebuildExpandedAnimationResource(uintptr_t unusedArgument, struct ResourceLoadRequest *loadRequest) {
    (void)unusedArgument;
    ResourceHandle **handle = (ResourceHandle **)loadRequest;
    s32 bytes0, bytes1, bytes2, bytes3, bytes4, bytes5, bytes6;
    s32 fetchedRotationBytes, fetchedTranslationBytes;
    ResourceBlock *source;
    void *section0, *section1, *section2, *section3, *section4;
    s32 rotationBytes, translationBytes;
    void *section6;
    ResourceBlock *motion;
    CAnimCompInfo *header;
    ResourceHandle *output;
    ResourceBlock *result;
    ResourceBlock *newMotion;
    CAnimCompInfo *newHeader;
    void *rotations, *translations, *newRotations, *newTranslations;
    s32 sourceBytes;
    s32 sourceFrames;
    s32 motionBytes;
    s32 success;

    if (Ppdecom_UnpackResource((void **)handle, 1)) {
        source = ((ResourceBlock *)(((ResourceHandle *)(*(void **)handle))->block));
        sourceBytes = ((ResourceHandle *)(*(void **)handle))->bytes;
        section0 = ((void *)(GetSizedPackSection(source, 0, &bytes0)));
        section1 = ((void *)(GetSizedPackSection(source, 1, &bytes1)));
        section2 = ((void *)(GetSizedPackSection(source, 2, &bytes2)));
        section3 = ((void *)(GetSizedPackSection(source, 3, &bytes3)));
        section4 = ((void *)(GetSizedPackSection(source, 4, &bytes4)));
        motion = ((ResourceBlock *)(GetSizedPackSection(source, 5, &bytes5)));
        header = (CAnimCompInfo *)GetPackSection((s32 *)motion, 0);
        GetSizedPackSection(motion, 1, &fetchedRotationBytes);
        GetSizedPackSection(motion, 2, &fetchedTranslationBytes);
        section6 = ((void *)(GetSizedPackSection(source, 6, &bytes6)));
#line 131
        GetPackSection(section3, 0);
        if (!motion_counts_valid(header)) {
            Cache_ReplaceResourceBlock(0, (void **)handle, 0);
            return;
        }
        sourceFrames = header->frames;
        g_motionTrackSourceFrameCount = sourceFrames;
        g_motionTrackRotationFrameCount = sourceFrames;
        header->frameCount = (f32)sourceFrames;
        header->frameStep = sourceFrames >= 2 ? 1.0f : g_expandedAnimationInitialFrameStep;
        rotationBytes = motion_storage(header->translations, g_motionTrackRotationFrameCount);
        translationBytes = motion_storage(header->rotations, g_motionTrackRotationFrameCount);
        motionBytes = translationBytes + rotationBytes + 56;
        output = Cache_AllocResourceBlock(0, (void *)handle, sourceBytes - bytes5 + motionBytes + bytes6);
        if (output != 0) {
            result = ((ResourceBlock *)(output->block));
            resource_begin(result, 7, 40);
            resource_copy(result, section0, bytes0);
            resource_copy(result, section1, bytes1);
            resource_copy(result, section2, bytes2);
            resource_copy(result, section3, bytes3);
            resource_copy(result, section4, bytes4);
            newMotion = (ResourceBlock *)(void *)resource_reserve(result, motionBytes);
            resource_begin(newMotion, 3, 24);
            resource_copy(newMotion, header, 32);
            resource_reserve(newMotion, rotationBytes);
            resource_reserve(newMotion, translationBytes);
            resource_copy(result, section6, bytes6);
            newHeader = (CAnimCompInfo *)GetPackSection((s32 *)motion, 0);
            rotations = GetPackSection((s32 *)motion, 1);
            translations = GetPackSection((s32 *)motion, 2);
            newRotations = GetPackSection((s32 *)newMotion, 1);
            newTranslations = GetPackSection((s32 *)newMotion, 2);
            g_motionTrackDecodeTranslation = 1;
            g_motionTrackDecodeRotation = 0;
            g_motionTrackDecodeRangeStart = g_expandedTranslationRangeStart;
            g_motionTrackDecodeRangeEnd = g_expandedTranslationRangeEnd;
            g_motionTrackFrameScale = newHeader->duration;
            if (Polytrak2_ExpandAnimationTracks(rotations, newRotations, newHeader->translations, 3, newHeader->channels, newHeader->flags) == 0) {
                success = 0;
            } else {
                g_motionTrackDecodeTranslation = 0;
                g_motionTrackDecodeRotation = 1;
                g_motionTrackDecodeRangeStart = g_expandedRotationRangeStart;
                g_motionTrackDecodeRangeEnd = g_expandedRotationRangeEnd;
                g_motionTrackFrameScale = newHeader->duration;
                success = Polytrak2_ExpandAnimationTracks(translations, newTranslations, newHeader->rotations, 4, newHeader->channels, newHeader->flags) != 0;
            }
            if (success == 0) {
                Cache_ReleaseResource(0, output);
                output = 0;
            }
        }
        Cache_ReplaceResourceBlock(0, (void **)handle, output);
    }
}

void Polytrak2_DecodeCubicSegment(Curve *compressedCurve)
{
    const u32 valueBitWidth = (u32)compressedCurve->valueBitWidth;
    uint64_t bitCursor = compressedCurve->bitStreamAddress +
                          (uint64_t)compressedCurve->segmentIndex * (uint64_t)(valueBitWidth * 4U + 6U);
    const u32 segmentSampleCount = Polytrak2_ReadBitsAndAdvance(&bitCursor, 6);
    /* 64 bit sums: a wide field times these weights does not fit 32 bits. */
    const s64 firstSample = (s32)Polytrak2_ReadBitsAndAdvance(&bitCursor, valueBitWidth);
    const s64 secondSample = (s32)Polytrak2_ReadBitsAndAdvance(&bitCursor, valueBitWidth);
    const s64 thirdSample = (s32)Polytrak2_ReadBitsAndAdvance(&bitCursor, valueBitWidth);
    const s64 fourthSample = (s32)Polytrak2_ReadBitsAndAdvance(&bitCursor, valueBitWidth);
    f32 constantCoefficient = (f32)firstSample;
    f32 linearCoefficient = (f32)(secondSample * 32 - firstSample * 21 - thirdSample * 12 + fourthSample);
    f32 quadraticCoefficient = (f32)(firstSample * 14 - secondSample * 32 + thirdSample * 20 - fourthSample * 2);
    f32 cubicCoefficient = (f32)(secondSample * 64 - firstSample * 24 - thirdSample * 48 + fourthSample * 8);
    f32 quantizedValueScale;
    f32 inverseSampleSpan = 1.0f;
    f32 coefficientScale;

    linearCoefficient *= 0.33333334f;
    cubicCoefficient *= 0.33333334f;
    if (valueBitWidth != 0U) {
        quantizedValueScale = compressedCurve->valueRange / (f32)((1ULL << (valueBitWidth < 63U ? valueBitWidth : 63U)) - 1ULL);
    } else {
        compressedCurve->baseValue += compressedCurve->valueRange * 0.5f;
        compressedCurve->valueRange = 0.0f;
        quantizedValueScale = 0.0f;
    }
    constantCoefficient *= quantizedValueScale;
    if (segmentSampleCount >= 2U) {
        inverseSampleSpan = 1.0f / ((f32)segmentSampleCount - 1.0f);
    }
    coefficientScale = inverseSampleSpan * quantizedValueScale;
    linearCoefficient *= coefficientScale;
    coefficientScale *= inverseSampleSpan;
    quadraticCoefficient *= coefficientScale;
    coefficientScale *= inverseSampleSpan;
    constantCoefficient += compressedCurve->baseValue;
    cubicCoefficient *= coefficientScale;
    compressedCurve->segmentSampleCount = segmentSampleCount;
    compressedCurve->linearCoefficient = linearCoefficient;
    compressedCurve->constantCoefficient = constantCoefficient;
    compressedCurve->quadraticCoefficient = quadraticCoefficient;
    compressedCurve->cubicCoefficient = cubicCoefficient;
}
