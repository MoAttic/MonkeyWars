/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Pickup_CanCollect and Pickup_DispatchHandler of the game library over every row of the real pickup tables: a player
 * missing what a row grants may collect it, a player already full may not, and the row's handler grants it. The capacity
 * of every ammunition class is read by each function that has one. */
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/ACTOR_DEFINITION.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "PICKUP/AMMO_IN_PLAY.H"
#include "test_check.h"
#include "match_roles.h"

#include <string.h>

extern s32 Pickup_CanCollect(void *prop, SharedPlayer *actor);
extern s32 Pickup_DispatchHandler(SharedPlayer *actor, void *target, s32 id);
extern s32 Player_AddAmmo(void *player, s32 slot, s32 amount);
extern s32 Player_IsAmmoPickupBelowCapacity(void *context, s32 pickupType);
extern void Player_GiveAmmoWithMessage(SharedPlayer *player, s32 type, s32 amount);

enum { MAX_HEALTH = 100 * 256, CAPACITY = 200, BODY_MODEL = 1120, UNKNOWN_ITEM = 1 };

/* The character definition as the pack holds it: max health and one ammunition capacity per class. Each class has a
 * capacity of its own, so a read of another class fails. */
static union {
    ActorHealthDefinition health;
    struct Character record;
} character;

/* The model ids of the level, which name what a kind 3 actor is. */
static struct { s32 unused, count; u16 ids[2]; } models = {.count = 2, .ids = {UNKNOWN_ITEM}};

static SharedPlayer player;
static Shared_PlayerSettingsRecord *const settings = g_gameSettings.playerSettings;

/** Gives the test a living player with no ammunition, no powerup slot taken and half health. */
static void reset_player(void)
{
    memset(&player, 0, sizeof player);
    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    /* The rows of the tables are checked in a Trial of the cartridge, which takes all ammunition. */
    g_gameSettings.controllerMode = 2;
    g_gameSession.menu->m_ActiveList.head = &player;
    G_RolesEnd();
    character.health.health = 100;
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        character.record.caps[i] = CAPACITY + i;
    player.actor.kind = 1;
    player.actor.type = BODY_MODEL;
    player.actor.flags = 0x300000;
    player.actor.definition = &character;
    player.record = settings;
    player.health = MAX_HEALTH / 2;
    for (int i = 0; i < 22; i++)
        player.slots[i].category = -1;
}

/** Whether the player may collect an item, the same for an actor with its own type and for a kind 3 pickup. */
static s32 can_collect(s32 id)
{
    LevelActor prop = {.kind = 1, .type = (u16)id};
    LevelActor pickup = {.kind = 3, .modelIndex = 1};
    const s32 collects = Pickup_CanCollect(&prop, &player);

    models.ids[1] = (u16)id;
    g_world.modelIds = &models;
    Test_Check(Pickup_CanCollect(&pickup, &player) == collects, "a kind 3 pickup follows the rule of its model id");
    return collects;
}

/** Gives the test a tagged player of a Frag Tag match. */
static void reset_tagged_player(void)
{
    reset_player();
    Test_Roles(ROLES_FRAG_TAG);
    G_MonkeyMark(settings);
}

/** Fills one class from empty through both functions that add ammunition. */
static void check_class_fill(int ammoClass, int capacity)
{
    Test_Check(Player_GetAmmoCapacity(&player, ammoClass) == capacity, "a class has its own capacity");
    player.ammo[ammoClass] = 0;
    Test_Check(Player_AddAmmo(&player, ammoClass, capacity + 1) == 1, "an empty class has room");
    Test_Check(player.ammo[ammoClass] == capacity, "added ammunition stops at the capacity");
    Test_Check(Player_AddAmmo(&player, ammoClass, 1) == 0, "a full class has no room");
    player.ammo[ammoClass] = 0;
    Player_GiveAmmoWithMessage(&player, ammoClass, capacity + 1);
    Test_Check(player.ammo[ammoClass] == capacity, "returned ammunition stops at the capacity");
    for (int other = 0; other < AMMO_CLASS_COUNT; other++)
        Test_Check(other == ammoClass || player.ammo[other] == 0, "the other classes keep their count");
    player.ammo[ammoClass] = 0;
}

/** Every class reads the character definition, and in the trials the base capacity with the bonus of a human. */
static void check_ammo_classes(void)
{
    static const int base[] = {50, 50, 5, 1, 3, 1, 1};

    _Static_assert(sizeof base / sizeof base[0] == AMMO_CLASS_COUNT, "one base capacity per class");
    Test_Check(sizeof g_baseAmmoCapacities == sizeof base, "the base table holds every class");
    reset_player();
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        check_class_fill(i, CAPACITY + i);

    reset_player();
    g_gameSettings.controllerMode = 1;
    player.computerControlled = 1;
    g_localPlayerProfiles[0].bonus0 = 10;
    g_localPlayerProfiles[0].bonus1 = 20;
    g_localPlayerProfiles[0].bonus2 = 2;
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        check_class_fill(i, base[i]);
    player.computerControlled = 0;
    for (int i = 0; i < AMMO_CLASS_COUNT; i++)
        check_class_fill(i, base[i] + (i == 0 ? 10 : i == 1 ? 20 : i == 2 ? 2 : 0));
    memset(&g_localPlayerProfiles[0], 0, sizeof g_localPlayerProfiles[0]);

    reset_player();
    player.pendingItem = -1;
    Test_Check(Player_GetAmmoCapacity(&player, -1) == 0, "no class has no capacity");
    Test_Check(Player_AddAmmo(&player, -1, 1) == 0 && player.pendingItem == -1, "no class adds nothing");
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
        Test_Check(player.slots[0].category == -1 && player.slots[1].category == -1,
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
        player.ammo[row->ammoSlot] = (s16)(CAPACITY + row->ammoSlot - 1);
        Test_Check(can_collect(row->head.id) && Player_IsAmmoPickupBelowCapacity(&player, row->head.id),
                   "ammunition one below capacity is collectable");
        player.ammo[row->ammoSlot] = (s16)(CAPACITY + row->ammoSlot);
        Test_Check(!can_collect(row->head.id) && !Player_IsAmmoPickupBelowCapacity(&player, row->head.id),
                   "ammunition at capacity is not collectable");
    }
}

static void check_health(void)
{
    for (int i = 0; i < PICKUP_HEALTH_COUNT; i++) {
        const PickupHealthRow *row = &g_pickupHealthDefinitions[i];
        reset_player();
        Test_Check(can_collect(row->head.id), "health below the maximum is collectable");
        Test_Check(Pickup_DispatchHandler(&player, nullptr, row->head.id) == 1, "health is taken");
        const s32 healed = MAX_HEALTH / 2 + (row->amount * 256);
        Test_Check(player.health == (healed < MAX_HEALTH ? healed : MAX_HEALTH), "health is added up to the maximum");
        player.health = MAX_HEALTH;
        Test_Check(!can_collect(row->head.id), "health at the maximum is not collectable");
    }
}

/** A life or timed item is refused by touch, except for a tagged player of a Frag Tag match, who may collect anything. */
static void check_touch_refused(s32 id)
{
    reset_player();
    Test_Check(!can_collect(id), "a life or timed item is not collectable");
    reset_tagged_player();
    Test_Check(can_collect(id), "a tagged player collects a life or timed item");
    reset_player();
}

static void check_lives(void)
{
    for (int i = 0; i < PICKUP_LIFE_COUNT; i++) {
        const PickupLifeRow *row = &g_pickupLifeDefinitions[i];
        check_touch_refused(row->head.id);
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
    for (int i = 0; i < PICKUP_TIMED_COUNT; i++) {
        const s32 id = g_pickupTimedDefinitions[i].head.id;
        Test_Check(Pickup_FindTimed(id) == &g_pickupTimedDefinitions[i], "every timed row is found by its id");
        check_touch_refused(id);
    }
}

static void check_specials_and_refusals(void)
{
    reset_player();
    Test_Check(!can_collect(3030), "the retaliation switch is not collectable");
    Test_Check(can_collect(3031), "the claimed flag is collectable");
    Test_Check(can_collect(3032), "the random power is collectable");
    Test_Check(!can_collect(UNKNOWN_ITEM), "an unknown item is not collectable");
    player.health = 0;
    Test_Check(!can_collect(g_pickupWeaponDefinitions[0].head.id), "a dead player collects nothing");
    reset_player();
    player.actor.flags = 0;
    Test_Check(!can_collect(g_pickupWeaponDefinitions[0].head.id), "a disabled actor collects nothing");
    reset_player();
    player.actor.kind = 2;
    Test_Check(!can_collect(g_pickupWeaponDefinitions[0].head.id), "an actor that is no player collects nothing");
}

/* The pack weapon that lies at the items of the arena, -1 for none. These definitions win over the game's, which read the
 * installed packs. */
static s32 lying_pack = -1;
static Pack_Weapon launcher;

s32 PackArms_Lying(const void *pickup)
{
    (void)pickup;
    return lying_pack;
}

const Pack_Weapon *Pack_ArsenalByNumber(int number)
{
    return number == lying_pack ? &launcher : nullptr;
}

/* A cartridge weapon whose two modes fire bullets, and the ammunition item of each store. */
enum { BULLET_WEAPON = 3, BULLETS = 3014, ENERGY = 3012, EXPLOSIVES = 3016 };

/** Gives the test the player of a standard match. */
static void reset_match_player(void)
{
    reset_player();
    g_gameSettings.controllerMode = 0;
}

/** A standard match takes the ammunition that one of its weapons fires, and no other. */
static void check_ammo_in_play(void)
{
    PickupBundleRow *row = &g_pickupAmmoDefinitions[0];
    static SharedPlayer rival;

    reset_match_player();
    player.slots[BULLET_WEAPON].category = 1;
    Test_Check(can_collect(BULLETS), "ammunition of a held weapon is collectable");
    Test_Check(!can_collect(ENERGY) && !can_collect(EXPLOSIVES), "ammunition that no weapon fires is refused, so it stays");
    row->ammo[0] = 1, row->ammo[1] = 2, row->ammo[2] = 3;
    Test_Check(can_collect(row->head.id), "a mixed pack is collectable");
    Test_Check(Pickup_DispatchHandler(&player, nullptr, row->head.id) == 1, "a mixed pack is taken");
    Test_Check(player.ammo[0] == 1 && player.ammo[1] == 0 && player.ammo[2] == 0, "a pack gives the stores in play alone");
    row->ammo[0] = 0;
    Test_Check(!can_collect(row->head.id), "a pack with no store in play is refused");

    /* The rack of any fighter puts a store in play. */
    reset_match_player();
    memset(&rival, 0, sizeof rival);
    for (int i = 0; i < WEAPON_COUNT; i++)
        rival.slots[i].category = i == BULLET_WEAPON ? 1 : -1;
    player.next = &rival;
    Test_Check(can_collect(BULLETS) && !can_collect(ENERGY), "the weapon of another fighter puts its store in play");

    /* A pack weapon draws on the store its pool falls back to. */
    static Pack_AmmoPool cells = {.id = "cells", .max = 10, .fallback = PACK_AMMO_ENERGY};
    static WeaponOperations pooled = {.pools = {&cells}};
    static WeaponRecord cell_gun = {.operations = &pooled};
    reset_match_player();
    player.packs[0] = (WeaponHeld){.record = &cell_gun, .number = WEAPON_COUNT + 42, .owned = 1};
    Test_Check(can_collect(ENERGY) && !can_collect(BULLETS), "a pack weapon puts the store of its pool in play");

    /* A weapon that lies in a sector of the arena. */
    static _Alignas(struct StaticObject) struct {
        u32 words[4];
        SceneStaticSection section;
        struct StaticObject item;
    } pack = {.words = {2, 16, 16, sizeof pack}};
    static struct CacheResourceNode node = {.data = &pack};
    reset_match_player();
    pack.section.count = 1;
    pack.item.id = 1; /* the model index, which a LevelActor holds at the same place */
    pack.item.state = 3;
    launcher.spec.ammo.store = PACK_AMMO_EXPLOSIVES;
    lying_pack = WEAPON_COUNT + 43;
    static WorldSector sector = {.resource = &node};
    g_world.sectors = &sector;
    g_world.sectorCount = 1;
    models.ids[1] = (u16)g_pickupPowerupDefinitions[0].head.id;
    g_world.modelIds = &models;
    Test_Check(Ammo_InPlay(2) && !Ammo_InPlay(0), "a pack weapon that lies in the arena puts its store in play");
    lying_pack = -1;
    Test_Check(!Ammo_InPlay(2), "a power weapon of the cartridge fills no store");
    g_world.sectorCount = 0;

    /* A Trial of the cartridge takes all, with one player and with two. */
    for (int mode = 1; mode <= 2; mode++) {
        reset_player();
        g_gameSettings.controllerMode = (u8)mode;
        row->ammo[0] = 1, row->ammo[1] = 2, row->ammo[2] = 3;
        Test_Check(Pickup_DispatchHandler(&player, nullptr, row->head.id) == 1, "a Trial takes a pack");
        Test_Check(player.ammo[0] == 1 && player.ammo[1] == 2 && player.ammo[2] == 3, "a Trial takes every store");
    }
    memset(row->ammo, 0, sizeof row->ammo);
}

/**
 * Runs the pickup checks.
 *
 * @return 0 when every check holds.
 */
int main(void)
{
    check_ammo_classes();
    check_powerups();
    check_weapons();
    check_health();
    check_lives();
    check_bundles();
    check_timed();
    check_specials_and_refusals();
    check_ammo_in_play();
    puts("pickup collect: ok");
    return 0;
}
