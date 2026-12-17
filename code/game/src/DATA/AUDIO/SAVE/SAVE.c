

/* 802B63E4_6.CPP */
#if defined(VERSION_EU)
unsigned char g_SaveTrailingBytesBlock1[12] = { 0x92, 0x22, 0x00, 0x31, 0x14, 0x50, 0x00, 0x09, 0x00, 0x00, 0x00, 0x00 };
#endif

/* 802BA5F0.CPP */
#if defined(VERSION_US)
unsigned char s_weapText[4] = { 0x57, 0x65, 0x61, 0x70 };
#endif

/* 802BA5F0_25.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int g_SaveWords1[2] = { 0x8FB00010U, 0x03E00008U };
#endif
#endif
