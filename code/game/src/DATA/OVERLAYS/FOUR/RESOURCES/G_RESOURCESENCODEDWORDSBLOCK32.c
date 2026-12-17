#include "DATA/ACTOR_STATE_CALLBACKS/ACTOR_STATE_CALLBACK_LABELS.H"

#if defined(VERSION_US_REV1)
/* ROM-grounded data: src/ragewars_actor_handler_run_CEAD0_us_rev1.c */
#if __SIZEOF_POINTER__ > 4
__asm__(N64C_ASM_DATA_BEGIN(g_ResourcesEncodedWordsBlock32, 4, 4)
".long addrLow_Nav_SelectWeaponFromSecondAmmoGroup\n"
N64C_ASM_DATA_END);
#else
#line 5
unsigned int g_ResourcesEncodedWordsBlock32[1] = {
    (unsigned int)addrLow_Nav_SelectWeaponFromSecondAmmoGroup,
};
#endif
#line 8
#endif
