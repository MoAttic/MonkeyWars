#include "include_asm.h"
#include "TYPES.H"

/* 800C6B40.CPP */
#if !(defined(VERSION_EU) || defined(VERSION_EU_X))
/* ROM-grounded data: src/overlayOneAFloatConstantWords.c */
#if !(defined(VERSION_US_REV1) || defined(VERSION_DE) || defined(VERSION_US))
const float k_overlayOneAFloatConstantWords[1] = {
    122.88f,
};
#endif
#endif

/* 802624A0_25.CPP */
#if defined(VERSION_EU_X)
unsigned int k_OvlAMaxFiniteFloatWords[1] = {
    0x7F7FFFFF,
};
#endif

/* 802ABDBC_18.CPP */
#if defined(VERSION_US)
unsigned int k_Ovl1AEncodedWords[1] = {
    0x6E5F7404,
};
#endif

/* 802ABDBC_22.CPP */
#if defined(VERSION_EU)
unsigned int k_Ovl1AEncodedWordsBlock1[1] = {
    0x00671823,
};
#endif
