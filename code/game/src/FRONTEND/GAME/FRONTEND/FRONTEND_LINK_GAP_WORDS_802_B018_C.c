

/* 80423280_54.CPP */
#if defined(VERSION_EU)
unsigned char g_FrontendLinkGapWordsB018CTrailingBytes[8] = { 0x46, 0x01, 0x00, 0x00, 0x3C, 0x01, 0x80, 0x0F };
#endif

/* g_frontendLinkGapWords.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int g_frontendLinkGapWords[1] = { 0x00151100U };
#endif
#endif
