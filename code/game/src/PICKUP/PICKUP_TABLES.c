#include "COMMON/PICKUP_DEFINITIONS.H"

#define LABEL(text) ((const char *const[]){ text })

const PickupPowerupRow g_pickupPowerupDefinitions[PICKUP_POWERUP_COUNT] = {
    { { LABEL("CEREBRAL BORE"), 2123 }, 18, 3, 1, Pickup_HandlePowerWeaponPickup },
    { { LABEL("PFM MINE"), 2124 }, 19, 4, 3, Pickup_HandlePowerWeaponPickup },
    { { LABEL("IRON CLAW"), 2125 }, 20, 6, 1, Pickup_HandlePowerWeaponPickup },
    { { LABEL("SENTRY TURRET"), 2127 }, 21, 5, 1, Pickup_HandlePowerWeaponPickup },
};

const PickupWeaponRow g_pickupWeaponDefinitions[PICKUP_WEAPON_COUNT] = {
    { { LABEL("Energy rounds"), 3012 }, 1, 100, Pickup_ApplyAmmo },
    { { LABEL("Energy rounds"), 3013 }, 1, 100, Pickup_ApplyAmmo },
    { { LABEL("Bullet rounds"), 3014 }, 0, 50, Pickup_ApplyAmmo },
    { { LABEL("Bullet rounds"), 3015 }, 0, 50, Pickup_ApplyAmmo },
    { { LABEL("Explosive rounds"), 3016 }, 2, 5, Pickup_ApplyAmmo },
    { { LABEL("Explosive rounds"), 3017 }, 2, 5, Pickup_ApplyAmmo },
};

const PickupHealthRow g_pickupHealthDefinitions[PICKUP_HEALTH_COUNT] = {
    { { LABEL("2 health"), 1701 }, 2, 200, Pickup_ApplyHealth },
    { { LABEL("10 health"), 1702 }, 10, 100, Pickup_ApplyHealth },
    { { LABEL("full health"), 1703 }, 100, 100, Pickup_ApplyHealth },
    { { LABEL("ultra health"), 1704 }, 100, 200, Pickup_ApplyHealth },
    { { LABEL("10 health"), 1720 }, 10, 100, Pickup_ApplyHealth },
    { { LABEL("15 health"), 1721 }, 15, 100, Pickup_ApplyHealth },
    { { LABEL("25 health"), 1722 }, 25, 100, Pickup_ApplyHealth },
    { { LABEL("50 health"), 1723 }, 50, 100, Pickup_ApplyHealth },
};

const PickupLifeRow g_pickupLifeDefinitions[PICKUP_LIFE_COUNT] = {
    { { nullptr, 1705 }, 1, Pickup_ApplyLifePoints },
    { { nullptr, 1706 }, 10, Pickup_ApplyLifePoints },
};

PickupBundleRow g_pickupAmmoDefinitions[PICKUP_BUNDLE_COUNT] = {
    { { LABEL("Ammo pack"), 3033 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3034 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3035 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3036 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3037 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3038 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3039 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3040 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3041 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3042 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3043 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3044 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3045 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3046 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3047 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3048 }, { 0 }, Pickup_ApplyAmmoBundle },
};

const PickupTimedRow g_pickupTimedDefinitions[PICKUP_TIMED_COUNT] = {
    { { LABEL("invincibility"), 1800 }, Pickup_ApplyPowerup },
    { { LABEL("plane walker"), 1801 }, Pickup_ApplyPowerup },
    { { LABEL("flashlight"), 1802 }, Pickup_ApplyPowerup },
    { { LABEL("flashlight battery"), 1803 }, Pickup_ApplyPowerup },
    { { LABEL("breath of life"), 4380 }, Pickup_ApplyPowerup },
    { { LABEL("eye of truth"), 4381 }, Pickup_ApplyPowerup },
    { { LABEL("leap of faith"), 4382 }, Pickup_ApplyPowerup },
    { { LABEL("whispers"), 4383 }, Pickup_ApplyPowerup },
    { { LABEL("heart of fire"), 4384 }, Pickup_ApplyPowerup },
    { { LABEL("blue eagle feather"), 4400 }, Pickup_ApplyPowerup },
    { { LABEL("grey eagle feather"), 4401 }, Pickup_ApplyPowerup },
    { { LABEL("brown eagle feather"), 4402 }, Pickup_ApplyPowerup },
    { { LABEL("purple eagle feather"), 4403 }, Pickup_ApplyPowerup },
    { { LABEL("red eagle feather"), 4404 }, Pickup_ApplyPowerup },
    { { LABEL("nuke weapon part"), 4500 }, Pickup_ApplyPowerup },
    { { LABEL("InfraRed Goggles"), 1807 }, Pickup_ApplyPowerup },
};

const PickupSpecialRow g_pickupSpecialDefinitions[PICKUP_SPECIAL_COUNT] = {
    { { LABEL("Retaliation !"), 3030 }, Pickup_ApplySpecialPickup },
    { { LABEL("Flag was claimed"), 3031 }, Pickup_ApplySpecialPickup },
    { { LABEL("The Power is Yours"), 3032 }, Pickup_ApplySpecialPickup },
};

#define PICKUP_FINDER(name, type, table, count)          \
    const type *name(s32 id) {                           \
        for (s32 i = 0; i < (count); i++) {              \
            if ((table)[i].head.id == id) {              \
                return &(table)[i];                      \
            }                                            \
        }                                                \
        return nullptr;                                  \
    }

PICKUP_FINDER(Pickup_FindPowerup, PickupPowerupRow, g_pickupPowerupDefinitions, PICKUP_POWERUP_COUNT)
PICKUP_FINDER(Pickup_FindWeapon, PickupWeaponRow, g_pickupWeaponDefinitions, PICKUP_WEAPON_COUNT)
PICKUP_FINDER(Pickup_FindHealth, PickupHealthRow, g_pickupHealthDefinitions, PICKUP_HEALTH_COUNT)
PICKUP_FINDER(Pickup_FindLife, PickupLifeRow, g_pickupLifeDefinitions, PICKUP_LIFE_COUNT)
PICKUP_FINDER(Pickup_FindBundle, PickupBundleRow, g_pickupAmmoDefinitions, PICKUP_BUNDLE_COUNT)
PICKUP_FINDER(Pickup_FindTimed, PickupTimedRow, g_pickupTimedDefinitions, PICKUP_TIMED_COUNT)
PICKUP_FINDER(Pickup_FindSpecial, PickupSpecialRow, g_pickupSpecialDefinitions, PICKUP_SPECIAL_COUNT)
