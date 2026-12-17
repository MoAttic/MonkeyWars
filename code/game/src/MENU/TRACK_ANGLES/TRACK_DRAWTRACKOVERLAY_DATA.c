#include "include_asm.h"

/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_trackOverlayHeightUnsignedBias = 41F0000000000000 = 4294967296.0 */
const struct {
    double d0[1];
    unsigned int w1[10];
} k_TrackDrawtrackoverlayEncodedWords = {
    { 4294967296.0 },
    {
        0x4F000000, 0x3F800000, 0x437F0000, 0x4F000000,
        0x437F0000, 0x4F000000, 0x437F0000, 0x4F000000,
        0x437F0000, 0x4F000000,
    },
};
