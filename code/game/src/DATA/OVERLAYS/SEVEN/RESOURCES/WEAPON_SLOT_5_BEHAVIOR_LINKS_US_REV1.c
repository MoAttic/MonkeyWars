
#if defined(VERSION_US_REV1)
extern char g_weaponAmmoSlotCapacity6[];
extern char g_weaponAmmoSlotCapacity7[];
extern char g_weaponAmmoSlotCapacity35[];
extern char g_weaponAmmoSlotCapacity36[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_weaponSlot5BehaviorLinksUsRev1[7] = {
    { 0u }, { 0x800CFB3Cu }, { 0x800CFB44u }, { 0u }, { 0x800CFC24u }, { 0x800CFC2Cu }, { 0u },
};
#else
#line 7
void * g_weaponSlot5BehaviorLinksUsRev1[7] = {
    0, (void *)&g_weaponAmmoSlotCapacity6, (void *)&g_weaponAmmoSlotCapacity7, 0,
    (void *)&g_weaponAmmoSlotCapacity35, (void *)&g_weaponAmmoSlotCapacity36, 0,
};
#endif
#endif
