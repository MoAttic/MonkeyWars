
#if defined(VERSION_US_REV1)
extern char g_weaponAmmoSlotCapacity29[];
extern char g_weaponAmmoSlotCapacity58[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_OverlaysSevenConstantsRetainedWords10[7] = {
    { 0u }, { 0x800CFBF4u }, { 0u }, { 0u }, { 0x800CFCDCu }, { 0u }, { 0u },
};
#else
#line 5
void * g_OverlaysSevenConstantsRetainedWords10[7] = {
    0, (void *)&g_weaponAmmoSlotCapacity29, 0, 0,
    (void *)&g_weaponAmmoSlotCapacity58, 0, 0,
};
#endif
#endif
