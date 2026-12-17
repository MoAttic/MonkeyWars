#include "include_asm.h"

#if defined(VERSION_DE) || defined(VERSION_US)
#if defined(VERSION_DE)
unsigned int func_80210248_eu_padding_10E28[2] = {
    0x48478600, 0xE4EAB100,
};
#endif
#if defined(VERSION_US)
char func_80210248_eu_padding_10E28[8] =
    "Requ\004.eo";
#endif
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: func_80210248_eu_padding_10E28 */
/* WRONG-SIZE sweep: real widths per the oracle (poll 7922). Values are the little-endian reading of the old image, so the native bytes are unchanged. */
struct {
    unsigned char b0[8];
} g_NavCheckcloseattackrouteEncodedWordsBlock2 = {
    {0x01, 0x00, 0x62, 0x04, 0x03, 0x00, 0x62, 0x24},
};
#endif
