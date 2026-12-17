
#if defined(VERSION_US_REV1)
extern char g_weaponAmmoSlotCapacity11[];
extern char g_weaponAmmoSlotCapacity12[];
extern char g_weaponAmmoSlotCapacity40[];
extern char g_weaponAmmoSlotCapacity41[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr k_ConstantsEncodedWordsBlock6[7] = {
    { 0u }, { 0x800CFB64u }, { 0x800CFB6Cu }, { 0u }, { 0x800CFC4Cu }, { 0x800CFC54u }, { 0u },
};
#else
#line 7
void *k_ConstantsEncodedWordsBlock6[7] = {
    0, g_weaponAmmoSlotCapacity11, g_weaponAmmoSlotCapacity12, 0,
    g_weaponAmmoSlotCapacity40, g_weaponAmmoSlotCapacity41, 0,
};
#endif
#endif
