#include <math.h>

#include "include_asm.h"
#include "COMMON/LOCALDECODERANGE.H"
#include "SYSTEM/PACKED_BIT_WORDS.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "COMMON/SHAREDPLAYER.H"
#include "TYPES.H"
#include "SYSTEM/POLYTRAK2_DECODESCALARSAMPLES_DATA.H"
#include "SYSTEM/POLYTRAK2_INTERPOLATEJOINTQUATERNION.H"

/** Gives the largest code of a field, which holds at most 32 bits. */
static f32 code_limit(u32 width) {
    return (f32)((1ULL << (width < 32U ? width : 32U)) - 1ULL);
}

/* Decodes a packed code into its range. A field of no bits holds a track that does not move: the middle of its range. */
f32 Polytrak2_ReadQuantizedFloatAtAddress(uintptr_t bitAddress, Polytrak2QuantizationRange range) {
    f32 result;

    if (range.value == 0U) {
        return range.start + range.delta * 0.5f;
    }
    result = (f32)(u32)Polytrak2_ReadBitsAtAddress(bitAddress, range.value);
    result /= code_limit(range.value);
    result *= range.delta;
    result += range.start;
    return result;
}

/* Quantizes a float into a range's bit width and writes the code into the packed bit words at an address. A value outside
 * the range, or a range of no size, takes the nearest code. */
void Polytrak2_WriteQuantizedFloatAtAddress(uintptr_t bitAddress, Polytrak2QuantizationRange range, f32 sourceValue) {
    const f32 limit = code_limit(range.value);
    const f32 scaled = (sourceValue - range.start) / range.delta * limit + 0.5f;
    u32 code = 0U;

    if (isfinite(scaled) && scaled > 0.0f) {
        if (scaled < limit) {
            code = (u32)scaled;
        } else {
            const u32 bits = range.value < 32U ? range.value : 32U;
            code = (u32)((1ULL << bits) - 1ULL);
        }
    }
    Polytrak2_WriteBitsAtAddress(bitAddress, range.value, code);
}

f32 Polytrak2_ReadQuantizedFloatAndAdvance(uintptr_t *stream, Polytrak2QuantizationRange range) {
    const f32 result = Polytrak2_ReadQuantizedFloatAtAddress(*stream, range);

    *stream += range.value;
    return result;
}

/** Initialize a packed array and its decoding range. */
void Polytrak2_InitializeQuantizedArray(void *decodeArray, uintptr_t baseBitAddress, Polytrak2QuantizationRange valueRange, int elementCount) {
    DecodeArray *array = decodeArray;
    array->base = baseBitAddress;
    array->range = valueRange;
    array->count = elementCount;
}

f32 Polytrak2_GetQuantizedArrayElement(DecodeArray *packedArray, s32 elementIndex) {
    return Polytrak2_ReadQuantizedFloatAtAddress(
        packedArray->base + ((uintptr_t)packedArray->range.value * (uintptr_t)elementIndex), packedArray->range);
}

/** Initialize a packed array and its decoding range. */
void Polytrak2_InitializeUnsignedArray(void *decodeArray, uintptr_t baseBitAddress, Polytrak2QuantizationRange valueRange, int elementCount) {
    DecodeArray *array = decodeArray;
    array->base = baseBitAddress;
    array->range = valueRange;
    array->count = elementCount;
}

int Polytrak2_GetUnsignedArrayElement(BitFieldSource *packedArray, int elementIndex) {
    const unsigned int width = packedArray->width;

    return Polytrak2_ReadBitsAtAddress(packedArray->base + ((uintptr_t)width * (uintptr_t)elementIndex), width);
}

/** Initialize a packed array and its decoding range. */
void Polytrak2_InitializeHighBitsSetArray(void *decodeArray, uintptr_t baseBitAddress, Polytrak2QuantizationRange valueRange, int elementCount) {
    DecodeArray *array = decodeArray;
    array->base = baseBitAddress;
    array->range = valueRange;
    array->count = elementCount;
}

int Polytrak2_GetPackedHighBitsSetElement(BitFieldSource *packedArray, int elementIndex) {
    const unsigned int width = packedArray->width;
    const unsigned int value = (unsigned int)Polytrak2_GetUnsignedArrayElement(packedArray, elementIndex);

    return (int)(value | (width < 32U ? ~0U << width : 0U));
}

/** Store a scalar word plus a three-word record by value. */
void Polytrak2_StoreWordAndTriple(void *destination, int wordValue, Triple tripleValue) {
    PolytrakWordAndTripleRecord *record = destination;
    record->wordValue = wordValue;
    record->tripleValue = tripleValue;
}
