
#if defined(VERSION_US_REV1)
extern char g_weaponAmmoSlotCapacity20[];
extern char g_weaponAmmoSlotCapacity49[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr k_ConstantsEncodedWordsBlock16[7] = {
    { 0u }, { 0x800CFBACu }, { 0u }, { 0u }, { 0x800CFC94u }, { 0u }, { 0u },
};
#else
#line 5
void *k_ConstantsEncodedWordsBlock16[7] = {
    0, g_weaponAmmoSlotCapacity20, 0, 0,
    g_weaponAmmoSlotCapacity49, 0, 0,
};
#endif
#endif
