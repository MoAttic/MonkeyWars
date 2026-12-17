

/* 802B2D5C_12.CPP */
#if defined(VERSION_EU)
unsigned char g_SndplayerTrailingBytesBlock5[8] = { 0x00, 0x00, 0x00, 0x00, 0x31, 0x33, 0xFF, 0x00 };
#endif

/* 802B3128_13.CPP */
#if defined(VERSION_US)
unsigned char g_SndplayerTrailingBytesBlock10[4] = { 0x20, 0x00, 0x00, 0x00 };
#endif

/* 802B63E4_11.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
#ifndef RAGE_NO_SDK_AUDIO
unsigned char g_SndplayerTrailingBytesBlock12[8] = { 0x14, 0x40, 0xFF, 0xE4, 0x25, 0x08, 0x00, 0x04 };
#endif
#endif

/* 802B63E4_14.CPP */
