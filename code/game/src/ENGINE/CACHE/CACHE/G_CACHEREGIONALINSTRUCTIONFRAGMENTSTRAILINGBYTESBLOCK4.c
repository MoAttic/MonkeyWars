

/* 80254CE4_10.CPP */
#if defined(VERSION_EU)
unsigned char g_CacheRegionalInstructionFragmentsTrailingBytesBlock3[8] = { 0x27, 0xBD, 0x00, 0x40, 0x27, 0xBD, 0xFF, 0x98 };
#endif

/* 80254CE4_11.CPP */
#if defined(VERSION_EU_X)
unsigned char g_CacheRegionalInstructionFragmentsTrailingBytesBlock4[8] = { 0xAF, 0xBF, 0x00, 0x1C, 0xAF, 0xB2, 0x00, 0x18 };
#endif

/* 80254CE4_9.CPP */
#if defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
/* WRONG-SIZE sweep: real widths per the oracle (poll 20919). Values are the little-endian reading of the old image, so the native bytes are unchanged. */
struct {
    unsigned short h0;
    unsigned short h2;
    unsigned short h4;
    unsigned short h6;
} g_EngineCacheRetainedWords1 = {
    0x08DC,
    0x0C0B,
    0x0000,
    0x0000,
};
#endif

/* 8028FD2C.CPP */
#if defined(VERSION_US)
unsigned char g_CacheRegionalInstructionFragmentsTrailingBytesBlock18[8] = { 0x6C, 0x6C, 0x69, 0x73, 0x69, 0x6F, 0x6E, 0x52 };
#endif
