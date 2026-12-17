
#if defined(VERSION_US_REV1)
extern char g_weaponAmmoSlotCapacity15[];
extern char g_weaponAmmoSlotCapacity16[];
extern char g_weaponAmmoSlotCapacity44[];
extern char g_weaponAmmoSlotCapacity45[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr k_ConstantsEncodedWordsBlock10[7] = {
    { 0u }, { 0x800CFB84u }, { 0x800CFB8Cu }, { 0u }, { 0x800CFC6Cu }, { 0x800CFC74u }, { 0u },
};
#else
#line 7
void *k_ConstantsEncodedWordsBlock10[7] = {
    0, g_weaponAmmoSlotCapacity15, g_weaponAmmoSlotCapacity16, 0,
    g_weaponAmmoSlotCapacity44, g_weaponAmmoSlotCapacity45, 0,
};
#endif
#endif
