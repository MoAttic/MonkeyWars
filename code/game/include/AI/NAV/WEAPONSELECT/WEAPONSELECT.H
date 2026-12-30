#ifndef AI_NAV_WEAPONSELECT_WEAPONSELECT_H
#define AI_NAV_WEAPONSELECT_WEAPONSELECT_H
#include "TYPES.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHAREDPLAYER.H"

int Nav_HoldPinnedWeapon(AiController *brain);
int Nav_SelectSecondAmmoGroupVariantOne(void *controller);
int Nav_SelectSecondAmmoGroupVariantTwo(void *controller);
int Nav_SelectWeaponFromFirstAmmoGroup(void *controller);
int Nav_SelectWeaponFromSecondAmmoGroup(void *controller);
int Nav_SelectWeaponFromThirdAmmoGroup(void *controller);
void Weapon_SupplyAmmoClasses(SharedPlayer *actor, s32 weapon);
#endif
