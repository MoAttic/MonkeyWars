
#if defined(VERSION_US_REV1)
extern char g_weaponAmmoSlotCapacity21[];
extern char g_weaponAmmoSlotCapacity22[];
extern char g_weaponAmmoSlotCapacity50[];
extern char g_weaponAmmoSlotCapacity51[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr k_ConstantsEncodedWordsBlock18[7] = {
    { 0u }, { 0x800CFBB4u }, { 0x800CFBBCu }, { 0u }, { 0x800CFC9Cu }, { 0x800CFCA4u }, { 0u },
};
#else
#line 7
void *k_ConstantsEncodedWordsBlock18[7] = {
    0, g_weaponAmmoSlotCapacity21, g_weaponAmmoSlotCapacity22, 0,
    g_weaponAmmoSlotCapacity50, g_weaponAmmoSlotCapacity51, 0,
};
#endif
#endif
