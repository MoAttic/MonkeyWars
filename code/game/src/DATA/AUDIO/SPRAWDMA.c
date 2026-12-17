

/* 802BE040_46.CPP */
#if defined(VERSION_EU)
unsigned char g_SprawdmaTrailingBytesBlock1[4] = { 0xAC, 0x62, 0x00, 0x00 };
#endif

/* g_SprawdmaSeparatedCodeWord.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int func_802B310C_eu_x[1] = { 0x34A50800U };
#endif
#endif
