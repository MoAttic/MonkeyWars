

/* 802C0390_12.CPP */
#if defined(VERSION_EU)
unsigned char g_ResetglobalintmaskTrailingBytesBlock1[8] = { 0x00, 0x12, 0x10, 0x40, 0x30, 0x42, 0xFF, 0xFF };
#endif

/* RESETGLOBALINTMASK_SPLIT_LAYOUT_WORDS.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int func_802B76D8_eu_x[2] = { 0xB8890007U, 0xA88A0008U };
#endif
#endif
