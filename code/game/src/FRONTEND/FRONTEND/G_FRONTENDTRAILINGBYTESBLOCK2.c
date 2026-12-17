

/* 80408CB0_35.CPP */
#if defined(VERSION_EU)
unsigned char g_FrontendTrailingBytesBlock2[8] = { 0x3C, 0x02, 0x80, 0x0F, 0x8C, 0x42, 0x0C, 0xB0 };
#endif

/* FRONTEND_LEGACY_SPLIT_DATA_WORD.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int func_802AED8C_eu_x[1] = { 0x32C200FFU };
#endif
#endif
