#include "include_asm.h"

/* ROM-grounded data: src/k_TrackDrawtrackoverlayEncodedWordsBlock1Source.c */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_trackOverlayWidthUnsignedBias = 41F0000000000000 = 4294967296.0 */
/* The cartridge lays a double on 4 bytes, as the 32 bit build does: pack 4 keeps this table the size of its ROM symbol. */
#pragma pack(push, 4)
const struct {
    double d0[1];
    unsigned int w1[1];
} k_TrackDrawtrackoverlayEncodedWordsBlock1 = {
    { 4294967296.0 },
    { 0x4F000000 },
};
#pragma pack(pop)
