

/* 802ABDBC_4.CPP */
#if defined(VERSION_EU_X)
unsigned char g_PickupTrailingBytes[4] = { 0x8E, 0x45, 0x05, 0xDC };
#endif

/* 802B243C_11.CPP */
#if defined(VERSION_US_REV1)
#endif

/* 802B243C_6.CPP */
#if defined(VERSION_EU)
unsigned char g_PickupTrailingBytesBlock2[12] = { 0x42, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };
#endif

/* 802B2D5C_6.CPP */
#if defined(VERSION_US)
unsigned char g_PickupTrailingBytesBlock6[4] = { 0x00, 0x00, 0x0A, 0x00 };
#endif
