#include "include_asm.h"
#include "COMMON/OBJRECAT3CV2.H"

#if !(defined(VERSION_US_REV1))
const float k_xmathSplitdoubleexponentDataFloatConstantWords[25] = {
    0.0f, 0.0f, 1.5707964f, 1.5707964f, 1.0f, -0.004054058f,
    0.02186123f, 0.055909887f, 0.09642004f, 0.13908534f, 0.19946536f, 0.33329856f,
    0.99999934f, 0.7853982f, 1.0f, -1.0f, -0.011680528f, 0.03089188f,
    0.050174303f, 0.08897899f, 0.2145988f, 1.5707963f, 1.5707964f, 1.0f,
    -1.0f,
};
#endif

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/k_xmathSplitdoubleexponentDataZeroWords_XmathSplitdoubleexponentData.c */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 k_xmathExponentSpecialValue = 0000000000000000 = 0.0 */
const double k_xmathSplitdoubleexponentDataZeroWords[1] = {
    0.0,
};

/* ROM-grounded data: src/k_XmathSplitdoubleexponentHalfPiWords_XmathSplitdoubleexponentData.c */
const float k_XmathSplitdoubleexponentHalfPiWords[1] = {
    1.5707964f,
};

/* ROM-grounded data: src/k_XmathSplitdoubleexponentHalfPiWordsVariant1_XmathSplitdoubleexponentData.c */
const float k_XmathSplitdoubleexponentHalfPiWordsVariant1[1] = {
    1.5707964f,
};

const float k_xmathSplitdoubleexponentDataFloatConstantWordsBlock1[10] = {
    1.0f, -0.004054058f, 0.02186123f, 0.055909887f, 0.09642004f, 0.13908534f, 0.19946536f, 0.33329856f,
    0.99999934f, 0.7853982f,
};

const float k_xmathSplitdoubleexponentDataFloatConstantWordsBlock2[9] = {
    1.0f, -1.0f, -0.011680528f, 0.03089188f, 0.050174303f, 0.08897899f, 0.2145988f, 1.5707963f,
    1.5707964f,
};

/* ROM-grounded data: src/k_xmathSplitdoubleexponentDataFloatConstantWordsBlock3_XmathSplitdoubleexponentData.c */
const float k_xmathSplitdoubleexponentDataFloatConstantWordsBlock3[2] = {
    1.0f, -1.0f,
};
#endif
