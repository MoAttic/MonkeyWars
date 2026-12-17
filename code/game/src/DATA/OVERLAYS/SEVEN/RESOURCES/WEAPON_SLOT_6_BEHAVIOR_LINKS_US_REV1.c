
#if defined(VERSION_US_REV1)
extern char g_weaponAmmoSlotCapacity8[];
extern char g_weaponAmmoSlotCapacity9[];
extern char g_weaponAmmoSlotCapacity37[];
extern char g_weaponAmmoSlotCapacity38[];
#if __SIZEOF_POINTER__ > 4
N64cGuestPtr g_weaponSlot6BehaviorLinksUsRev1[7] = {
    { 0u }, { 0x800CFB4Cu }, { 0x800CFB54u }, { 0u }, { 0x800CFC34u }, { 0x800CFC3Cu }, { 0u },
};
#else
#line 7
void * g_weaponSlot6BehaviorLinksUsRev1[7] = {
    0, (void *)&g_weaponAmmoSlotCapacity8, (void *)&g_weaponAmmoSlotCapacity9, 0,
    (void *)&g_weaponAmmoSlotCapacity37, (void *)&g_weaponAmmoSlotCapacity38, 0,
};
#endif
#endif
