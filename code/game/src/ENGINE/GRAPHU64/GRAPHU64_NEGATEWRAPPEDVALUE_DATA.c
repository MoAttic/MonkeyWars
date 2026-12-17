#include "include_asm.h"

/* 800C9A30.CPP */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_randomUnsignedFloatCorrection = 41F0000000000000 = 4294967296.0 */
/* The cartridge lays a double on 4 bytes, as the 32 bit build does: pack 4 keeps this table the size of its ROM symbol. */
#pragma pack(push, 4)
const struct {
    double d0[1];
    float w1[1];
} k_Graphu64NegatewrappedvalueEncodedWords = {
    { 4294967296.0 },
    { 3.051851e-05f },
};
#pragma pack(pop)

/* 800C9A3C.CPP */
const float g_graphu64_ArcCosConstantWords[5] = {
    -1023.0f, 1023.0f, 1023.0f, 3.1415927f, 3.1415927f,
};

/* 800C9A50.CPP */
/* ROM-grounded data: src/g_graphu64_IntegrateBoundedValueConstantWords_Graphu64NegatewrappedvalueData.c */
const float g_graphu64_IntegrateBoundedValueConstantWords[1] = {
    1.5f,
};

/* 800C9A54.CPP */
/* ROM-grounded data: src/g_graphu64_DecayToZeroConstantWords_us_rev1.c */
const float g_graphu64_DecayToZeroConstantWords_us_rev1[1] = {
    1.0f,
};

/* 800C9A58.CPP */
const float g_graphu64_WrappedValueBoundConstantWords_us_rev1[4] = {
    -3.1415927f, 6.2831855f, 3.1415927f, 6.2831855f,
};
