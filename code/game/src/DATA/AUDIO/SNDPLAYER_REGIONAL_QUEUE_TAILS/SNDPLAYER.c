

/* 802B243C_9.CPP */
#if defined(VERSION_EU)
unsigned char g_SndplayerTrailingBytesBlock3[8] = { 0x21, 0x8C, 0xFF, 0xFF, 0x08, 0x0A, 0xB6, 0x31 };
#endif

/* 802B2D5C_8.CPP */
#if defined(VERSION_US)
unsigned char g_SndplayerTrailingBytesBlock7[8] = { 0x00, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x13 };
#endif

/* 802B3128_21.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int func_802B3288_eu_x[2] = { 0x24110002U, 0x3C12800EU };
#endif
#endif
