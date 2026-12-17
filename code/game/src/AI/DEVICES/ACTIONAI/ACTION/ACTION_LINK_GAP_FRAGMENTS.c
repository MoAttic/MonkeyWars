#include "include_asm.h"

/* 80204E78_2.CPP */
#if defined(VERSION_US)
unsigned int func_802050B4_eu_x_padding_5C94[3] = {
    0x00080008, 0x000C0000, 0x0000000A,
};
#endif

#if defined(VERSION_US_REV1)
/* WRONG-SIZE sweep: real widths per the oracle (poll 7920). Values are the little-endian reading of the old image, so the native bytes are unchanged. */
struct {
    unsigned int w0[2];
    unsigned char b8[4];
} g_actionLinkGapWords = {
    {0xC44C000C, 0xC44E0010},
    {0xC0, 0xD2, 0x09, 0x0C},
};
#endif

/* 80208000_13.CPP */
#if defined(VERSION_EU) || defined(VERSION_EU_X)
#if defined(VERSION_EU)
unsigned int func_8020D364_de_padding_DF84[3] = {
    0x24020064, 0xAE0200A0, 0x2402FFFF,
};
#endif
#if defined(VERSION_EU_X)
unsigned int func_8020D364_de_padding_DF84[3] = {
    0x46800860, 0x46030842, 0x3C01800C,
};
#endif
#endif
