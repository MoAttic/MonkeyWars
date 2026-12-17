
#if defined(VERSION_US_REV1)
extern char g_weaponAmmoSlotCapacity25[];
extern char g_weaponAmmoSlotCapacity26[];
extern char g_weaponAmmoSlotCapacity54[];
extern char g_weaponAmmoSlotCapacity55[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_OverlaysSevenConstantsRetainedWords6[7] = {
    { 0u }, { 0x800CFBD4u }, { 0x800CFBDCu }, { 0u }, { 0x800CFCBCu }, { 0x800CFCC4u }, { 0u },
};
#else
#line 7
void * g_OverlaysSevenConstantsRetainedWords6[7] = {
    0, (void *)&g_weaponAmmoSlotCapacity25, (void *)&g_weaponAmmoSlotCapacity26, 0,
    (void *)&g_weaponAmmoSlotCapacity54, (void *)&g_weaponAmmoSlotCapacity55, 0,
};
#endif
#endif
