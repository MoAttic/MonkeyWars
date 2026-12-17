

/* 80408CB0_31.CPP */
#if defined(VERSION_EU)
unsigned char g_AchieveMatchSetupRegionalLinkWordsTrailingBytes[8] = { 0x08, 0x10, 0x87, 0x99, 0x00, 0x00, 0x10, 0x21 };
#endif

/* g_AchieveMatchSetupRegionalLinkWords.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#if defined(VERSION_EU_X)
unsigned int func_802AE308_eu_x[2] = { 0x0C0AC0EDU, 0xA7A20010U };
#elif defined(VERSION_US_REV1)
#ifndef RAGE_NO_SDK_AUDIO
unsigned int func_802AE308_eu_x[2] = { 0x0C0AD469U, 0xA7A20010U };
#endif
#endif
#endif
