#include "COMMON/PICKUP_DEFINITIONS.H"

#define LABEL(text) ((const char *const[]){ text })

const PickupPowerupRow g_pickupPowerupDefinitions[PICKUP_POWERUP_COUNT] = {
    { { LABEL("CEREBRAL BORE"), 2123, 3596, -1 }, 18, 3, 1, Pickup_HandlePowerWeaponPickup },
    { { LABEL("PFM MINE"), 2124, 3596, -1 }, 19, 4, 3, Pickup_HandlePowerWeaponPickup },
    { { LABEL("IRON CLAW"), 2125, 3596, -1 }, 20, 6, 1, Pickup_HandlePowerWeaponPickup },
    { { LABEL("SENTRY TURRET"), 2127, 3596, -1 }, 21, 5, 1, Pickup_HandlePowerWeaponPickup },
};

const PickupWeaponRow g_pickupWeaponDefinitions[PICKUP_WEAPON_COUNT] = {
    { { LABEL("Energy rounds"), 3012, 3510, 0 }, 1, 100, Pickup_ApplyAmmo },
    { { LABEL("Energy rounds"), 3013, 3510, 0 }, 1, 100, Pickup_ApplyAmmo },
    { { LABEL("Bullet rounds"), 3014, 3500, 0 }, 0, 50, Pickup_ApplyAmmo },
    { { LABEL("Bullet rounds"), 3015, 3500, 0 }, 0, 50, Pickup_ApplyAmmo },
    { { LABEL("Explosive rounds"), 3016, 3520, 0 }, 2, 5, Pickup_ApplyAmmo },
    { { LABEL("Explosive rounds"), 3017, 3520, 0 }, 2, 5, Pickup_ApplyAmmo },
};

const PickupHealthRow g_pickupHealthDefinitions[PICKUP_HEALTH_COUNT] = {
    { { LABEL("2 health"), 1701, 1, 0 }, 2, 200, Pickup_ApplyHealth },
    { { LABEL("10 health"), 1702, 1, 0 }, 10, 100, Pickup_ApplyHealth },
    { { LABEL("full health"), 1703, 1, 299 }, 100, 100, Pickup_ApplyHealth },
    { { LABEL("ultra health"), 1704, 1, 299 }, 100, 200, Pickup_ApplyHealth },
    { { LABEL("10 health"), 1720, 1, 0 }, 10, 100, Pickup_ApplyHealth },
    { { LABEL("15 health"), 1721, 3560, 0 }, 15, 100, Pickup_ApplyHealth },
    { { LABEL("25 health"), 1722, 3560, 0 }, 25, 100, Pickup_ApplyHealth },
    { { LABEL("50 health"), 1723, 3570, 0 }, 50, 100, Pickup_ApplyHealth },
};

const PickupLifeRow g_pickupLifeDefinitions[PICKUP_LIFE_COUNT] = {
    { { nullptr, 1705, 1, 0 }, 1, Pickup_ApplyLifePoints },
    { { nullptr, 1706, 1, 0 }, 10, Pickup_ApplyLifePoints },
};

PickupBundleRow g_pickupAmmoDefinitions[PICKUP_BUNDLE_COUNT] = {
    { { LABEL("Ammo pack"), 3033, 3580, 0 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3034, 3580, 0 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3035, 3580, 0 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3036, 3580, 0 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3037, 3580, 0 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3038, 3580, 0 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3039, 3580, 0 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3040, 3580, 0 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3041, 3580, 0 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3042, 3580, 0 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3043, 3580, 0 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3044, 3580, 0 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3045, 3580, 0 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3046, 3580, 0 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3047, 3580, 0 }, { 0 }, Pickup_ApplyAmmoBundle },
    { { LABEL("Ammo pack"), 3048, 3580, 0 }, { 0 }, Pickup_ApplyAmmoBundle },
};

const PickupTimedRow g_pickupTimedDefinitions[PICKUP_TIMED_COUNT] = {
    { { LABEL("invincibility"), 1800, 1, 299 }, Pickup_ApplyPowerup },
    { { LABEL("plane walker"), 1801, 1, 299 }, Pickup_ApplyPowerup },
    { { LABEL("flashlight"), 1802, 1, 299 }, Pickup_ApplyPowerup },
    { { LABEL("flashlight battery"), 1803, 1, 299 }, Pickup_ApplyPowerup },
    { { LABEL("breath of life"), 4380, 1, 299 }, Pickup_ApplyPowerup },
    { { LABEL("eye of truth"), 4381, 1, 299 }, Pickup_ApplyPowerup },
    { { LABEL("leap of faith"), 4382, 1, 299 }, Pickup_ApplyPowerup },
    { { LABEL("whispers"), 4383, 1, 299 }, Pickup_ApplyPowerup },
    { { LABEL("heart of fire"), 4384, 1, 299 }, Pickup_ApplyPowerup },
    { { LABEL("blue eagle feather"), 4400, 1, 299 }, Pickup_ApplyPowerup },
    { { LABEL("grey eagle feather"), 4401, 1, 299 }, Pickup_ApplyPowerup },
    { { LABEL("brown eagle feather"), 4402, 1, 299 }, Pickup_ApplyPowerup },
    { { LABEL("purple eagle feather"), 4403, 1, 299 }, Pickup_ApplyPowerup },
    { { LABEL("red eagle feather"), 4404, 1, 299 }, Pickup_ApplyPowerup },
    { { LABEL("nuke weapon part"), 4500, 1, 299 }, Pickup_ApplyPowerup },
    { { LABEL("InfraRed Goggles"), 1807, 1, 299 }, Pickup_ApplyPowerup },
};

const PickupSpecialRow g_pickupSpecialDefinitions[PICKUP_SPECIAL_COUNT] = {
    { { LABEL("Retaliation !"), 3030, 3598, 0 }, Pickup_ApplySpecialPickup },
    { { LABEL("Flag was claimed"), 3031, 710, 0 }, Pickup_ApplySpecialPickup },
    { { LABEL("The Power is Yours"), 3032, 3530, 0 }, Pickup_ApplySpecialPickup },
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
