/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edges of the weapon, ammunition and pickup helpers of the game library: ids on both sides of every table, empty and
 * full ammunition classes, health and lives at their limits, and player pools with nothing or one past the end. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/GAME_SESSION.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "qcommon/com_rng.h"
#include "test_check.h"

#include <limits.h>
#include <stdint.h>
#include <string.h>

extern s32 Weapon_IsPrimarySwitchGroup(s32 weaponType);
extern s32 Weapon_IsSecondarySwitchGroup(s32 weaponType);
extern s32 Weapon_IsSpecialSwitchGroup(s32 weaponType);
extern s32 Weapon_PickRandomArmedWeapon(void *player);
extern s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 requestedWeaponType);
extern s16 Playerai_GetWeaponAmmo(void *actor, s32 weaponId);
extern s32 Player_AddAmmo(void *player, s32 slot, s32 amount);
extern s32 Player_IsAmmoPickupBelowCapacity(void *context, s32 pickupType);
extern s32 Player_GetMaxHealth(void *player);
extern int Playerai_IsHealthBelowThreshold(struct SharedPlayer *object, s32 unused);
extern void *Playerai_GetPlayerByIndex(void *world, u32 playerIndex);
extern s32 Playerai_CountLocalActivePlayers(CPlayerPool *context);
extern s32 Pickup_CanCollect(void *prop, SharedPlayer *actor);
extern s32 Pickup_DispatchHandler(SharedPlayer *actor, void *target, s32 id);

enum { WEAPONS = 22, SELECTABLE = 16, CAPACITY = 200, MAX_HEALTH = 100 * 256, BODY_MODEL = 1120 };

/** Stands in for a flat sound. */
uint32_t G_SoundFlat(uint32_t cue)
{
    (void)cue;
    return 0;
}

static union {
    ActorHealthDefinition health;
    struct Character record;
} character;

static SharedPlayer player;
static Shared_PlayerSettingsRecord settings;

static void reset(void)
{
    memset(&player, 0, sizeof player);
    memset(&settings, 0, sizeof settings);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    g_gameSettings.controllerMode = 2; /* a Trial of the cartridge takes all ammunition */
    memset(g_localPlayerProfiles, 0, sizeof g_localPlayerProfiles);
    character.health.health = 100;
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        character.record.caps[i] = CAPACITY;
    player.actor.kind = 1;
    player.actor.type = BODY_MODEL;
    player.actor.flags = 0x300000;
    player.actor.definition = &character;
    player.record = (void *)&settings;
    player.health = MAX_HEALTH / 2;
    for (int i = 0; i < 22; i++)
        player.slots[i].category = -1;
}

static s32 collect(s32 id)
{
    LevelActor prop = {.kind = 1, .type = (u16)id};
    return Pickup_CanCollect(&prop, &player);
}

static void check_switch_groups(void)
{
    for (s32 type = -64; type <= 64; type++) {
        const bool secondary = type == 2 || (type >= 7 && type <= 9) || (type >= 13 && type <= 15);
        Test_Check(Weapon_IsPrimarySwitchGroup(type) == (type >= 3 && type <= 6), "the primary group is 3 to 6");
        Test_Check(Weapon_IsSecondarySwitchGroup(type) == secondary, "the secondary group is 2, 7 to 9 and 13 to 15");
        Test_Check(Weapon_IsSpecialSwitchGroup(type) == (type >= 10 && type <= 12), "the special group is 10 to 12");
    }
    Test_Check(!Weapon_IsPrimarySwitchGroup(INT32_MIN) && !Weapon_IsPrimarySwitchGroup(INT32_MAX) &&
                   !Weapon_IsSpecialSwitchGroup(INT32_MIN) && !Weapon_IsSpecialSwitchGroup(INT32_MAX) &&
                   !Weapon_IsSecondarySwitchGroup(INT32_MAX),
               "an extreme type is in no group");
}

/* Every weapon record names an ammunition class of the player, or none. */
static void check_weapon_table(void)
{
    reset();
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        player.ammo[i] = (s16)(10 + i);
    for (int fire_mode = 0; fire_mode <= 1; fire_mode++) {
        player.weapon.behavior.fireMode = fire_mode;
        for (int weapon = 0; weapon < WEAPONS; weapon++) {
            const WeaponRecord *record = g_weaponInfoByType[weapon];
            const s16 *ammo_class = fire_mode == 1 ? (const s16 *)record->classes.weaponClass
                                                   : (const s16 *)record->classes.alternateClass;
            const int slot = ammo_class ? *ammo_class : -1;
            Test_Check(slot >= -1 && slot < AMMO_CLASS_COUNT, "a weapon's class lies inside the player's ammunition");
            Test_Check(Playerai_GetWeaponAmmo(&player, weapon) == (slot == -1 ? -1 : 10 + slot),
                       "a weapon reads its own class");
        }
    }
}

static void check_armed_weapons(void)
{
    reset();
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        player.ammo[i] = INT16_MAX;
    for (int weapon = 0; weapon < WEAPONS; weapon++)
        Test_Check(Playerai_PlayerHasAmmoForWeapon(&player, weapon) == (weapon != 16 && weapon != 17),
                   "full ammunition arms every weapon but 16 and 17");
    player.ammo[0] = 2;
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&player, 3) == 0, "weapon 3 needs three rounds");
    player.ammo[0] = 3;
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&player, 3) == 1, "three rounds arm weapon 3");
    player.ammo[0] = 4;
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&player, 4) == 0, "weapon 4 needs five rounds");
    player.ammo[0] = 5;
    Test_Check(Playerai_PlayerHasAmmoForWeapon(&player, 4) == 1, "five rounds arm weapon 4");

    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        player.ammo[i] = 0;
    for (int pass = 0; pass < 64; pass++) {
        player.selectedWeapon = (s16)(pass % SELECTABLE);
        const s32 picked = Weapon_PickRandomArmedWeapon(&player);
        Test_Check(picked >= 0 && picked < SELECTABLE, "the pick wraps inside the sixteen selectable weapons");
        Test_Check(Playerai_PlayerHasAmmoForWeapon(&player, picked) != 0, "the pick is armed with empty classes");
    }
}

static void check_ammo_edges(void)
{
    static const int wheel_slot[AMMO_CLASS_COUNT] = {1, 5, 4};

    for (int slot = 0; slot < AMMO_CLASS_COUNT; slot++) {
        reset();
        player.weaponWheel.m_DisplaySlot = 9;
        Test_Check(Player_AddAmmo(&player, slot, 0) == 1 && player.ammo[slot] == 0 &&
                       player.weaponWheel.m_DisplaySlot == 9,
                   "adding nothing to an empty class selects nothing");
        player.ammo[slot] = CAPACITY - 1;
        Test_Check(Player_AddAmmo(&player, slot, 1) == 1 && player.ammo[slot] == CAPACITY &&
                       player.weaponWheel.m_DisplaySlot == 9,
                   "the last round fits and selects nothing");
        Test_Check(Player_AddAmmo(&player, slot, 1) == 0 && player.ammo[slot] == CAPACITY, "a full class takes none");
        player.ammo[slot] = CAPACITY + 1;
        Test_Check(Player_AddAmmo(&player, slot, 1) == 0 && player.ammo[slot] == CAPACITY + 1,
                   "an overfull class is left alone");
        player.ammo[slot] = 0;
        Test_Check(Player_AddAmmo(&player, slot, 1) == 1, "an empty class takes a round");
        Test_Check(player.weaponWheel.m_DisplaySlot == (slot < 3 ? wheel_slot[slot] : 9),
                   "the first bullets, energy or explosives select their weapon");

        reset();
        character.record.caps[slot] = 0;
        Test_Check(Player_AddAmmo(&player, slot, 1) == 0 && player.ammo[slot] == 0, "no capacity holds nothing");
    }

    reset();
    for (int i = 0; i < PICKUP_WEAPON_COUNT; i++) {
        const PickupWeaponRow *row = &g_pickupWeaponDefinitions[i];
        player.ammo[row->ammoSlot] = CAPACITY - 1;
        Test_Check(Player_IsAmmoPickupBelowCapacity(&player, row->head.id) == 1 && collect(row->head.id) == 1,
                   "one round short wants the pickup");
        player.ammo[row->ammoSlot] = CAPACITY;
        Test_Check(Player_IsAmmoPickupBelowCapacity(&player, row->head.id) == 0 && collect(row->head.id) == 0,
                   "a full class refuses the pickup");
    }
    Test_Check(Player_IsAmmoPickupBelowCapacity(&player, 3011) == 0 &&
                   Player_IsAmmoPickupBelowCapacity(&player, 3018) == 0 &&
                   Player_IsAmmoPickupBelowCapacity(&player, INT32_MIN) == 0 &&
                   Player_IsAmmoPickupBelowCapacity(&player, INT32_MAX) == 0,
               "an id beside the weapon table is no ammunition");
}

#define COUNT_ID(find, count)                                                  \
    do {                                                                       \
        int found = 0;                                                         \
        for (s32 id = -8; id <= 8192; id++)                                    \
            found += (find)(id) != nullptr;                                    \
        Test_Check(found == (count), "each row has one id and no other does"); \
        Test_Check(!(find)(INT32_MIN) && !(find)(INT32_MAX), "extreme ids");   \
    } while (0)

static void check_ids(void)
{
    COUNT_ID(Pickup_FindPowerup, PICKUP_POWERUP_COUNT);
    COUNT_ID(Pickup_FindWeapon, PICKUP_WEAPON_COUNT);
    COUNT_ID(Pickup_FindHealth, PICKUP_HEALTH_COUNT);
    COUNT_ID(Pickup_FindLife, PICKUP_LIFE_COUNT);
    COUNT_ID(Pickup_FindBundle, PICKUP_BUNDLE_COUNT);
    COUNT_ID(Pickup_FindTimed, PICKUP_TIMED_COUNT);
    COUNT_ID(Pickup_FindSpecial, PICKUP_SPECIAL_COUNT);

    static const s32 unknown[] = {INT32_MIN, -1, 0, 1700, 3011, 3049, INT32_MAX};
    reset();
    static unsigned char before[sizeof(SharedPlayer)];
    memcpy(before, &player, sizeof before);
    for (size_t i = 0; i < sizeof unknown / sizeof unknown[0]; i++)
        Test_Check(Pickup_DispatchHandler(&player, nullptr, unknown[i]) == 0, "an unknown id grants nothing");
    Test_Check(memcmp(before, (const unsigned char *)&player, sizeof before) == 0, "and changes nothing");
}

static void check_health_edges(void)
{
    static const s32 heals[] = {1701, 1702, 1703, 1704, 1720, 1721, 1722, 1723};

    reset();
    Test_Check(Player_GetMaxHealth(&player) == MAX_HEALTH, "the maximum is the definition in 256ths");
    for (size_t i = 0; i < sizeof heals / sizeof heals[0]; i++) {
        player.health = MAX_HEALTH - 1;
        Test_Check(collect(heals[i]) == 1, "one 256th short wants health");
        Test_Check(Pickup_DispatchHandler(&player, nullptr, heals[i]) == 1 && player.health == MAX_HEALTH,
                   "healing stops at the maximum");
        Test_Check(collect(heals[i]) == 0, "a full player refuses health");
        player.health = MAX_HEALTH + 1;
        Test_Check(collect(heals[i]) == 0, "an overfull player refuses health");
        player.health = 1;
        Test_Check(Pickup_DispatchHandler(&player, nullptr, heals[i]) == 1 && player.health > 1 &&
                       player.health <= MAX_HEALTH && player.actor.behavior.health == player.health,
                   "the last 256th heals within the maximum");
        player.health = 0;
        Test_Check(collect(heals[i]) == 0 && Pickup_DispatchHandler(&player, nullptr, heals[i]) == 0 &&
                       player.health == 0,
                   "the dead take nothing");
    }
    const PickupHealthRow *row = Pickup_FindHealth(1701);
    player.health = -1;
    Test_Check(Pickup_ApplyHealth(&player, row) == 0 && player.health == -1, "negative health is not healed");

    player.health = 25599;
    Test_Check(Playerai_IsHealthBelowThreshold(&player, 0) == 1, "below the threshold");
    player.health = 25600;
    Test_Check(Playerai_IsHealthBelowThreshold(&player, 0) == 0, "at the threshold");

    reset();
    character.health.health = 0;
    Test_Check(Player_GetMaxHealth(&player) == 0, "a definition with no health has no maximum");
    character.health.health = 100;
    g_gameSettings.counters.enabled = 1;
    settings.controlMode = 1;
    for (int type = 10; type <= 15; type++) {
        const s32 expected = type == 11 || type == 12 ? 0x19000 : type == 13 || type == 14 ? 76800 : MAX_HEALTH;
        settings.character = (s8)type;
        Test_Check(Player_GetMaxHealth(&player) == expected, "characters 11 to 14 carry their own maximum");
    }
    reset();
    g_gameSettings.controllerMode = 1;
    g_localPlayerProfiles[0].progress = 512;
    Test_Check(Player_GetMaxHealth(&player) == MAX_HEALTH + 512, "a human in the trials adds the profile's progress");
    player.computerControlled = 1;
    Test_Check(Player_GetMaxHealth(&player) == MAX_HEALTH, "a bot does not");
}

static void check_lives_and_bundles(void)
{
    reset();
    player.fraction = 98;
    Test_Check(Pickup_DispatchHandler(&player, nullptr, 1705) == 1 && player.fraction == 99 && player.runType == 0,
               "ninety nine points buy nothing yet");
    Test_Check(Pickup_DispatchHandler(&player, nullptr, 1706) == 1 && player.fraction == 9 && player.runType == 1,
               "the points past a hundred carry over");
    player.fraction = 90;
    player.runType = 8;
    Test_Check(Pickup_DispatchHandler(&player, nullptr, 1706) == 1 && player.fraction == 0 && player.runType == 9,
               "the ninth life is the last bought");

    reset();
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        player.ammo[i] = CAPACITY;
    PickupBundleRow full = *Pickup_FindBundle(3033);
    full.ammo[0] = full.ammo[1] = full.ammo[2] = 100;
    Test_Check(Pickup_ApplyAmmoBundle(&player, &full) == 1, "a bundle is taken by a full player");
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        Test_Check(player.ammo[i] == CAPACITY, "and fills nothing past the capacity");
    reset();
    Test_Check(collect(3033) == 1 && collect(3048) == 1 && Pickup_ApplyAmmoBundle(&player, &full) == 1,
               "an empty player takes a bundle");
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        Test_Check(player.ammo[i] == (i < 3 ? 100 : 0), "a bundle fills the first three classes only");

    Test_Check(Pickup_CanCollect(nullptr, &player) == 0 && Pickup_CanCollect(&player, nullptr) == 0 &&
                   Pickup_DispatchHandler(nullptr, nullptr, 3033) == 0,
               "a missing item or player is refused");
}

static void check_player_pools(void)
{
    static SharedPlayer players[2];
    static CPlayerPool pool;

    Test_Check(Playerai_GetPlayerByIndex(&pool, 0) == nullptr &&
                   Playerai_GetPlayerByIndex(&pool, UINT32_MAX) == nullptr &&
                   Playerai_CountLocalActivePlayers(&pool) == 0,
               "an empty pool has no player");
    players[0].next = &players[1];
    players[0].ammo[5] = players[1].ammo[5] = 1;
    players[1].computerControlled = 1;
    pool.m_ActiveList.head = &players[0];
    pool.m_ActiveList.count = 2;
    Test_Check(Playerai_GetPlayerByIndex(&pool, 0) == &players[0] &&
                   Playerai_GetPlayerByIndex(&pool, 1) == &players[1],
               "both ends of the pool are found");
    Test_Check(Playerai_GetPlayerByIndex(&pool, 2) == nullptr &&
                   Playerai_GetPlayerByIndex(&pool, UINT32_MAX) == nullptr,
               "an index past the pool finds nobody");
    Test_Check(Playerai_CountLocalActivePlayers(&pool) == 1, "bots are not counted");
}

/**
 * Runs the weapon, ammunition and pickup edge checks.
 *
 * @return 0 when every check holds.
 */
int main(void)
{
    Com_RngReseed(1);
    check_switch_groups();
    check_weapon_table();
    check_armed_weapons();
    check_ammo_edges();
    check_ids();
    check_health_edges();
    check_lives_and_bundles();
    check_player_pools();
    puts("weapons_and_pickups_edges: ok");
    return 0;
}
