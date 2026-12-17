#include "include_asm.h"

#if defined(VERSION_DE) || defined(VERSION_US)
#if defined(VERSION_DE)
unsigned int func_80210198_eu_padding_10D78[2] = {
    0x7235699E, 0xB7FD4342,
};
#endif
#if defined(VERSION_US)
char func_80210198_eu_padding_10D78[8] =
    "PAWN_PLA";
#endif
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: func_80210198_eu_padding_10D78 */
/* WRONG-SIZE sweep: real widths per the oracle (poll 7922). Values are the little-endian reading of the old image, so the native bytes are unchanged. */
struct {
    unsigned char b0[8];
} g_NavRequestrandomarmedweaponEncodedWords = {
    {0x18, 0x03, 0x02, 0xAE, 0x64, 0x00, 0x02, 0x8E},
};
#endif
