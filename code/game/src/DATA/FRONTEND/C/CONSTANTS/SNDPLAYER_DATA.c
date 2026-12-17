#include "include_asm.h"
#include "COMMON/ALFXPARAM.H"

/* ROM-grounded data: src/k_SndplayerEncodedWordsBlock1_SndplayerData.c */
/* The cartridge holds these as big-endian doubles; written as words the little-endian port read them as denormals.
   +0x00 g_soundPlayerDelayConversionLimit = 41DFFFFFFFC00000 = 2147483647.0 */
#ifndef RAGE_NO_SDK_AUDIO
const double k_SndplayerEncodedWordsBlock1[1] = {
    2147483647.0,
};
#endif

#if defined(VERSION_US)
char s_SndplayerTOptiText[8] =
    "t\011m_Opti";
#endif

#if defined(VERSION_EU)
extern char Weapon_FireStateEnterCallbackEntry[];
void *k_SndplayerEncodedWordsBlock4[2] = {
    (void *)(Weapon_FireStateEnterCallbackEntry + 1120), (void *)(Weapon_FireStateEnterCallbackEntry + 1120),
};
#endif

#if defined(VERSION_DE)
char s_SndplayerOSyntheText[8] =
    "o/synthe";
#endif
