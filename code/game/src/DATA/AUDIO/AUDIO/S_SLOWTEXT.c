

/* 802B7058_44.CPP */
#if defined(VERSION_EU)
unsigned char g_SSlowtextTrailingBytes[8] = { 0x0C, 0x0A, 0xE1, 0xD8, 0x27, 0xA7, 0x00, 0x18 };
#endif

/* 802BE040_63.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int func_802B9E94_eu_x[3] = { 0xAE670000U, 0x8FB90010U, 0x35AD0034U };
#endif
#endif

/* 802BFD80_6.CPP */
#if defined(VERSION_US)
unsigned char s_slowText[4] = { 0x53, 0x6C, 0x6F, 0x77 };
#endif
