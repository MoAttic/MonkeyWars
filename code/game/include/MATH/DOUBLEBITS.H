#ifndef MATH_DOUBLEBITS_H
#define MATH_DOUBLEBITS_H
#include "TYPES.H"
#include "COMMON/SHAREDPLAYER.H"


extern float k_xmathTangentCosinePhaseOffset;


/* IEEE-754 binary64 bits as a native integer, independent of memory byte order. */
static inline u64 DoubleBits_FromValue(f64 value)
{
    u64 bits;
    __builtin_memcpy(&bits, &value, sizeof(bits));
    return bits;
}

static inline f64 DoubleBits_WithHighWord(u32 low, u32 high)
{
    u64 bits = ((u64)high << 32U) | low;
    f64 value;
    __builtin_memcpy(&value, &bits, sizeof(value));
    return value;
}


#endif
