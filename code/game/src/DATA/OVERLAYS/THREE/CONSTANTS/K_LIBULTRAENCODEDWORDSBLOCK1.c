#include <stdint.h>
extern char Turret_Construct_Address[];
extern char Turret_Setup_Address[];
extern char Turret_LinkEffect_MakeVisible_Address[];
extern char Turret_LinkEffect_Activate_Address[];

#if defined(VERSION_US_REV1)
#line 7
uintptr_t k_LibultraEncodedWordsBlock1[15] = {
    0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, 0x00000000, (uintptr_t)Turret_Construct_Address,
    (uintptr_t)Turret_Setup_Address, 0x00000000, 0x00000000, (uintptr_t)Turret_LinkEffect_Activate_Address, 0x00000000, (uintptr_t)Turret_LinkEffect_MakeVisible_Address, 0x00000000,
};
#line 11
#endif
