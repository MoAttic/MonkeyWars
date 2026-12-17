#include "COMMON/OBJRECAT3CV2.H"

/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 k_xmathPositiveAnglePeriodDouble = 401921FB80000000 = 6.283185958862305 */
const struct {
    double d0[1];
    unsigned int w1[2];
} k_xmathWrapanglepositiveDataFloatConstantWords = {
    { 6.283185958862305 },
    { 0x40C90FDC, 0x40C90FDC },
};
