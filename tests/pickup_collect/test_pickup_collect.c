/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pickup_CanCollect and Pickup_DispatchHandler of the game library over every row of the real pickup tables: a player
 * missing what a row grants may collect it, a player already full may not, and the row's handler grants it. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "test_check.h"

#include <string.h>

extern s32 Pickup_CanCollect(void *prop, SharedPlayer *actor);
extern s32 Pickup_DispatchHandler(SharedPlayer *actor, void *target, s32 id);

enum { MAX_HEALTH = 100 << 8, CAPACITY = 200, BODY_MODEL = 1120 };

/* The character definition: max health for Player_GetMaxHealth, ammunition capacities at 0x108, here with room for
 * every ammunition class. */
static union {
    ActorHealthDefinition health;
    struct { char unused[0x108]; int capacity[7]; } ammo;
} character;

static SharedPlayer player;
static Shared_PlayerSettingsRecord settings;

/** Gives the test a living player with no ammunition, no powerup slot taken and half health. */
static void reset_player(void)
{
    memset(&player, 0, sizeof player);
    memset(&settings, 0, sizeof settings);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    character.health.health = 100;
    for (int i = 0; i < 7; i++)
        character.ammo.capacity[i] = CAPACITY;
    player.actor.kind = 1;
    player.actor.type = BODY_MODEL;
    player.actor.flags = 0x300000;
    player.actor.definition = &character;
    player.record = (void *)&settings;
    player.health = MAX_HEALTH / 2;
    for (int i = 0; i < 22; i++)
        player.slots[i].category = -1;
}

static s32 can_collect(s32 id)
{
    LevelActor prop = {.kind = 1, .type = (u16)id};
    return Pickup_CanCollect(&prop, &player);
}

static void check_powerups(void)
{
    for (int i = 0; i < PICKUP_POWERUP_COUNT; i++) {
        const PickupPowerupRow *row = &g_pickupPowerupDefinitions[i];
        reset_player();
        Test_Check(can_collect(row->head.id), "a powerup with a free slot is collectable");
        Test_Check(Pickup_DispatchHandler(&player, nullptr, row->head.id) == 1, "a powerup is taken");
        Test_Check(player.slots[row->slot].category == 3, "a powerup takes weapon key 3");
        Test_Check(player.ammo[row->ammoSlot] == row->ammoCount, "a powerup grants its ammunition");
        Test_Check(player.actionEnabled == 0 && player.slots[0].category == -1 && player.slots[1].category == -1,
                   "powerup ammunition stays inside the ammunition counts");
        Test_Check(!can_collect(row->head.id), "a held powerup is not collectable");
    }
}

static void check_weapons(void)
{
    for (int i = 0; i < PICKUP_WEAPON_COUNT; i++) {
        const PickupWeaponRow *row = &g_pickupWeaponDefinitions[i];
        reset_player();
        Test_Check(can_collect(row->head.id), "ammunition below capacity is collectable");
        Test_Check(Pickup_DispatchHandler(&player, nullptr, row->head.id) == 1, "ammunition is taken");
        Test_Check(player.ammo[row->ammoSlot] == row->ammoCount, "ammunition is added to its class");
        player.ammo[row->ammoSlot] = CAPACITY;
        Test_Check(!can_collect(row->head.id), "ammunition at capacity is not collectable");
    }
}

static void check_health(void)
{
    for (int i = 0; i < PICKUP_HEALTH_COUNT; i++) {
        const PickupHealthRow *row = &g_pickupHealthDefinitions[i];
        reset_player();
        Test_Check(can_collect(row->head.id), "health below the maximum is collectable");
        Test_Check(Pickup_DispatchHandler(&player, nullptr, row->head.id) == 1, "health is taken");
        const s32 healed = MAX_HEALTH / 2 + (row->amount << 8);
        Test_Check(player.health == (healed < MAX_HEALTH ? healed : MAX_HEALTH), "health is added up to the maximum");
        player.health = MAX_HEALTH;
        Test_Check(!can_collect(row->head.id), "health at the maximum is not collectable");
    }
}

static void check_lives(void)
{
    for (int i = 0; i < PICKUP_LIFE_COUNT; i++) {
        const PickupLifeRow *row = &g_pickupLifeDefinitions[i];
        reset_player();
        Test_Check(Pickup_DispatchHandler(&player, nullptr, row->head.id) == 1, "life force is taken");
        Test_Check(player.fraction == row->points, "life force points are added");
    }
}

static void check_bundles(void)
{
    for (int i = 0; i < PICKUP_BUNDLE_COUNT; i++) {
        PickupBundleRow *row = &g_pickupAmmoDefinitions[i];
        reset_player();
        for (int slot = 0; slot < 3; slot++)
            row->ammo[slot] = (s16)(slot + 1);
        Test_Check(can_collect(row->head.id), "an ammo pack is collectable");
        Test_Check(Pickup_DispatchHandler(&player, nullptr, row->head.id) == 1, "an ammo pack is taken");
        for (int slot = 0; slot < 3; slot++)
            Test_Check(player.ammo[slot] == slot + 1, "an ammo pack fills each class");
        memset(row->ammo, 0, sizeof row->ammo);
    }
}

static void check_timed(void)
{
    static struct { ActorDefinitionHeader header; void *payload; } collected;
    static char payload[64];
    collected.payload = payload;
    reset_player();
    Test_Check(Pickup_DispatchHandler(&player, &collected, 1800) == 1, "invincibility is taken");
    Test_Check(player.shield == 120.0f, "invincibility raises the shield");
    for (int i = 0; i < PICKUP_TIMED_COUNT; i++)
        Test_Check(Pickup_FindTimed(g_pickupTimedDefinitions[i].head.id) == &g_pickupTimedDefinitions[i],
                   "every timed row is found by its id");
}

static void check_specials_and_refusals(void)
{
    reset_player();
    Test_Check(!can_collect(3030), "the retaliation switch is not collectable");
    Test_Check(can_collect(3031), "the claimed flag is collectable");
    Test_Check(can_collect(3032), "the random power is collectable");
    Test_Check(!can_collect(1), "an unknown item is not collectable");
    player.health = 0;
    Test_Check(!can_collect(g_pickupWeaponDefinitions[0].head.id), "a dead player collects nothing");
    reset_player();
    player.actor.flags = 0;
    Test_Check(!can_collect(g_pickupWeaponDefinitions[0].head.id), "a disabled actor collects nothing");
    reset_player();
    player.actor.kind = 2;
    Test_Check(!can_collect(g_pickupWeaponDefinitions[0].head.id), "an actor that is no player collects nothing");
}

/**
 * Runs the pickup checks.
 *
 * @return 0 when every check holds.
 */
int main(void)
{
    check_powerups();
    check_weapons();
    check_health();
    check_lives();
    check_bundles();
    check_timed();
    check_specials_and_refusals();
    puts("pickup collect: ok");
    return 0;
}
