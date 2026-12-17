#include "include_asm.h"

#if defined(VERSION_US)
unsigned int func_802131D8_de_padding_13DD8[2] = {
    0x52000030, 0x07000010,
};
#endif

#if defined(VERSION_DE) || defined(VERSION_US_REV1)
/* ROM-grounded data: func_802131D8_de_padding_13DD8 */
#ifdef VERSION_DE
unsigned int g_NavResetobjectarrivalchaseEncodedWords[2] = {
    0x8C430004, 0x8C440008,
};
#endif
#ifdef VERSION_US_REV1
/* WRONG-SIZE sweep: real widths per the oracle (poll 7922). Values are the little-endian reading of the old image, so the native bytes are unchanged. */
struct {
    unsigned char b0[4];
    unsigned int w4[1];
} g_NavResetobjectarrivalchaseEncodedWords = {
    {0x30, 0x00, 0x22, 0x8E},
    {0x10400006},
};
#endif
#endif
