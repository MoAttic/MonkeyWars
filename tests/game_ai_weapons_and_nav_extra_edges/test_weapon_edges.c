/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Weapon choice of the computer player: empty slots, class filters, keeping the held weapon, the
 * pinned seat and the switch to the next usable weapon. Every weapon index stays under 22. */
#include "COMMON/NAVIGATION_ACTOR_SEARCH_VIEWS.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/SHAREDCALLBACK5.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "test_check.h"

#include <stdint.h>
#include <string.h>

enum { WEAPONS = 22, ITEM_BASE = 1219, CLASS_ONE = 1, CLASS_TWO = 2 };

Shared_World g_world;
Shared_Game g_gameSettings; /* a match of no Trials run */
WeaponRecord *g_weaponInfoByType[WEAPONS];

void Nav_SelectAvailableWeapon(AiController *brain, s32 *ammo);
int Nav_SelectWeaponFromFirstAmmoGroup(void *brain);
int Nav_SelectWeaponFromSecondAmmoGroup(void *brain);
int Nav_SelectWeaponFromThirdAmmoGroup(void *brain);
void Nav_RequestRandomArmedWeapon(void *brain);
void Weapon_SupplyAmmoClasses(SharedPlayer *actor, s32 weapon);
int Weapon_HoldPinned(void *player);
s32 Weaponai_FindNextUsableWeapon(void *player);

static u32 armed; /* one bit per weapon the player has ammunition for */
static int pinned = -1;
static int effects;
static s32 randoms[16];
static int randomNext;
static s32 armedDraws[4];
static int armedDraw;

s32 Graphu64_NextRandom(void) {
    Test_Check(randomNext < 16, "a bounded number of draws");
    return randoms[randomNext++];
}
s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 weapon) {
    (void)player;
    Test_Check(weapon >= 0 && weapon < WEAPONS, "a weapon inside the table");
    return (s32)((armed >> (u32)weapon) & 1U);
}
s32 Particle_CountOwnerListOneEffects(char *pool, SharedPlayer *player) {
    (void)pool, (void)player;
    return effects;
}
s32 Weapon_PickRandomArmedWeapon(void *player) {
    (void)player;
    Test_Check(armedDraw < 4, "a bounded number of weapon draws");
    return armedDraws[armedDraw++];
}
/* No mode runs here, so the player chooses the weapon. */
int G_GameModeWeapon(const void *record);
int G_GameModeWeapon(const void *record) {
    (void)record;
    return -1;
}
int Runner_PinnedWeapon(const void *record) {
    (void)record;
    return pinned;
}
void Random_NoteRunnerWeapon(const void *record, int selected, const char *name) {
    (void)record, (void)selected, (void)name;
}

/* The level data: the weapon records with their ammunition classes. */
static WeaponRecord records[WEAPONS];
static s16 classes[WEAPONS][4];

static SharedPlayer player;
static Shared_PlayerSettingsRecord record;
static AiController brain;
static union {
    struct Model model;
    WeaponSelectionDefinition selection;
} definition;

static void reset(void) {
    static const char *name = "weapon";
    memset(&player, 0, sizeof player);
    memset(&record, 0, sizeof record);
    memset(&definition, 0, sizeof definition);
    memset(records, 0, sizeof records);
    memset(classes, 0, sizeof classes);
    memset(randoms, 0, sizeof randoms);
    for (int i = 0; i < WEAPONS; ++i) {
        records[i].name = (void *)&name;
        records[i].classes.weaponClass = classes[i];
        g_weaponInfoByType[i] = &records[i];
    }
    player.record = &record;
    player.computerControlled = 1;
    player.actor.definition = &definition;
    brain = (AiController){.player = &player, .actionDelay = 99};
    armed = 0x3FFFFF;
    pinned = -1;
    effects = 0;
    randomNext = 0;
    armedDraw = 0;
}

static void carry(int slot, int weapon) {
    definition.model.slots[slot] = ITEM_BASE + weapon;
}

/* Picks the last of the gathered choices, so the answer tells how many there were. */
static s32 pick(s32 *ammo, s32 draw) {
    randomNext = 0;
    randoms[0] = draw;
    randoms[1] = draw;
    player.requestedWeapon = -1;
    Nav_SelectAvailableWeapon(&brain, ammo);
    return player.requestedWeapon;
}

static void test_nothing_to_choose(void) {
    s32 full[8] = {1, 1, 1, 1, 1, 1, 1, 1};
    s32 empty[8] = {0};
    reset();
    Test_Check(pick(full, 0) == -1, "no carried weapon asks for none");
    for (int i = 0; i < 8; ++i)
        carry(i, i);
    Test_Check(pick(empty, 0) == -1, "empty ammunition groups ask for none");
    armed = 0;
    Test_Check(pick(full, 0) == -1 && brain.actionDelay == 99, "depleted weapons ask for none");
    armed = 0x3FFFFF;
    player.computerControlled = 0;
    Test_Check(pick(full, 0) == -1 && randomNext == 0, "a person picks for themselves");
}

static void test_depletion_and_groups(void) {
    reset();
    for (int i = 0; i < 8; ++i)
        carry(i, i + 14);
    memset(definition.selection.ammoGroups, 0, sizeof definition.selection.ammoGroups);
    definition.selection.ammoGroups[0][0] = 1;
    definition.selection.ammoGroups[1][7] = INT32_MAX;
    definition.selection.ammoGroups[2][3] = -1;
    player.selectedWeapon = 0;
    const struct {
        int (*select)(void *);
        s32 weapon;
    } groups[] = {{Nav_SelectWeaponFromFirstAmmoGroup, 14},
                  {Nav_SelectWeaponFromSecondAmmoGroup, 21},
                  {Nav_SelectWeaponFromThirdAmmoGroup, 17}};
    for (size_t i = 0; i < 3; ++i) {
        randomNext = 0;
        brain.actionDelay = 99;
        Test_Check(groups[i].select(&brain) == 1, "the selection step is done");
        Test_Check(player.requestedWeapon == groups[i].weapon && brain.actionDelay == 0,
                   "each group its own ammo");
    }
    armed = 1U << 20U;
    s32 full[8] = {1, 1, 1, 1, 1, 1, 1, 1};
    Test_Check(pick(full, INT32_MAX) == 20, "the one weapon with ammunition");
}

static void test_class_filters(void) {
    s32 full[8] = {1, 1, 1, 1, 0, 0, 0, 0};
    reset();
    carry(0, 0);
    carry(1, 1);
    carry(2, 2);
    carry(3, 3);
    classes[0][0] = CLASS_ONE; /* the first two weapons skip the filter */
    classes[1][0] = CLASS_TWO;
    classes[2][0] = CLASS_ONE;
    classes[3][0] = CLASS_TWO;
    player.selectedWeapon = 21;
    record.team = 0;
    Test_Check(pick(full, 1) == 1 && pick(full, 2) == 0, "mode 0 keeps two");
    record.team = 1;
    Test_Check(pick(full, 2) == 2 && pick(full, 3) == 0, "mode 1 drops class two");
    record.team = 2;
    Test_Check(pick(full, 3) == 3, "mode 2 allows all");
    record.team = 255;
    Test_Check(pick(full, 2) == 0 && record.team == 0, "an unknown mode becomes mode 0");

    reset();
    carry(0, 6);
    player.selectedWeapon = 21;
    Test_Check(pick(full, 0) == 5, "mode 0 treats kind 6 as 5");
    record.team = 2;
    Test_Check(pick(full, 0) == 6, "mode 2 keeps kind 6");
}

static void test_keeping_the_held_weapon(void) {
    s32 full[8] = {1, 1, 0, 0, 0, 0, 0, 0};
    reset();
    carry(0, 4);
    carry(1, 7);
    player.selectedWeapon = 4;
    player.weapon.behavior.fireMode = 2;
    Test_Check(pick(full, 0) == -1 && randomNext == 0, "weapon 4 in mode 2 is kept without a draw");
    player.weapon.behavior.fireMode = 1;
    effects = 1;
    Test_Check(pick(full, 0) == -1 && randomNext == 0, "a live effect keeps the weapon");
    effects = 0;
    Test_Check(pick(full, 21) == -1 && pick(full, 99) == -1, "79 rolls in 100 keep it");
    brain.actionDelay = 99;
    Test_Check(pick(full, 20) == 4 && brain.actionDelay == 99,
               "the same weapon again keeps the delay");
    Test_Check(pick(full, 1) == 7 && brain.actionDelay == 0, "another weapon clears the delay");
}

static void test_state_fourteen_and_random_weapon(void) {
    reset();
    player.slot = 14;
    player.selectedWeapon = 3;
    randoms[0] = 21;
    player.requestedWeapon = -1;
    s32 none[8] = {0};
    Nav_SelectAvailableWeapon(&brain, none);
    Test_Check(player.requestedWeapon == -1 && armedDraw == 0, "no random weapon at 21 in 100");
    randomNext = 0;
    randoms[0] = 20;
    armedDraws[0] = 21;
    armedDraws[1] = 16;
    armedDraws[2] = 15;
    Nav_SelectAvailableWeapon(&brain, none);
    Test_Check(player.requestedWeapon == 15 && armedDraw == 3 && brain.actionDelay == 0,
               "drawn until under 16");
    randomNext = 0;
    armedDraw = 0;
    armedDraws[0] = 3;
    brain.actionDelay = 99;
    Nav_RequestRandomArmedWeapon(&brain);
    Test_Check(player.requestedWeapon == 3 && brain.actionDelay == 99,
               "the held weapon keeps the delay");
}

static void test_pinned_seat(void) {
    reset();
    const int outside[] = {-1, WEAPONS, INT32_MIN, INT32_MAX};
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; ++i) {
        pinned = outside[i];
        Test_Check(Weapon_HoldPinned(&player) == 0, "a pin outside the table is no pin");
    }
    pinned = 21;
    classes[21][0] = 6;
    classes[21][1] = 2;
    classes[21][3] = 5;
    brain.actionDelay = 99;
    s32 none[8] = {0};
    Nav_SelectAvailableWeapon(&brain, none);
    Test_Check(player.requestedWeapon == 21 && player.slots[21].kind == 1 && brain.actionDelay == 0,
               "the pinned weapon");
    Test_Check(player.ammo[6] == 5, "the last ammunition class holds at least one use");
    player.ammo[6] = 30;
    Weapon_SupplyAmmoClasses(&player, 21);
    Test_Check(player.ammo[6] == 30, "supply never takes ammunition away");

    const s16 slots[] = {-1, AMMO_CLASS_COUNT, INT16_MIN, INT16_MAX};
    for (size_t i = 0; i < sizeof slots / sizeof slots[0]; ++i) {
        reset();
        classes[0][0] = slots[i];
        classes[0][1] = 100;
        Weapon_SupplyAmmoClasses(&player, 0);
        for (int a = 0; a < AMMO_CLASS_COUNT; ++a)
            Test_Check(player.ammo[a] == 0, "a class outside the slots");
    }
}

/* Weapon w sits in category c for each pair; every other weapon has none. */
static void categories(const int (*pairs)[2], int count) {
    for (int i = 0; i < WEAPONS; ++i)
        player.slots[i].category = -1;
    for (int i = 0; i < count; ++i)
        player.slots[pairs[i][0]].category = (s8)pairs[i][1];
}

static void test_next_usable_weapon(void) {
    static const int pairs[][2] = {{2, 1}, {3, 3}, {6, 5}, {18, 7}};
    reset();
    categories(pairs, 4);
    player.selectedWeapon = 3;
    player.computerControlled = 0;
    player.ammo[0] = 10;
    Test_Check(Weaponai_FindNextUsableWeapon(&player) == 18, "weapon 6 needs eleven rounds");
    player.ammo[0] = 11;
    Test_Check(Weaponai_FindNextUsableWeapon(&player) == 6, "weapon 6 with eleven rounds");
    armed = (1U << 2U) | (1U << 18U);
    Test_Check(Weaponai_FindNextUsableWeapon(&player) == 18, "a person takes weapon 18");
    player.computerControlled = 1;
    Test_Check(Weaponai_FindNextUsableWeapon(&player) == 2, "a bot passes it and goes down");
    armed = 0;
    Test_Check(Weaponai_FindNextUsableWeapon(&player) == 0,
               "nothing usable falls back to weapon 0");

    static WeaponRecord blade;
    player.packs[0] = (WeaponHeld){.record = &blade, .number = 64, .owned = 1};
    Test_Check(Weaponai_FindNextUsableWeapon(&player) == 64, "and to the melee weapon of a pack that took its place");
    player.packs[0].owned = 0;

    armed = 0x3FFFFF;
    const int outside[] = {-128, -1, 8, 127};
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; ++i) {
        categories(pairs, 4);
        player.selectedWeapon = 0;
        player.slots[0].category = (s8)outside[i];
        Test_Check(Weaponai_FindNextUsableWeapon(&player) == 2,
                   "a category outside 0 to 7 counts as 0");
    }
}

int main(void) {
    test_nothing_to_choose();
    test_depletion_and_groups();
    test_class_filters();
    test_keeping_the_held_weapon();
    test_state_fourteen_and_random_weapon();
    test_pinned_seat();
    test_next_usable_weapon();
    return 0;
}
