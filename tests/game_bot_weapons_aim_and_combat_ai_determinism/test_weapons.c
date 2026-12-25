/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Which weapon a bot asks for: the difficulty tier decides whether it takes energy and explosive
 * weapons, a dry weapon is never picked, and a bot that holds a usable weapon mostly keeps it. The
 * choice does not read the range to the target and ranks no weapon above another. */
#include "fixture.h"

extern int Nav_SelectWeaponFromFirstAmmoGroup(void *brain);
extern s32 Playerai_PlayerHasAmmoForWeapon(void *player, s32 weapon);

enum { DRAWS = 3000, NONE = 0, MINIGUN_KIND = 6, RANDOM_STATE = 14 };

static WeaponRecord records[WEAPONS];
/* Slot, most the slot holds, id and the cost of one use, as the weapon table names them. */
static s16 classes[3][4] = {{BULLETS, 200, 0, 1}, {ENERGY, 200, 0, 1}, {EXPLOSIVES, 20, 0, 1}};

/** One bot with bullet weapons 2, 5 and 6, energy weapon 7 and explosive weapon 9 in its first
 * ammunition group. */
static void reset(int fill, int difficulty, uint64_t seed) {
    static const int carried[] = {2, 5, 6, 7, 9};
    Bots_Init(1, fill, seed, difficulty);
    for (int weapon = 0; weapon < WEAPONS; ++weapon) {
        int slot = weapon >= 9 && weapon <= 11  ? EXPLOSIVES
                   : weapon >= 7 && weapon <= 8 ? ENERGY
                                                : BULLETS;
        records[weapon].classes.weaponClass = classes[slot];
        g_weaponInfoByType[weapon] = &records[weapon];
    }
    for (size_t i = 0; i < sizeof carried / sizeof carried[0]; ++i) {
        g_definition[0].model.slots[i] = FIRST_GUN + carried[i];
        g_definition[0].selection.ammoGroups[0][i] = 1;
    }
    g_bot[0]->ammo[BULLETS] = 100;
    g_bot[0]->ammo[ENERGY] = 100;
    g_bot[0]->ammo[EXPLOSIVES] = 10;
}

/** Asks for a weapon many times from empty hands and counts the answers. */
static void draw(int counts[WEAPONS]) {
    memset(counts, 0, WEAPONS * sizeof counts[0]);
    for (int i = 0; i < DRAWS; ++i) {
        g_bot[0]->selectedWeapon = NONE;
        g_bot[0]->requestedWeapon = NONE;
        Nav_SelectWeaponFromFirstAmmoGroup(g_brain[0]);
        ++counts[g_bot[0]->requestedWeapon];
    }
}

static void test_difficulty_tiers(void) {
    int counts[WEAPONS];

    reset(0xA5, HARD, 1);
    draw(counts);
    for (int weapon = 0; weapon < WEAPONS; ++weapon) {
        const bool carried =
            weapon == 2 || weapon == 5 || weapon == 6 || weapon == 7 || weapon == 9;
        Test_Check(carried ? counts[weapon] > DRAWS / 7 && counts[weapon] < DRAWS / 4
                           : !counts[weapon],
                   "a hard bot takes each carried weapon about equally often");
    }

    reset(0xA5, MEDIUM, 1);
    draw(counts);
    Test_Check(!counts[9] && counts[7] && counts[2] && counts[5] && counts[6],
               "a medium bot leaves explosives alone, so it never blows itself up");

    reset(0xA5, EASY, 1);
    draw(counts);
    Test_Check(!counts[9] && !counts[7], "an easy bot takes bullet weapons only");
    Test_Check(!counts[MINIGUN_KIND] && counts[5] > counts[2],
               "an easy bot asks for weapon 5 in place of 6");

    reset(0xA5, 7, 1);
    draw(counts);
    Test_Check(g_bot[0]->record->team == EASY && !counts[9] && !counts[7],
               "an unknown tier turns into the easy one");
}

static void test_ammo(void) {
    int counts[WEAPONS];

    reset(0x5A, HARD, 2);
    g_bot[0]->ammo[EXPLOSIVES] = 0;
    g_bot[0]->ammo[ENERGY] = 0;
    draw(counts);
    Test_Check(!counts[9] && !counts[7] && counts[2] && counts[5] && counts[6],
               "a dry weapon is never picked");

    g_bot[0]->ammo[BULLETS] = 0;
    g_bot[0]->selectedWeapon = g_bot[0]->requestedWeapon = 2;
    Nav_SelectWeaponFromFirstAmmoGroup(g_brain[0]);
    Test_Check(g_bot[0]->requestedWeapon == 2, "with every weapon dry the request stands");

    reset(0x5A, HARD, 2);
    g_definition[0].selection.ammoGroups[0][4] = 0;
    draw(counts);
    Test_Check(!counts[9], "a weapon the ammunition group switches off is not picked");

    reset(0x5A, HARD, 2);
    g_bot[0]->ammo[BULLETS] = 3;
    Test_Check(Playerai_PlayerHasAmmoForWeapon(g_bot[0], 3) &&
                   !Playerai_PlayerHasAmmoForWeapon(g_bot[0], 4),
               "weapons 3 and 4 need three and five rounds");
    g_bot[0]->ammo[BULLETS] = 5;
    Test_Check(Playerai_PlayerHasAmmoForWeapon(g_bot[0], 4), "five rounds arm weapon 4");
    g_bot[0]->ammo[EXPLOSIVES] = 0;
    Test_Check(!Playerai_PlayerHasAmmoForWeapon(g_bot[0], 12), "no charge and nothing laid");
    g_bots.effects = 1;
    Test_Check(Playerai_PlayerHasAmmoForWeapon(g_bot[0], 12), "a laid charge still arms weapon 12");
}

/** Counts how often a bot that holds weapon 2 leaves it, over many asks. */
static int leaves(void) {
    int count = 0;
    for (int i = 0; i < DRAWS; ++i) {
        g_bot[0]->selectedWeapon = g_bot[0]->requestedWeapon = 2;
        g_brain[0]->actionDelay = 9;
        Nav_SelectWeaponFromFirstAmmoGroup(g_brain[0]);
        const bool changed = g_bot[0]->requestedWeapon != 2;
        Test_Check(g_brain[0]->actionDelay == (changed ? 0 : 9),
                   "only a new weapon ends the fire pause");
        count += changed;
    }
    return count;
}

static void test_keeping(void) {
    reset(0xA5, HARD, 3);
    const int changes = leaves();
    /* 21 in 100 asks draw again, and four of the five draws name another weapon. */
    Test_Check(changes > DRAWS * 13 / 100 && changes < DRAWS * 21 / 100,
               "a bot mostly keeps its weapon");

    g_bots.effects = 1;
    Test_Check(leaves() == 0, "a bot keeps its weapon while its shots are in flight");
    g_bots.effects = 0;

    g_bot[0]->selectedWeapon = g_bot[0]->requestedWeapon = 4;
    g_definition[0].model.slots[5] = FIRST_GUN + 4;
    g_definition[0].selection.ammoGroups[0][5] = 1;
    g_bot[0]->weapon.behavior.fireMode = ALTERNATE;
    for (int i = 0; i < 200; ++i) {
        Nav_SelectWeaponFromFirstAmmoGroup(g_brain[0]);
        Test_Check(g_bot[0]->requestedWeapon == 4,
                   "weapon 4 in its alternate mode is not put away");
    }

    reset(0xA5, HARD, 3);
    g_bot[0]->computerControlled = 0;
    g_bot[0]->requestedWeapon = NONE;
    for (int i = 0; i < 50; ++i)
        Nav_SelectWeaponFromFirstAmmoGroup(g_brain[0]);
    Test_Check(g_bot[0]->requestedWeapon == NONE, "a person's weapon is left alone");
}

static void test_random_arms(void) {
    int changes = 0;
    reset(0x5A, HARD, 4);
    g_bot[0]->slot = RANDOM_STATE;
    g_bot[0]->ammo[EXPLOSIVES] = 0;
    for (int i = 0; i < DRAWS; ++i) {
        g_bot[0]->selectedWeapon = g_bot[0]->requestedWeapon = 2;
        Nav_SelectWeaponFromFirstAmmoGroup(g_brain[0]);
        const int asked = g_bot[0]->requestedWeapon;
        Test_Check(asked >= 0 && asked < 16 && Playerai_PlayerHasAmmoForWeapon(g_bot[0], asked),
                   "a random weapon is one that can fire");
        changes += asked != 2;
    }
    Test_Check(changes > DRAWS / 10 && changes < DRAWS / 4, "about one ask in five draws again");
}

int main(void) {
    test_difficulty_tiers();
    test_ammo();
    test_keeping();
    test_random_arms();
    puts("bot_ai_weapons: ok");
    return 0;
}
