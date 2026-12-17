

/* 802BE040_47.CPP */
#if defined(VERSION_EU)
unsigned char g_AudioTrailingBytesBlock10[4] = { 0x44, 0x02, 0x18, 0x00 };
#endif

/* g_AudioSeparatedWordEuXUsRev1.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int func_802B315C_eu_x[1] = { 0x8E020000U };
#endif
#endif
