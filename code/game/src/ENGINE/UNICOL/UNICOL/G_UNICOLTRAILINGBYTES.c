

/* 8023EEF0_15.CPP */
#if defined(VERSION_EU)
unsigned char g_UnicolTrailingBytesBlock4[4] = { 0xC7, 0xB4, 0x00, 0x50 };
#endif

/* 8023EEF0_6.CPP */
#if defined(VERSION_EU_X)
unsigned char g_UnicolTrailingBytes[12] = { 0x2C, 0x42, 0x00, 0x02, 0x10, 0x40, 0x00, 0x59, 0x00, 0x60, 0x90, 0x21 };
#endif

/* 80254CE4_4.CPP */
#if defined(VERSION_US_REV1)
/* WRONG-SIZE sweep: real widths per the oracle (poll 20919). Values are the little-endian reading of the old image, so the native bytes are unchanged. */
struct {
    unsigned short h0;
    unsigned short h2;
    unsigned short h4;
    unsigned short h6;
} g_UnicolTrailingBytesBlock9 = {
    0x0524,
    0x1800,
    0x090C,
    0x1057,
};
#endif

/* 8025DE50.CPP */
#if defined(VERSION_US)
unsigned char g_UnicolTrailingBytesBlock11[4] = { 0x08, 0x00, 0x06, 0x00 };
#endif
