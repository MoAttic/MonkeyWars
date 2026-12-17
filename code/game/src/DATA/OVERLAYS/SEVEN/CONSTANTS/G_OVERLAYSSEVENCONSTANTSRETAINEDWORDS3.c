
#if defined(VERSION_US_REV1)
extern char g_weaponAmmoSlotCapacity57[];
extern char g_weaponAmmoSlotCapacity28[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_OverlaysSevenConstantsRetainedWords3[7] = {
    { 0u }, { 0x800CFCD4u }, { 0u }, { 0u }, { 0x800CFBECu }, { 0u }, { 0u },
};
#else
#line 5
void * g_OverlaysSevenConstantsRetainedWords3[7] = {
    0, (void *)&g_weaponAmmoSlotCapacity57, 0, 0,
    (void *)&g_weaponAmmoSlotCapacity28, 0, 0,
};
#endif
#endif
