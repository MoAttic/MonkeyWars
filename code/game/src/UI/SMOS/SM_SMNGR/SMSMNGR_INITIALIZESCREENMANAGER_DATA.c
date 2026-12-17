#include "include_asm.h"
#include "COMMON/OBJRECAT3CV2.H"

/* ROM-grounded data: src/g_SmSmngr_InitializeScreenManagerConstantWords_SmsmngrInitializescreenmanagerData.c */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_screenManagerFrameScale = 408F400000000000 = 1000.0 */
const double g_SmSmngr_InitializeScreenManagerConstantWords[1] = {
    1000.0,
};
