

/* 802B7058_41.CPP */
#if defined(VERSION_EU)
unsigned char g_SApontextTrailingBytes[4] = { 0x88, 0xA8, 0x00, 0x04 };
#endif

/* 802BE040_61.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int func_802B9D18_eu_x[2] = { 0x00571021U, 0x00021080U };
#endif
#endif

/* 802BFD80_3.CPP */
#if defined(VERSION_US)
unsigned char s_aponText[4] = { 0x61, 0x70, 0x6F, 0x6E };
#endif
