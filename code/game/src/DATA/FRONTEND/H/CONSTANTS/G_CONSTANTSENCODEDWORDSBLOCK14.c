
#if defined(VERSION_US_REV1)
/* Text, not words: three one-byte labels (0x02, 0x03, 0x04), each in a four-byte cell, pointed at by the label slots
   at 0x800D7A60, 0x800D7A64 and 0x800D7A68. Kept as bytes so a little-endian host reads them in ROM order. */
char g_ConstantsEncodedWordsBlock14[12] __attribute__((aligned(4))) = {
    2, 0, 0, 0, 3, 0, 0, 0, 4, 0, 0, 0,
};
#endif
