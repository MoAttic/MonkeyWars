#include <stdint.h>
#if defined(VERSION_US_REV1)
unsigned int g_LibultraEncodedWordsBlock12[3] = {
    0x00000000, 0x00000005, 0x00000000,
};

extern char Turret_Code_ACTIVATE_Address[];
#line 7
uintptr_t g_LibultraEncodedWordsBlock11[3] = {
    0x00000001, 0x00000000, (uintptr_t)Turret_Code_ACTIVATE_Address,
};
#line 10
#endif
