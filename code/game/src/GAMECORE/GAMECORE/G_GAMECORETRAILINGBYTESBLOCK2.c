#include "include_asm.h"

/* 802BE040_19.CPP */
#if defined(VERSION_EU)
unsigned char g_GamecoreTrailingBytesBlock2[12] = { 0x27, 0xA5, 0x00, 0x18, 0x27, 0xA6, 0x00, 0x1A, 0x8F, 0xA8, 0x00, 0x54 };
#endif

/* 802C0390_18.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int func_802BB6A8_eu_x[1] = { 0x445BF800U };
#endif
#endif

#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* ROM-grounded data: func_802BB6A8_eu_x_padding_C10BC */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int k_GamecoreZeroWords[1] = {
    0x00000000,
};
#endif
#endif

/* k_GamecoreZeroWords_Gamecore3.CPP */
