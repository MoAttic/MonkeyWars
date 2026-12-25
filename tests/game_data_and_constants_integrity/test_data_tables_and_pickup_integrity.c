/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The shipped tables of the game library: pickup rows and their finders, loadout items, arena
 * lists, rank titles, medal names, weapon ammunition rows and the movement numbers. */
#include "COMMON/CONTROL.H"
#include "COMMON/PICKUP_DEFINITIONS.H"
#include "COMMON/PROFILE_RANK_TITLES.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "PORT/QUICKMATCH.H"
#include "test_check.h"
#include "ui/screens/trials_screens.h"

#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

#define COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

enum { CATALOGUE_ARENAS = 40, LEVEL_ARENAS = 36, WEAPON_SLOTS = 22 };

struct ArenaCatalogueEntry {
    int key, other, reserved, value;
};
extern struct ArenaCatalogueEntry g_scenarioCatalogueWidgetPairs[];
extern TextEntry g_focusUnlockEntries[];
extern s32 g_scenarioArenaSelectionTable[157];
extern s32 ScenarioSetup_GetCategoryEntryCount(int index);

/* A movement row of the game: eight numbers, a reserved word and a sound. */
struct Motion {
    float motion[8];
    short reserved, sound;
};
extern struct Motion g_playerJumpMovementParameters[], g_playerRideMovementParameters[],
    g_playerLeapMovementParameters[], g_playerGroundMovementParameters[],
    g_playerClimbMovementParameters[], g_playerSwimMovementParameters[],
    g_playerFloatMovementParameters[];
extern float g_playerAirViewAngleParameters[6], g_playerGroundViewAngleParameters[6],
    g_playerRideViewAngleParameters[6], g_playerSwimViewAngleParameters[6],
    g_playerFloatViewAngleParameters[6];

/* The head of every pickup row, gathered to compare rows across the seven tables. */
static const PickupHeader *s_heads[64];
static size_t s_headCount;

/**
 * Keeps a row head and checks what every pickup row states.
 * @param head The row head.
 * @param found True when the finder of the table returns this row for its id.
 * @param handled True when the row names a handler.
 */
static void gather(const PickupHeader *head, bool found, bool handled) {
    Test_Check(s_headCount < COUNT_OF(s_heads), "the pickup tables fit the test");
    s_heads[s_headCount++] = head;
    Test_Check(found, "a row is found by its own id");
    Test_Check(handled, "a row has a handler");
    Test_Check(head->id > 0 && head->sound >= 0 && head->event >= -1, "a row head is in range");
}

#define GATHER_TABLE(table, count, find)                                                           \
    for (int i = 0; i < (count); i++) {                                                            \
        gather(&(table)[i].head, find((table)[i].head.id) == &(table)[i],                          \
               (table)[i].apply != nullptr);                                                       \
    }

static void check_pickup_tables(void) {
    GATHER_TABLE(g_pickupPowerupDefinitions, PICKUP_POWERUP_COUNT, Pickup_FindPowerup)
    GATHER_TABLE(g_pickupWeaponDefinitions, PICKUP_WEAPON_COUNT, Pickup_FindWeapon)
    GATHER_TABLE(g_pickupHealthDefinitions, PICKUP_HEALTH_COUNT, Pickup_FindHealth)
    GATHER_TABLE(g_pickupLifeDefinitions, PICKUP_LIFE_COUNT, Pickup_FindLife)
    GATHER_TABLE(g_pickupAmmoDefinitions, PICKUP_BUNDLE_COUNT, Pickup_FindBundle)
    GATHER_TABLE(g_pickupTimedDefinitions, PICKUP_TIMED_COUNT, Pickup_FindTimed)
    GATHER_TABLE(g_pickupSpecialDefinitions, PICKUP_SPECIAL_COUNT, Pickup_FindSpecial)

    for (size_t i = 0; i < s_headCount; i++) {
        /* Life pickups alone post no message. */
        const bool silent = Pickup_FindLife(s_heads[i]->id) != nullptr;
        Test_Check(silent == (s_heads[i]->label == nullptr), "only a life pickup has no message");
        Test_Check(silent || (s_heads[i]->label[0] != nullptr && s_heads[i]->label[0][0] != '\0'),
                   "a message has words");
        for (size_t j = i + 1; j < s_headCount; j++) {
            Test_Check(s_heads[i]->id != s_heads[j]->id, "no item id names two pickups");
        }
    }
    for (int i = 0; i < PICKUP_POWERUP_COUNT; i++) {
        const PickupPowerupRow *row = &g_pickupPowerupDefinitions[i];
        Test_Check(row->slot >= 0 && row->slot < WEAPON_SLOTS && row->ammoCount > 0,
                   "a power weapon fills a slot");
    }
    for (int i = 0; i < PICKUP_WEAPON_COUNT; i++) {
        const PickupWeaponRow *row = &g_pickupWeaponDefinitions[i];
        Test_Check(row->ammoSlot >= 0 && row->ammoSlot < 3 && row->ammoCount > 0,
                   "rounds fill an ammunition class");
    }
    for (int i = 0; i < PICKUP_HEALTH_COUNT; i++) {
        const PickupHealthRow *row = &g_pickupHealthDefinitions[i];
        Test_Check(row->amount > 0 && row->amount <= row->limit, "health is given within its cap");
    }

    /* The last probe is a real id past the width of the stored id, which must not wrap into a row.
     */
    const s32 misses[] = {
        INT_MIN, -1, 0, 1, SHRT_MAX, INT_MAX, g_pickupHealthDefinitions[0].head.id + 0x10000};
    for (size_t i = 0; i < COUNT_OF(misses); i++) {
        const s32 id = misses[i];
        Test_Check(Pickup_FindPowerup(id) == nullptr && Pickup_FindWeapon(id) == nullptr &&
                       Pickup_FindHealth(id) == nullptr && Pickup_FindLife(id) == nullptr &&
                       Pickup_FindBundle(id) == nullptr && Pickup_FindTimed(id) == nullptr &&
                       Pickup_FindSpecial(id) == nullptr,
                   "an id of no pickup finds no row");
    }
}

static void check_loadout_items(void) {
    const struct {
        const EquipEntry *items;
        size_t count;
    } tables[] = {{g_loadoutColumnOneItems, COUNT_OF(g_loadoutColumnOneItems)},
                  {g_loadoutWeaponItems, COUNT_OF(g_loadoutWeaponItems)},
                  {g_loadoutColumnFourItems, COUNT_OF(g_loadoutColumnFourItems)}};
    bool taken[WEAPON_SLOTS] = {false};

    for (size_t t = 0; t < COUNT_OF(tables); t++) {
        for (size_t i = 0; i < tables[t].count; i++) {
            const EquipEntry *item = &tables[t].items[i];
            Test_Check(item->kind > 0 && item->kind < WEAPON_SLOTS,
                       "a loadout item is a weapon past the war hammer");
            Test_Check(!taken[item->kind], "no weapon is offered twice");
            taken[item->kind] = true;
            Test_Check(item->item > 0 && item->resource > 0 && item->label != nullptr &&
                           item->label[0] != '\0',
                       "a loadout item has a model, a name id and a name");
        }
    }
}

static void check_weapon_model_ids(void) {
    for (s32 weapon = 0; weapon < WEAPON_COUNT; weapon++) {
        Test_Check(Weapon_IndexOfModelId(WEAPON_MODEL_ID_BASE + weapon) == weapon,
                   "a weapon model names its weapon");
    }
    static const s32 others[] = {
        INT_MIN, -1, 0, WEAPON_MODEL_ID_BASE - 1, WEAPON_MODEL_ID_BASE + WEAPON_COUNT, INT_MAX};
    for (size_t i = 0; i < COUNT_OF(others); i++) {
        Test_Check(Weapon_IndexOfModelId(others[i]) == -1, "another model is no weapon");
    }
    const s32 none[2] = {0, INT_MAX};
    Test_Check(Weapon_SlotsAreMeleeOnly(none, 2) == 0 && Weapon_SlotsAreMeleeOnly(none, 0) == 0 &&
                   Weapon_SlotsAreMeleeOnly(nullptr, -1) == 0,
               "a model with no weapon is not melee only");
}

static void check_arena_lists(void) {
    const s32 *lists[4] = {g_cupCategoryZeroArenaControls, g_cupCategoryOneArenaControls,
                           g_cupCategoryTwoArenaControls, g_cupCategoryThreeArenaControls};
    bool listed[CATALOGUE_ARENAS] = {false};

    for (int i = 0; i < CATALOGUE_ARENAS; i++) {
        for (int j = i + 1; j < CATALOGUE_ARENAS; j++) {
            Test_Check(g_scenarioCatalogueWidgetPairs[i].key !=
                           g_scenarioCatalogueWidgetPairs[j].key,
                       "no screen key names two arenas");
        }
        const s32 value = g_scenarioCatalogueWidgetPairs[i].value;
        Test_Check(value >= 0 && value < LEVEL_ARENAS, "a catalogue arena value is a level");
        Test_Check(g_scenarioArenaSelectionTable[(size_t)i * 4] == value,
                   "both arena tables name the same level");
    }
    for (int list = 0; list < 4; list++) {
        for (int entry = 0; entry < ScenarioSetup_GetCategoryEntryCount(list); entry++) {
            int slot = 0;
            while (slot < CATALOGUE_ARENAS &&
                   g_scenarioCatalogueWidgetPairs[slot].key != lists[list][entry]) {
                slot++;
            }
            Test_Check(slot < CATALOGUE_ARENAS, "a list key is in the catalogue");
            Test_Check(!listed[slot], "no arena is listed twice");
            listed[slot] = true;
        }
    }
    for (int i = 0; i < CATALOGUE_ARENAS; i++) {
        Test_Check(listed[i], "every catalogue arena is in a list");
    }
}

static void check_titles_and_medals(void) {
    for (int i = 0; i < PROFILE_RANK_COUNT; i++) {
        Test_Check(g_profileRankTitles[i] != nullptr && g_profileRankTitles[i][0] != '\0',
                   "a rank has a title");
        for (int j = i + 1; j < PROFILE_RANK_COUNT; j++) {
            Test_Check(strcmp(g_profileRankTitles[i], g_profileRankTitles[j]) != 0,
                       "no title names two ranks");
        }
    }
    for (int medal = 0; medal < BADGES_MEDAL_TOTAL; medal++) {
        const char *name = G_BadgesMedalName(medal);
        Test_Check(name != nullptr && name[0] != '\0', "a medal has its words");
        Test_Check(g_focusUnlockEntries[medal].id == g_focusUnlockEntries[0].id + medal,
                   "medal ids run in order");
        for (int other = 0; other < medal; other++) {
            Test_Check(strcmp(name, G_BadgesMedalName(other)) != 0,
                       "no two medals share their words");
        }
    }
    static const int none[] = {INT_MIN, -1, BADGES_MEDAL_TOTAL, INT_MAX};
    for (size_t i = 0; i < COUNT_OF(none); i++) {
        Test_Check(G_BadgesMedalName(none[i]) == nullptr, "a number past the medals has no words");
    }
}

#define AMMO_ROWS(X)                                                                               \
    X(15)                                                                                          \
    X(16)                                                                                          \
    X(17)                                                                                          \
    X(18)                                                                                          \
    X(19)                                                                                          \
    X(20)                                                                                          \
    X(21)                                                                                          \
    X(22)                                                                                          \
    X(23)                                                                                          \
    X(24)                                                                                          \
    X(25)                                                                                          \
    X(26)                                                                                          \
    X(27)                                                                                          \
    X(28)                                                                                          \
    X(29)                                                                                          \
    X(30)                                                                                          \
    X(31)                                                                                          \
    X(32)                                                                                          \
    X(33)                                                                                          \
    X(34)                                                                                          \
    X(35)                                                                                          \
    X(36)                                                                                          \
    X(37)                                                                                          \
    X(38)                                                                                          \
    X(39)                                                                                          \
    X(40)                                                                                          \
    X(41)                                                                                          \
    X(42)                                                                                          \
    X(43)                                                                                          \
    X(44) X(45) X(46) X(47) X(48) X(49) X(50) X(51) X(52) X(53) X(54) X(55) X(56) X(57) X(58) X(59)
#define AMMO_DECLARE(n) extern unsigned short g_weaponAmmoSlotCapacity##n[2]
#define AMMO_EXTERN(n) AMMO_DECLARE(n);
AMMO_ROWS(AMMO_EXTERN)

static void check_ammunition_rows(void) {
#define AMMO_ADDRESS(n) g_weaponAmmoSlotCapacity##n,
    const unsigned short *rows[] = {AMMO_ROWS(AMMO_ADDRESS)};
    /* Rounds each slot class holds. Every row of one class states the same count. */
    static const unsigned short capacity[] = {200, 100, 75, 20, 20, 1, 20};

    for (size_t i = 0; i < COUNT_OF(rows); i++) {
        Test_Check(rows[i][0] < COUNT_OF(capacity), "a capacity row names a slot class");
        Test_Check(rows[i][1] == capacity[rows[i][0]], "a slot class holds one capacity");
    }
}

static void check_finite(const float *values, size_t count) {
    for (size_t i = 0; i < count; i++) {
        Test_Check(isfinite(values[i]), "a movement or view number is finite");
    }
}

static void check_movement_numbers(void) {
    const struct {
        const struct Motion *rows;
        int count;
    } tables[] = {{g_playerJumpMovementParameters, 1},  {g_playerRideMovementParameters, 2},
                  {g_playerLeapMovementParameters, 1},  {g_playerGroundMovementParameters, 1},
                  {g_playerClimbMovementParameters, 1}, {g_playerSwimMovementParameters, 1},
                  {g_playerFloatMovementParameters, 1}};

    for (size_t t = 0; t < COUNT_OF(tables); t++) {
        for (int row = 0; row < tables[t].count; row++) {
            check_finite(tables[t].rows[row].motion, 8);
            for (int i = 0; i < 6; i++) {
                Test_Check(tables[t].rows[row].motion[i] > 0.0f,
                           "a speed or acceleration is positive");
            }
        }
    }
    const float *angles[] = {g_playerAirViewAngleParameters, g_playerGroundViewAngleParameters,
                             g_playerRideViewAngleParameters, g_playerSwimViewAngleParameters,
                             g_playerFloatViewAngleParameters};
    for (size_t i = 0; i < COUNT_OF(angles); i++) {
        check_finite(angles[i], 6);
        Test_Check(angles[i][4] < angles[i][5], "the view pitches from a low to a high limit");
    }
}

int main(void) {
    check_pickup_tables();
    check_loadout_items();
    check_weapon_model_ids();
    check_arena_lists();
    check_titles_and_medals();
    check_ammunition_rows();
    check_movement_numbers();
    return 0;
}
