#include "include_asm.h"
#include "COMMON/ALFXPARAM.H"

/* ROM-grounded data: src/k_SndplayerEncodedWordsBlock1_SndplayerData.c */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_soundPlayerDelayConversionLimit = 41DFFFFFFFC00000 = 2147483647.0 */

#if defined(VERSION_US)
char s_SndplayerTOptiText[8] =
    "t\011m_Opti";
#endif

#if defined(VERSION_DE)
char s_SndplayerOSyntheText[8] =
    "o/synthe";
#endif
