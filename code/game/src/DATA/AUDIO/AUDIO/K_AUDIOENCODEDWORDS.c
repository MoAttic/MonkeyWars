

/* 802B7058_47.CPP */
#if defined(VERSION_EU)
unsigned char g_AudioTrailingBytesBlock24[8] = { 0x02, 0x40, 0x30, 0x21, 0x1A, 0xA0, 0x00, 0x07 };
#endif

/* 802BE040_69.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int func_802BA3AC_eu_x[1] = { 0x02021025U };
#endif
#endif

/* AudioEncodedWordsUs.CPP */
#if defined(VERSION_US)
/* Data separated from executable functions by the legacy split layout. */
unsigned int k_AudioEncodedWords[1] = { 0x001A5745U };
#endif
