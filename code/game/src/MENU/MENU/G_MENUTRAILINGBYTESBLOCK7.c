

/* 80408CB0_27.CPP */
#if defined(VERSION_EU)
unsigned char g_MenuTrailingBytesBlock7[4] = { 0x0C, 0x10, 0x77, 0xE0 };
#endif

/* k_MenuSeparatedInstructionWords.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int func_802AD794_eu_x[3] = { 0xAFA20034U, 0x24020004U, 0x10620005U };
#endif
#endif
