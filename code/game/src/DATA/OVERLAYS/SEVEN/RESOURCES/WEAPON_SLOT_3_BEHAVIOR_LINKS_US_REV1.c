
#if defined(VERSION_US_REV1)
extern char g_weaponAmmoSlotCapacity2[];
extern char g_weaponAmmoSlotCapacity3[];
extern char g_weaponAmmoSlotCapacity31[];
extern char g_weaponAmmoSlotCapacity32[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_weaponSlot3BehaviorLinksUsRev1[7] = {
    { 0u }, { 0x800CFB1Cu }, { 0x800CFB24u }, { 0u }, { 0x800CFC04u }, { 0x800CFC0Cu }, { 0u },
};
#else
#line 7
void * g_weaponSlot3BehaviorLinksUsRev1[7] = {
    0, (void *)&g_weaponAmmoSlotCapacity2, (void *)&g_weaponAmmoSlotCapacity3, 0,
    (void *)&g_weaponAmmoSlotCapacity31, (void *)&g_weaponAmmoSlotCapacity32, 0,
};
#endif
#endif
