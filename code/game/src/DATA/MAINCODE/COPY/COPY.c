

/* 802AFEEC_15.CPP */
#if defined(VERSION_EU)
unsigned char g_CopyTrailingBytesBlock3[8] = { 0x14, 0xC0, 0x00, 0x6F, 0x24, 0x02, 0x00, 0x01 };
#endif

/* g_CopyWords2_Copy.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: func_802566E8_de_padding_57308 */
/* WRONG-SIZE sweep: real widths per the oracle (poll 20919). Values are the little-endian reading of the old image, so the native bytes are unchanged. */
struct {
    unsigned char b0[8];
} g_CopyWords2 = {
    {0x01, 0x00, 0x05, 0x24, 0x48, 0x2B, 0x44, 0x8E},
};
#endif
