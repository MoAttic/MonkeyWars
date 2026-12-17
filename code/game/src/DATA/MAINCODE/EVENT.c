

/* 802AFEEC_13.CPP */
#if defined(VERSION_EU)
unsigned char g_EventTrailingBytesBlock1[8] = { 0x24, 0x06, 0x00, 0x01, 0x3C, 0x07, 0x80, 0x0D };
#endif

/* g_EventEncodedWords_Event.CPP */
#if defined(VERSION_US_REV1)
/* ROM-grounded data: func_8023D008_eu_x_padding_3DBB8 */
/* WRONG-SIZE sweep: real widths per the oracle (poll 11153). Values are the little-endian reading of the old image, so the native bytes are unchanged. */
struct {
    unsigned char b0[8];
} g_EventEncodedWords = {
    {0xE9, 0xC7, 0x09, 0x0C, 0x21, 0x30, 0x20, 0x02},
};
#endif
