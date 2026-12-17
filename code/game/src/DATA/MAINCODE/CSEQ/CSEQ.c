

/* 802AD544_11.CPP */
#if defined(VERSION_EU)
unsigned char g_CseqTrailingBytesBlock2[4] = { 0x00, 0x02, 0x1C, 0x03 };
#endif

/* 802AFEEC_18.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
#ifndef RAGE_NO_SDK_AUDIO
unsigned char g_CseqTrailingBytesBlock3[4] = { 0x10, 0xC0, 0x00, 0x0C };
#endif
#endif

/* 802AFEEC_9.CPP */
