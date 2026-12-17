
#if defined(VERSION_US_REV1)
extern char g_weaponAmmoSlotCapacity10[];
extern char g_weaponAmmoSlotCapacity39[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_weaponSlot7BehaviorLinksUsRev1[7] = {
    { 0u }, { 0x800CFB5Cu }, { 0u }, { 0u }, { 0x800CFC44u }, { 0u }, { 0u },
};
#else
#line 5
void * g_weaponSlot7BehaviorLinksUsRev1[7] = {
    0, (void *)&g_weaponAmmoSlotCapacity10, 0, 0,
    (void *)&g_weaponAmmoSlotCapacity39, 0, 0,
};
#endif
#endif
