#include "include_asm.h"

#if defined(VERSION_DE)
unsigned int func_8020EF74_eu_x_padding_FB54[3] = {
    0xD0547742, 0x976C84BA, 0x7231A1E8,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: func_8020EF74_eu_x_padding_FB54 */
/* WRONG-SIZE sweep: real widths per the oracle (poll 7922). Values are the little-endian reading of the old image, so the native bytes are unchanged. */
struct {
    unsigned int w0[2];
    unsigned char b8[4];
} g_coreRuntimeSplitInstructionWordsUsRev1 = {
    {0x1C400025, 0x00000000},
    {0x51, 0xD1, 0x09, 0x0C},
};
#endif
