#include <stdint.h>
#include <string.h>
#include "COMMON/HOST_LIBC.H"
#include "COMMON/LOCALDECODERANGE.H"
#include "SYSTEM/POLYTRAK2_DECODESCALARSAMPLES_DATA.H"
#include "COMMON/STREAM.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/AIPROFILE.H"
#include "TYPES.H"
#include "SYSTEM/POLYTRAK2_INTERPOLATEJOINTQUATERNION.H"
#include "SYSTEM/POLYTRAK2_READQUANTIZEDSTREAMVALUE.H"
#include "COMMON/ENTRYRECAT8V4.H"

/** The mark of an offset slot of an output pack that no section fills yet. */
#define OUTPUT_PACK_EMPTY ((s32)0xDEADBEEFU)

extern f32 Polytrak2_ReadQuantizedFloatAndAdvance(uint64_t *stream, Polytrak2QuantizationRange range);

extern f32 Polytrak2_EvaluateAnimationCurve(Stream *stream, f32 time);

/* Decodes the next packed field from a stream record into its range and advances the record's bit address. */
f32 Polytrak2_ReadQuantizedStreamValue(LocalDecodeRange *valueStream) {
    return Polytrak2_ReadQuantizedFloatAndAdvance(&valueStream->unused, valueStream->range);
}

/** Advance a record pointer by an indexed number of strides. */
void Polytrak2_SeekArrayElement(BitFieldSource *record, int index) {
    record->base += (uint64_t)((s64)index * (s64)record->width);
}

unsigned int Polytrak2_ReadCursorBits(uint64_t *bitCursor, unsigned int bitCount) {
    return Polytrak2_ReadBitsAndAdvance(bitCursor, bitCount);
}

void Polytrak2_SkipCursorBits(uint64_t *bitCursor, int bitCount) {
    *bitCursor += (uint64_t)(int64_t)bitCount;
}

/** Samples the parsed animation track at the supplied frame time. */
f32 Polytrak2_SampleAnimationCurve(TrackBitarrayExpandCurveSamples *track, f32 time, s32 unusedFirst, s32 unusedSecond) {
    (void)unusedFirst;
    (void)unusedSecond;
    return Polytrak2_EvaluateAnimationCurve((Stream *)track, time);
}

/* Opens a packed output file: a section count and one offset slot for each section and for the end. */
void Polytrak2_InitializeOutputPack(void *packBuffer, s32 sectionCount) {
    Pack *pack = packBuffer;
    s32 slot;

    pack->count = sectionCount;
    pack->offsets[0] = (s32)((((u32)sectionCount * 4U) + 15U) & ~7U);
    for (slot = 1; slot <= sectionCount; slot++) {
        pack->offsets[slot] = OUTPUT_PACK_EMPTY;
    }
}

/* Appends the next section of an output pack and returns its bytes. A pack with every section filled, or a size below
 * zero or past the offset range, takes nothing and gives NULL. */
char *Polytrak2_AppendOutputPackSection(Pack *pack, const void *source, s32 size) {
    s32 filled = 0;
    char *data;

    while (filled <= pack->count && pack->offsets[filled] != OUTPUT_PACK_EMPTY) {
        filled++;
    }
    if (filled == 0 || filled > pack->count) {
        return NULL;
    }
    if (size < 0 || size > INT32_MAX - pack->offsets[filled - 1]) {
        return NULL;
    }
    pack->offsets[filled] = pack->offsets[filled - 1] + size;
    data = (char *)pack + pack->offsets[filled - 1];
    if (source) {
        memcpy(data, source, (size_t)size);
    }
    return data;
}
