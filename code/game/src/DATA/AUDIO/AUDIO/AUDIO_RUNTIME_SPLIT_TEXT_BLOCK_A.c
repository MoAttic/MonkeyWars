

/* 802B7058_32.CPP */
#if defined(VERSION_EU)
unsigned char g_AudioRuntimeSplitTextBlockATrailingBytesBlock3[4] = { 0x00, 0x80, 0x88, 0x21 };
#endif

/* 802BE040_21.CPP */
#if defined(VERSION_US)
unsigned char g_AudioRuntimeSplitTextBlockATrailingBytes[8] = { 0x06, 0x00, 0x00, 0x08, 0x00, 0x0F, 0x00, 0x00 };
#endif

/* 802BE040_50.CPP */
#if defined(VERSION_EU_X)
unsigned char g_AudioRuntimeSplitTextBlockATrailingBytesBlock1[12] = { 0x24, 0x84, 0x8F, 0xC0, 0x3C, 0x05, 0x80, 0x0D, 0x24, 0xA5, 0x8F, 0xC4 };
#endif

/* 802BE040_75.CPP */
#if defined(VERSION_US_REV1)
#ifndef RAGE_NO_SDK_AUDIO
unsigned char g_AudioRuntimeSplitTextBlockATrailingBytesBlock2[4] = { 0x14, 0x61, 0x00, 0x04 };
#endif
#endif
