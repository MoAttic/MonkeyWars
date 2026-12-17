

/* 802C0390_10.CPP */
#if defined(VERSION_EU)
unsigned char g_RecvmesgTrailingBytesBlock1[12] = { 0x3C, 0x05, 0x80, 0x0D, 0x24, 0xA5, 0x83, 0xE4, 0x0C, 0x0A, 0xEB, 0xBC };
#endif

/* RECVMESG.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
#ifndef RAGE_NO_SDK_AUDIO
unsigned int func_802B758C_eu_x[1] = { 0x8CAA0008U };
#endif
#endif
