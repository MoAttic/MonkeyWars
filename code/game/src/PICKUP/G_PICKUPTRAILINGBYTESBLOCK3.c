

/* 802ABDBC_4.CPP */
#if defined(VERSION_EU_X)
unsigned char g_PickupTrailingBytes[4] = { 0x8E, 0x45, 0x05, 0xDC };
#endif

/* 802B243C_11.CPP */
#if defined(VERSION_US_REV1)
#ifndef RAGE_NO_SDK_AUDIO
unsigned char g_PickupTrailingBytesBlock3[12] = { 0x8C, 0x44, 0x00, 0x0C, 0x8C, 0x82, 0x00, 0x08, 0x00, 0x40, 0xF8, 0x09 };
#endif
#endif

/* 802B243C_6.CPP */
#if defined(VERSION_EU)
unsigned char g_PickupTrailingBytesBlock2[12] = { 0x42, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
#endif

/* 802B2D5C_6.CPP */
#if defined(VERSION_US)
unsigned char g_PickupTrailingBytesBlock6[4] = { 0x00, 0x00, 0x0A, 0x00 };
#endif
