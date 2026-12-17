#if defined(VERSION_US_REV1)
/* WRONG-SIZE sweep: the oracle holds all 24 bytes as six words (poll 1); values are the little-endian reading of the old text, so the native bytes are unchanged. */
const struct {
    unsigned int w0[6];
} s_ItemmenuRestorebootmemoryPressorTCDecompressorText = {
    {0x73657270, 0x5F726F73, 0x44430D74, 0x6D6F6365, 0x73657270, 0x00726F73},
};
#endif
