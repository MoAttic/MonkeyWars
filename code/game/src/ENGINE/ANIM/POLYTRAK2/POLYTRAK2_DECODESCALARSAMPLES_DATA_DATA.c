#include "include_asm.h"

/* ROM-grounded data: src/g_packedScalarUnsignedBias_StorageWords.c */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_packedScalarUnsignedBias = 41F0000000000000 = 4294967296.0 */
const double g_packedScalarUnsignedBias_StorageWords[1] = {
    4294967296.0,
};
