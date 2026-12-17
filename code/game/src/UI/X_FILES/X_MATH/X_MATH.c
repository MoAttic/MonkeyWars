#include "include_asm.h"
#include "COMMON/OBJRECAT3CV2.H"

#if !(defined(VERSION_US_REV1))
const float k_xMathFloatConstantWords[5] = {
    1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
};
#endif

#if !(defined(VERSION_US_REV1))
const unsigned int k_XMathOneWords[1] = {
    0x3F800000,
};
#endif

#if !(defined(VERSION_US_REV1))
const unsigned int k_xMathFloatConstantWordsBlock1[10] = {
    0x3F800000, 0xBF800000, 0xBC3F5FAF, 0x3CFD10F8, 0x3D4D8392, 0x3DB63A9E, 0x3E5BBFCA, 0x3FC90FDA,
    0x3FC90FDB, 0x38D1B717,
};
#endif

#if !(defined(VERSION_US_REV1))
const unsigned int k_xMathFloatConstantWordsBlock2[9] = {
    0x3F800000, 0xBF800000, 0xBC3F5FAF, 0x3CFD10F8, 0x3D4D8392, 0x3DB63A9E, 0x3E5BBFCA, 0x3FC90FDA,
    0x3FC90FDB,
};
#endif

#if !(defined(VERSION_US_REV1))
const float k_xMathFloatConstantWordsBlock3[2] = {
    1.0f, 1.0f,
};
#endif

#if !(defined(VERSION_US_REV1))
const float k_xMathFloatConstantWordsBlock4[2] = {
    0.0001f, 1.0f,
};
#endif


#if defined(VERSION_US_REV1)
const float k_xMathFloatConstantWordsBlock6[5] = {
    1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
};

/* ROM-grounded data: src/k_XMathOneWordsVariant1_XMath.c */
const float k_XMathOneWordsVariant1[1] = {
    1.0f,
};

const float k_xMathFloatConstantWordsBlock7[10] = {
    1.0f, -1.0f, -0.011680528f, 0.03089188f, 0.050174303f, 0.08897899f, 0.2145988f, 1.5707963f,
    1.5707964f, 0.0001f,
};

const float k_xMathFloatConstantWordsBlock8[9] = {
    1.0f, -1.0f, -0.011680528f, 0.03089188f, 0.050174303f, 0.08897899f, 0.2145988f, 1.5707963f,
    1.5707964f,
};

/* ROM-grounded data: src/k_xMathFloatConstantWordsBlock9_XMath.c */
const float k_xMathFloatConstantWordsBlock9[2] = {
    1.0f, 1.0f,
};

/* ROM-grounded data: src/k_xMathFloatConstantWordsBlock10_XMath.c */
const float k_xMathFloatConstantWordsBlock10[2] = {
    0.0001f, 1.0f,
};


#endif
