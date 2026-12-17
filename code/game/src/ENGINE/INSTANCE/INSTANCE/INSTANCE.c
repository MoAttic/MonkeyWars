

/* 8024E914_11.CPP */
#if defined(VERSION_DE)
unsigned char g_InstanceTrailingBytes[12] = { 0xAF, 0xB0, 0x00, 0x60, 0x00, 0xC0, 0x80, 0x21, 0xAF, 0xB3, 0x00, 0x6C };
#endif

/* 8024E914_12.CPP */
/* 8024E914_12.CPP */
#if defined(VERSION_EU)
unsigned char g_InstanceTrailingBytesBlock1[12] = { 0xAF, 0xA0, 0x00, 0x10, 0x8E, 0x28, 0x00, 0x1C, 0x8E, 0x29, 0x00, 0x20 };
#endif

/* 8024E914_2.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
/* WRONG-SIZE sweep: real widths per the oracle (poll 20759). Values are the little-endian reading of the old image, so the native bytes are unchanged. */
struct {
    unsigned char b0[12];
} g_actorHeaderSplitTextEuX = {
    {0x21, 0x98, 0xE0, 0x00, 0x00, 0x00, 0x20, 0xA2, 0x08, 0x00, 0x43, 0x96},
};
#endif

/* 8028469C_19.CPP */
#if defined(VERSION_US)
unsigned char g_InstanceTrailingBytesBlock2[4] = { 0x65, 0x04, 0x2E, 0x65 };
#endif
