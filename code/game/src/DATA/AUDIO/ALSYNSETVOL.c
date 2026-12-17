

/* 8025DE50_18.CPP */
#if defined(VERSION_EU)
unsigned char g_AlsynsetvolTrailingBytesBlock2[8] = { 0x24, 0xC2, 0x00, 0x01, 0xAC, 0xE2, 0x00, 0x18 };
#endif

/* 8025DE50_24.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#if defined(VERSION_EU_X)
unsigned int func_802B39C4_eu_x[3] = { 0x3C01800DU, 0xD4238BB0U, 0x24830012U };
#elif defined(VERSION_US_REV1)
#ifndef RAGE_NO_SDK_AUDIO
unsigned int func_802B39C4_eu_x[3] = { 0x3C01800DU, 0xD423C840U, 0x24830012U };
#endif
#endif
#endif

/* 802B243C.CPP */
#if defined(VERSION_US)
unsigned char g_AlsynsetvolTrailingBytes[4] = { 0x00, 0x00, 0x0D, 0x70 };
#endif
