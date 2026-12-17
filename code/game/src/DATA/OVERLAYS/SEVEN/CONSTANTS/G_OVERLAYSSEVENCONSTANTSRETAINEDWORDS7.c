
#if defined(VERSION_US_REV1)
extern char g_weaponAmmoSlotCapacity30[];
extern char g_weaponAmmoSlotCapacity59[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_OverlaysSevenConstantsRetainedWords7[7] = {
    { 0u }, { 0x800CFBFCu }, { 0u }, { 0u }, { 0x800CFCE4u }, { 0u }, { 0u },
};
#else
#line 5
void * g_OverlaysSevenConstantsRetainedWords7[7] = {
    0, (void *)&g_weaponAmmoSlotCapacity30, 0, 0,
    (void *)&g_weaponAmmoSlotCapacity59, 0, 0,
};
#endif
#endif
