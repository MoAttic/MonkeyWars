

/* 802909E0_2.CPP */
/* 802909E0_2.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#if defined(VERSION_EU_X)
unsigned int g_GameFlowOnworldviewdrawLinkGapWords[2] = { 0x3C028015U, 0x2442C8C0U };
#elif defined(VERSION_US_REV1)
unsigned int g_GameFlowOnworldviewdrawLinkGapWords[2] = { 0x3C028014U, 0x24426980U };
#endif
#endif

/* 80296FF8_4.CPP */
#if defined(VERSION_EU)
unsigned char g_GameFlowOnworldviewdrawTrailingBytesBlock1[8] = { 0xAC, 0xE6, 0x00, 0x08, 0x16, 0x20, 0x00, 0x19 };
#endif

/* 802909E0_4.CPP */
#if defined(VERSION_DE)
unsigned char g_GameFlowOnworldviewdrawTrailingBytes[8] = { 0x8C, 0x82, 0x00, 0x20, 0x8F, 0xA3, 0x00, 0x10 };
#endif
