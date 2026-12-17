

/* 8042FBEC_10.CPP */
#if defined(VERSION_EU)
unsigned char g_FrontendTrailingBytesBlock11[8] = { 0x00, 0x73, 0x18, 0x21, 0x00, 0x03, 0x18, 0xC0 };
#endif

/* k_FrontendLegacySplitWords.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int func_802B0204_eu_x[3] = { 0x34420001U, 0xA2220037U, 0xC7A0003CU };
#endif
#endif
