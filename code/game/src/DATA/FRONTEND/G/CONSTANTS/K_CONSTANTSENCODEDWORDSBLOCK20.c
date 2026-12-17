
#if defined(VERSION_US_REV1)
extern char g_weaponAmmoSlotCapacity23[];
extern char g_weaponAmmoSlotCapacity24[];
extern char g_weaponAmmoSlotCapacity52[];
extern char g_weaponAmmoSlotCapacity53[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr k_ConstantsEncodedWordsBlock20[7] = {
    { 0u }, { 0x800CFBC4u }, { 0x800CFBCCu }, { 0u }, { 0x800CFCACu }, { 0x800CFCB4u }, { 0u },
};
#else
#line 7
void *k_ConstantsEncodedWordsBlock20[7] = {
    0, g_weaponAmmoSlotCapacity23, g_weaponAmmoSlotCapacity24, 0,
    g_weaponAmmoSlotCapacity52, g_weaponAmmoSlotCapacity53, 0,
};
#endif
#endif
