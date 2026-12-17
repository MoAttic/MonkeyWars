

/* 802412C0_4.CPP */
#if defined(VERSION_EU)
unsigned char g_UnicolTrailingBytesBlock6[4] = { 0xAF, 0xB1, 0x00, 0x24 };
#endif

/* 802412C0_9.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
/* WRONG-SIZE sweep: real widths per the oracle (poll 11567). Values are the little-endian reading of the old image, so the native bytes are unchanged. */
struct {
    unsigned char b0[8];
} func_80243AC8_eu_x = {
    {0x1C, 0x00, 0x00, 0xAE, 0x1C, 0x02, 0xA2, 0x8F},
};
#endif

/* 80275E44_7.CPP */
#if defined(VERSION_US)
unsigned char g_UnicolTrailingBytesBlock12[12] = { 0x00, 0x00, 0x96, 0x0D, 0x00, 0x08, 0x00, 0x18, 0x00, 0x00, 0x00, 0x00 };
#endif
