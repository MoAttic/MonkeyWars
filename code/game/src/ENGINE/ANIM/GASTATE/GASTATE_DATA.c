#include "include_asm.h"

/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_rootMotionRestartUnsignedBias = 41F0000000000000 = 4294967296.0
   +0x08 g_rootMotionClampedRestartUnsignedBias = 41F0000000000000 = 4294967296.0
   +0x10 g_rootMotionEventRestartUnsignedBias = 41F0000000000000 = 4294967296.0
   +0x18 g_rootMotionPositionRestartUnsignedBias = 41F0000000000000 = 4294967296.0
   +0x20 g_rootMotionAngleRestartUnsignedBias = 41F0000000000000 = 4294967296.0 */
const struct {
    double d0[5];
    float w1[2];
} g_rootMotionRestartUnsignedBias_StorageWords = {
    { 4294967296.0, 4294967296.0, 4294967296.0, 4294967296.0, 4294967296.0 },
    { 9.587673e-05f, 9.587673e-05f },
};
