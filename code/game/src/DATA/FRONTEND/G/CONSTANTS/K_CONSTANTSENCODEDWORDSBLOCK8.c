
#if defined(VERSION_US_REV1)
extern char g_weaponAmmoSlotCapacity13[];
extern char g_weaponAmmoSlotCapacity14[];
extern char g_weaponAmmoSlotCapacity42[];
extern char g_weaponAmmoSlotCapacity43[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr k_ConstantsEncodedWordsBlock8[7] = {
    { 0u }, { 0x800CFB74u }, { 0x800CFB7Cu }, { 0u }, { 0x800CFC5Cu }, { 0x800CFC64u }, { 0u },
};
#else
#line 7
void *k_ConstantsEncodedWordsBlock8[7] = {
    0, g_weaponAmmoSlotCapacity13, g_weaponAmmoSlotCapacity14, 0,
    g_weaponAmmoSlotCapacity42, g_weaponAmmoSlotCapacity43, 0,
};
#endif
#endif
