/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The ammunition tables of the weapon slots: every row names something, its amounts stay in the range the game uses and the
 * rows of each slot class agree on their capacity. */
#include "test_check.h"

#include <stddef.h>

#define REQUIREMENTS(X) \
    X(D077C) X(D0794) X(D07A4) X(D07AC) X(D07B4) X(D07EC) X(D0804) X(D0814) X(D081C) X(D083C) X(D0844) X(D084C) X(D085C) \
    X(D0864) X(D087C) X(D0884) X(D088C) X(D0894) X(D089C) X(D08A4) X(D08AC) X(D08B4) X(D08BC) X(D08C4) X(D08D4)
#define CAPACITIES(X) \
    X(15) X(16) X(17) X(18) X(19) X(20) X(21) X(22) X(23) X(24) X(25) X(26) X(27) X(28) X(29) X(30) X(31) X(32) X(33) \
    X(34) X(35) X(36) X(37) X(38) X(39) X(40) X(41) X(42) X(43) X(44) X(45) X(46) X(47) X(48) X(49) X(50) X(51) X(52) \
    X(53) X(54) X(55) X(56) X(57) X(58) X(59)
#define COSTS(X) \
    X(15) X(16) X(18) X(22) X(23) X(24) X(25) X(26) X(27) X(29) X(30) X(32) X(35) X(36) X(37) X(41) X(44) X(45) X(56) \
    X(58) X(59)

#define DECLARE_REQUIREMENT(address) extern unsigned short g_WeaponRequirementItemId##address##UsRev1[];
#define DECLARE_CAPACITY(row) extern unsigned short g_weaponAmmoSlotCapacity##row[2];
#define DECLARE_COST(row) extern unsigned short g_weaponAmmoResourceCost##row[2];
REQUIREMENTS(DECLARE_REQUIREMENT)
CAPACITIES(DECLARE_CAPACITY)
COSTS(DECLARE_COST)

#define LIST_REQUIREMENT(address) g_WeaponRequirementItemId##address##UsRev1,
#define LIST_CAPACITY(row) g_weaponAmmoSlotCapacity##row,
#define LIST_COST(row) g_weaponAmmoResourceCost##row,

/** Checks that every row of a table names an item and asks for one to a hundred of it. */
static void check_amounts(const unsigned short *const *rows, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        Test_Check(rows[i][0] != 0, "a row names an item");
        Test_Check(rows[i][1] >= 1 && rows[i][1] <= 100, "a row asks for one to a hundred of it");
    }
}

int main(void) {
    static const unsigned short *const requirements[] = {REQUIREMENTS(LIST_REQUIREMENT)};
    static const unsigned short *const capacities[] = {CAPACITIES(LIST_CAPACITY)};
    static const unsigned short *const costs[] = {COSTS(LIST_COST)};
    /* The capacity of each slot class, 0 to 6. */
    static const unsigned short capacity_of[] = {200, 100, 75, 20, 20, 1, 20};

    check_amounts(requirements, sizeof requirements / sizeof requirements[0]);
    check_amounts(costs, sizeof costs / sizeof costs[0]);
    static_assert(sizeof requirements / sizeof requirements[0] == 25, "every requirement row is listed");
    static_assert(sizeof capacities / sizeof capacities[0] == 45, "every capacity row from 15 to 59 is listed");
    static_assert(sizeof costs / sizeof costs[0] == 21, "every cost row is listed");
    bool used[sizeof capacity_of / sizeof capacity_of[0]] = {false};
    for (size_t i = 0; i < sizeof capacities / sizeof capacities[0]; ++i) {
        const unsigned short slot = capacities[i][0];
        Test_Check(slot < sizeof capacity_of / sizeof capacity_of[0], "a capacity row names a slot class");
        Test_Check(capacities[i][1] == capacity_of[slot], "every row of a class holds the same count");
        used[slot] = true;
    }
    for (size_t slot = 0; slot < sizeof used / sizeof used[0]; ++slot) {
        Test_Check(used[slot], "every slot class has a row");
    }
    puts("ammo_tables: ok");
    return 0;
}
