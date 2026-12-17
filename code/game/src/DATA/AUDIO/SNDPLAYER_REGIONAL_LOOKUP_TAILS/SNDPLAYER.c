

/* 802B3128_5.CPP */
#if defined(VERSION_EU)
unsigned char g_SndplayerTrailingBytesBlock9[8] = { 0x01, 0x4A, 0x50, 0x21, 0x00, 0x0A, 0x7A, 0x02 };
#endif

/* 802B7488_2.CPP */
#if defined(VERSION_US)
char g_SndplayerTrailingBytesBlock13[8] = "eLookXR";
#endif

/* 802BA5F0_18.CPP */
#if defined(VERSION_EU_X)
unsigned char g_SndplayerTrailingBytesBlock15[12] = { 0x8C, 0x63, 0x0A, 0xC0, 0x27, 0xBD, 0xFF, 0xD8, 0xAF, 0xBF, 0x00, 0x20 };
#endif

/* 802BE040_55.CPP */
#if defined(VERSION_US_REV1)
#ifndef RAGE_NO_SDK_AUDIO
unsigned char g_SndplayerTrailingBytesBlock14[8] = { 0x24, 0x11, 0xFF, 0xFF, 0x3C, 0x05, 0x04, 0x00 };
#endif
#endif
