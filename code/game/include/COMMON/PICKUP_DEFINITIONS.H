#ifndef COMMON_PICKUP_DEFINITIONS_H
#define COMMON_PICKUP_DEFINITIONS_H
/* The pickup definition tables (src/PICKUP/PICKUP_TABLES.c) and their rows. Every row leads with PickupHeader, and each
   table's handler takes its own row type. */
#include "TYPES.H"

struct SharedPlayer;

/* A pickup message: one string per language. */
typedef const char *const *PickupLabel;

typedef struct PickupHeader {
    PickupLabel label;
    s16 id;    /* item id of the collected actor */
    s16 sound; /* cue at the player, 0 none */
    s16 event; /* flat sound, 0 none */
} PickupHeader;

/* Powerup weapons: the slot they fill and the ammunition they grant. */
typedef struct PickupPowerupRow {
    PickupHeader head;
    s16 slot; /* row in Player.slots */
    s16 ammoSlot;
    s16 ammoCount;
    int (*apply)(struct SharedPlayer *player, const struct PickupPowerupRow *row);
} PickupPowerupRow;

/* Ammunition of one class. */
typedef struct PickupWeaponRow {
    PickupHeader head;
    s16 ammoSlot; /* -1 none */
    s16 ammoCount;
    s32 (*apply)(struct SharedPlayer *player, const struct PickupWeaponRow *row);
} PickupWeaponRow;

typedef struct PickupHealthRow {
    PickupHeader head;
    s32 amount;
    s32 limit;
    s32 (*apply)(struct SharedPlayer *player, const struct PickupHealthRow *row);
} PickupHealthRow;

typedef struct PickupLifeRow {
    PickupHeader head;
    u16 points; /* a hundred points buy a life */
    s32 (*apply)(struct SharedPlayer *player, const struct PickupLifeRow *row);
} PickupLifeRow;

/* Ammo packs. PlayerDeath writes the dropped counts into the row it spawns. */
typedef struct PickupBundleRow {
    PickupHeader head;
    s16 ammo[3];
    s32 (*apply)(struct SharedPlayer *player, const struct PickupBundleRow *row);
} PickupBundleRow;

/* Timed effects. apply also receives the collected actor. */
typedef struct PickupTimedRow {
    PickupHeader head;
    s32 (*apply)(struct SharedPlayer *player, const struct PickupTimedRow *row, void *pickup);
} PickupTimedRow;

typedef struct PickupSpecialRow {
    PickupHeader head;
    s32 (*apply)(struct SharedPlayer *player, const struct PickupSpecialRow *row);
} PickupSpecialRow;

enum {
    PICKUP_POWERUP_COUNT = 4,
    PICKUP_WEAPON_COUNT = 6,
    PICKUP_HEALTH_COUNT = 8,
    PICKUP_LIFE_COUNT = 2,
    PICKUP_BUNDLE_COUNT = 16,
    PICKUP_TIMED_COUNT = 16,
    PICKUP_SPECIAL_COUNT = 3
};

extern const PickupPowerupRow g_pickupPowerupDefinitions[PICKUP_POWERUP_COUNT];
extern const PickupWeaponRow g_pickupWeaponDefinitions[PICKUP_WEAPON_COUNT];
extern const PickupHealthRow g_pickupHealthDefinitions[PICKUP_HEALTH_COUNT];
extern const PickupLifeRow g_pickupLifeDefinitions[PICKUP_LIFE_COUNT];
extern PickupBundleRow g_pickupAmmoDefinitions[PICKUP_BUNDLE_COUNT];
extern const PickupTimedRow g_pickupTimedDefinitions[PICKUP_TIMED_COUNT];
extern const PickupSpecialRow g_pickupSpecialDefinitions[PICKUP_SPECIAL_COUNT];

/* The row of the item id, or null. */
const PickupPowerupRow *Pickup_FindPowerup(s32 id);
const PickupWeaponRow *Pickup_FindWeapon(s32 id);
const PickupHealthRow *Pickup_FindHealth(s32 id);
const PickupLifeRow *Pickup_FindLife(s32 id);
const PickupBundleRow *Pickup_FindBundle(s32 id);
const PickupTimedRow *Pickup_FindTimed(s32 id);
const PickupSpecialRow *Pickup_FindSpecial(s32 id);

/* Flash the player's view, post the row's message, play its sound at the player and raise its event. */
void Pickup_ShowFeedback(struct SharedPlayer *player, const PickupHeader *head);

int Pickup_HandlePowerWeaponPickup(struct SharedPlayer *player, const PickupPowerupRow *row);
s32 Pickup_ApplyAmmo(struct SharedPlayer *player, const PickupWeaponRow *row);
s32 Pickup_ApplyHealth(struct SharedPlayer *player, const PickupHealthRow *row);
s32 Pickup_ApplyLifePoints(struct SharedPlayer *player, const PickupLifeRow *row);
s32 Pickup_ApplyAmmoBundle(struct SharedPlayer *player, const PickupBundleRow *row);
s32 Pickup_ApplyPowerup(struct SharedPlayer *player, const PickupTimedRow *row, void *pickup);
s32 Pickup_ApplySpecialPickup(struct SharedPlayer *player, const PickupSpecialRow *row);
#endif
