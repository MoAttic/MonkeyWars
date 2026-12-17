
#if defined(VERSION_US_REV1)
extern char g_weaponAmmoSlotCapacity19[];
extern char g_weaponAmmoSlotCapacity48[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr k_ConstantsEncodedWordsBlock14[7] = {
    { 0u }, { 0x800CFBA4u }, { 0u }, { 0u }, { 0x800CFC8Cu }, { 0u }, { 0u },
};
#else
#line 5
void *k_ConstantsEncodedWordsBlock14[7] = {
    0, g_weaponAmmoSlotCapacity19, 0, 0,
    g_weaponAmmoSlotCapacity48, 0, 0,
};
#endif
#endif
