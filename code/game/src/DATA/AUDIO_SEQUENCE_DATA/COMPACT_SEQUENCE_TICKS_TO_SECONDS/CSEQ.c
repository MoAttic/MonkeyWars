#include "include_asm.h"

/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_compressedTicksToSecondsTempoUnsignedBias = 41F0000000000000 = 4294967296.0
   +0x08 g_compressedTicksToSecondsDivisionUnsignedBias = 41F0000000000000 = 4294967296.0 */
/* The cartridge lays a double on 4 bytes, as the 32 bit build does: pack 4 keeps this table the size of its ROM symbol. */
#pragma pack(push, 4)
const struct {
    double d0[2];
    float w1[1];
} g_alCSeqTicksToSecConstantsUsRev1 = {
    { 4294967296.0, 4294967296.0 },
    { 1000000.0f },
};
#pragma pack(pop)
