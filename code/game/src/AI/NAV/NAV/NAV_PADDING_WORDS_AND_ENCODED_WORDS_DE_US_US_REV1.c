#include "include_asm.h"

#if defined(VERSION_DE) || defined(VERSION_US)
#if defined(VERSION_DE)
unsigned short func_8020D364_de_padding_DF64[6] = {
    0xA66B, 0xFB05, 0x9FA5, 0x010A, 0xA069, 0x8DCD,
};
#endif
#if defined(VERSION_US)
unsigned int func_8020D364_de_padding_DF64[3] = {
    0x06000000, 0x00000E6D, 0x5F486569,
};
#endif
#endif

#if defined(VERSION_US_REV1)
/* WRONG-SIZE sweep: real widths per the oracle (poll 7922). Values are the little-endian reading of the old image, so the native bytes are unchanged. */
struct {
    unsigned int w0[1];
    unsigned char b4[8];
} g_NavEncodedWordsBlock6 = {
    {0x46800860},
    {0x42, 0x08, 0x03, 0x46, 0x0C, 0x80, 0x01, 0x3C},
};
#endif
