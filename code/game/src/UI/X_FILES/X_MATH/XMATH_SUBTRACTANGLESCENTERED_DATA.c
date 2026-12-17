#include "include_asm.h"
#include "COMMON/OBJRECAT3CV2.H"

#if !(defined(VERSION_US_REV1))
#if defined(VERSION_DE)
const unsigned short k_xmathSubtractanglescenteredDataConstantWords[28] = {
    0x4019, 0x21FB, 0x8000, 0x0000, 0x40C9, 0x0FDC, 0x40C9, 0x0FDC, 0x4049, 0x0FDB, 0x4049, 0x0FDB,
    0x41C9, 0x0FDC, 0xC1C9, 0x0FDC, 0x4019, 0x21FB, 0x8000, 0x0000, 0x40C9, 0x0FDC, 0x40C9, 0x0FDC,
    0x4049, 0x0FDB, 0x3F80, 0x0000,
};
#endif
#if defined(VERSION_EU)
const unsigned short k_xmathSubtractanglescenteredDataConstantWords[28] = {
    0x4019, 0x21FB, 0x8000, 0x0000, 0x40C9, 0x0FDC, 0x40C9, 0x0FDC, 0x4049, 0x0FDB, 0x4049, 0x0FDB,
    0x41C9, 0x0FDC, 0xC1C9, 0x0FDC, 0x4019, 0x21FB, 0x8000, 0x0000, 0x40C9, 0x0FDC, 0x40C9, 0x0FDC,
    0x4049, 0x0FDB, 0x3F80, 0x0000,
};
#endif
#if defined(VERSION_EU_X)
const unsigned short k_xmathSubtractanglescenteredDataConstantWords[28] = {
    0x4019, 0x21FB, 0x8000, 0x0000, 0x40C9, 0x0FDC, 0x40C9, 0x0FDC, 0x4049, 0x0FDB, 0x4049, 0x0FDB,
    0x41C9, 0x0FDC, 0xC1C9, 0x0FDC, 0x4019, 0x21FB, 0x8000, 0x0000, 0x40C9, 0x0FDC, 0x40C9, 0x0FDC,
    0x4049, 0x0FDB, 0x3F80, 0x0000,
};
#endif
#if defined(VERSION_US)
const unsigned short k_xmathSubtractanglescenteredDataConstantWords[28] = {
    0x4019, 0x21FB, 0x8000, 0x0000, 0x40C9, 0x0FDC, 0x40C9, 0x0FDC, 0x4049, 0x0FDB, 0x4049, 0x0FDB,
    0x41C9, 0x0FDC, 0xC1C9, 0x0FDC, 0x4019, 0x21FB, 0x8000, 0x0000, 0x40C9, 0x0FDC, 0x40C9, 0x0FDC,
    0x4049, 0x0FDB, 0x3F80, 0x0000,
};
#endif
#endif

#if defined(VERSION_US_REV1)
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 k_xmathCenteredAnglePeriodDouble = 401921FB80000000 = 6.283185958862305 */
/* The cartridge lays a double on 4 bytes, as the 32 bit build does: pack 4 keeps this table the size of its ROM symbol. */
#pragma pack(push, 4)
const struct {
    double d0[1];
    unsigned int w1[3];
} k_xmathSubtractanglescenteredDataFloatConstantWords = {
    { 6.283185958862305 },
    { 0x40C90FDC, 0x40C90FDC, 0x40490FDB },
};
#pragma pack(pop)

/* +0x0C (0x800CAE20) k_xmathVectorAnglePeriodDouble = 401921FB80000000 = 6.283185958862305, the period
   XMath_SubtractAnglesCentered's wrap passes to FloatModulo (ldc1 at 0x8029F220); the object starts 4 bytes past an
   8-byte boundary, so the double member keeps the word alignment the cartridge layout has. */
const struct {
    unsigned int w0[3];
    double d1[1] __attribute__((packed, aligned(4)));
    unsigned int w2[3];
} k_xmathSubtractanglescenteredDataFloatConstantWordsBlock1 = {
    { 0x40490FDB, 0x41C90FDC, 0xC1C90FDC },
    { 6.283185958862305 },
    { 0x40C90FDC, 0x40C90FDC, 0x40490FDB },
};

/* ROM-grounded data: src/k_XmathSubtractanglescenteredOneWords_XmathSubtractanglescenteredData.c */
const float k_XmathSubtractanglescenteredOneWords[1] = {
    1.0f,
};
#endif
