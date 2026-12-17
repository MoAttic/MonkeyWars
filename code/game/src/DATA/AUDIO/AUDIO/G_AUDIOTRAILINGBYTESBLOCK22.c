

/* 802B7058_45.CPP */
#if defined(VERSION_EU)
unsigned char g_AudioTrailingBytesBlock22[8] = { 0x3C, 0x07, 0x80, 0x15, 0x24, 0xE7, 0x73, 0x30 };
#endif

/* 802BE040_66.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#if defined(VERSION_EU_X)
unsigned int func_802BA068_eu_x[2] = { 0x3C04800EU, 0x8C840AB0U };
#elif defined(VERSION_US_REV1)
#ifndef RAGE_NO_SDK_AUDIO
unsigned int func_802BA068_eu_x[2] = { 0x3C04800EU, 0x8C8492A0U };
#endif
#endif
#endif

/* 802C0390_3.CPP */
#if defined(VERSION_US)
unsigned char g_AudioTrailingBytesBlock14[8] = { 0x00, 0x00, 0x00, 0x00, 0x11, 0x43, 0x50, 0x6C };
#endif
