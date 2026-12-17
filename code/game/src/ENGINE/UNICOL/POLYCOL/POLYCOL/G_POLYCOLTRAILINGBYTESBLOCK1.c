

/* 802412C0_11.CPP */
#if defined(VERSION_EU)
unsigned char g_PolycolTrailingBytesBlock1[8] = { 0xAF, 0xB0, 0x00, 0x10, 0x50, 0x40, 0x00, 0x48 };
#endif

/* 802412C0_2.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
/* WRONG-SIZE sweep: real widths per the oracle (poll 11567). Values are the little-endian reading of the old image, so the native bytes are unchanged. */
struct {
    unsigned char b0[4];
} func_8024198C_eu_x = {
    {0x00, 0xA0, 0x80, 0x44},
};
#endif

/* 802624A0_17.CPP */
#if defined(VERSION_US)
unsigned char g_PolycolTrailingBytesBlock2[8] = { 0x00, 0x0B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x16 };
#endif
