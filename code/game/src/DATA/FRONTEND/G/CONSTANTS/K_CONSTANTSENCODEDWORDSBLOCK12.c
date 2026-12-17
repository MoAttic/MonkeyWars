
#if defined(VERSION_US_REV1)
extern char g_weaponAmmoSlotCapacity17[];
extern char g_weaponAmmoSlotCapacity18[];
extern char g_weaponAmmoSlotCapacity46[];
extern char g_weaponAmmoSlotCapacity47[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr k_ConstantsEncodedWordsBlock12[7] = {
    { 0u }, { 0x800CFB94u }, { 0x800CFB9Cu }, { 0u }, { 0x800CFC7Cu }, { 0x800CFC84u }, { 0u },
};
#else
#line 7
void *k_ConstantsEncodedWordsBlock12[7] = {
    0, g_weaponAmmoSlotCapacity17, g_weaponAmmoSlotCapacity18, 0,
    g_weaponAmmoSlotCapacity46, g_weaponAmmoSlotCapacity47, 0,
};
#endif
#endif
