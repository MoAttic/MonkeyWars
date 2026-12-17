

/* 802B7058_38.CPP */
#if defined(VERSION_EU)
unsigned char g_AudioTrailingBytesBlock20[4] = { 0x08, 0x0A, 0xE0, 0x81 };
#endif

/* 802BE040_60.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int func_802B9C24_eu_x[3] = { 0xAFB10034U, 0xAFB00030U, 0x8C420000U };
#endif
#endif

/* 802BE040_8.CPP */
#if defined(VERSION_US)
unsigned char g_AudioTrailingBytesBlock8[12] = { 0x0A, 0x43, 0x56, 0x65, 0x63, 0x74, 0x6F, 0x72, 0x33, 0x5F, 0x74, 0x08 };
#endif
