

/* 80231F5C_14.CPP */
/* 80231F5C_14.CPP */
#if defined(VERSION_EU_X) || defined(VERSION_US_REV1)
/* Data separated from executable functions by the legacy split layout. */
/* WRONG-SIZE sweep: real widths per the oracle (poll 9885). Values are the little-endian reading of the old image, so the native bytes are unchanged. */
struct {
    unsigned char b0[2];
    unsigned short h2;
    unsigned short h4;
    unsigned short h6;
} func_80233808_eu_x = {
    {0x00, 0x08},
    0x4482,
    0x0861,
    0x4680,
};
#endif

/* 8023A284_13.CPP */
#if defined(VERSION_EU)
unsigned char g_WeaponTrailingBytesBlock1[12] = { 0xAE, 0x00, 0x02, 0xA4, 0x0C, 0x09, 0x15, 0xEA, 0xAE, 0x00, 0x02, 0xA8 };
#endif

/* 80254CE4_8.CPP */
#if defined(VERSION_US)
unsigned char g_WeaponTrailingBytesBlock2[8] = { 0x65, 0x5F, 0x73, 0x02, 0x6D, 0x71, 0x1C, 0x00 };
#endif

/* 80231F5C_16.CPP */
#if defined(VERSION_DE)
unsigned char g_WeaponTrailingBytes[8] = { 0xC6, 0x01, 0x00, 0x04, 0xC6, 0x00, 0x00, 0x08 };
#endif
