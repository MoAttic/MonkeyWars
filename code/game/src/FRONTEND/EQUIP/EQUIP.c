/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Choices the loadout page starts from and the loadouts it writes back into the match.
 */
#include <string.h>

#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/EQUIP_LOADEQUIPMENTSELECTIONS.H"
#include "PORT/QUICKMATCH.H"
#include "TYPES.H"
#include "assets/pack_arsenal.h"
#include "ui/weapon_icon.h"

/** The weapons a player record holds. */
enum { LOAD_WEAPONS = 22 };

/** The panel mode of the three column rack. The free mode has five columns. */
enum { LOAD_MODE_SHORT = 1 };

/** One item table and the value slots of the rack its owned items fill. */
typedef struct LoadGroup {
    const EquipEntry *items;
    s32 count;
    s32 slot;
    s32 room;
} LoadGroup;

/**
 * Fills a player's column values from the items the player owns: each owned item takes the next slot of its group, and a
 * group takes no more items than it has columns. The melee column of the free rack keeps its value.
 * @param player Player slot below SELECT_HANDS.
 */
void Equip_LoadEquipmentSelections(s32 player) {
    if (g_equipmentAndResultsScreen == nullptr || player < 0 || player >= SELECT_HANDS) {
        return;
    }
    EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[player];
    if (panel->mode == EQUIP_MODE_FIXED) {
        return;
    }
    const bool shortRack = panel->mode == LOAD_MODE_SHORT;
    const int step = shortRack ? 1 : 2;
    /* the short rack has no melee column before its guns */
    const int first = shortRack ? 0 : EQUIP_FIRST_GUN;
    const LoadGroup groups[3] = {
        {g_loadoutColumnOneItems, 4, first, step},
        {g_loadoutColumnFourItems, 3, first + 2 * step, 1},
        {g_loadoutWeaponItems, 8, first + step, step},
    };
    const u8 *owned = g_gameSettings.playerSettings[player].weapons;

    for (int group = 0; group < 3; group++) {
        s32 taken = 0;
        for (s32 i = 0; i < groups[group].count && taken < groups[group].room; i++) {
            const s32 kind = groups[group].items[i].kind;
            if (kind >= 0 && kind < LOAD_WEAPONS && owned[kind] == 1) {
                panel->values[groups[group].slot + taken] = i;
                taken++;
            }
        }
    }
}

/** Level the item of each column of the free rack takes. Level 1 is in hand when a match starts, and level 0 is the melee weapon. */
static const u8 k_columnLevels[EQUIP_ITEM_COLUMNS] = {0, 1, 2, 5, 6, 4};
static_assert(sizeof((EquipmentPanel *)0)->values == EQUIP_ITEM_COLUMNS * sizeof(s32), "a panel has a value for every column");

/** The melee weapon of the cartridge that every fighter may carry. It turns as the model of its reward, as the guns do. */
static const EquipEntry k_meleeItems[] = {{WEAPON_ICON_WARHAMMER, 5034, WEAPON_MELEE_WARHAMMER, "WARHAMMER"}};

/** One item table of the free rack. */
typedef struct LoadTable {
    const EquipEntry *items;
    s32 count;
} LoadTable;

enum { LOAD_TABLE_MAIN, LOAD_TABLE_WEAPON, LOAD_TABLE_FOURTH, LOAD_TABLE_MELEE, LOAD_TABLES };
/** The tables of guns, which a drawn rack is dealt from, stand before the melee table. */
enum { LOAD_GUN_TABLES = LOAD_TABLE_MELEE };

static const LoadTable k_tables[LOAD_TABLES] = {
    [LOAD_TABLE_MAIN] = {g_loadoutColumnOneItems, sizeof g_loadoutColumnOneItems / sizeof g_loadoutColumnOneItems[0]},
    [LOAD_TABLE_WEAPON] = {g_loadoutWeaponItems, sizeof g_loadoutWeaponItems / sizeof g_loadoutWeaponItems[0]},
    [LOAD_TABLE_FOURTH] = {g_loadoutColumnFourItems,
                           sizeof g_loadoutColumnFourItems / sizeof g_loadoutColumnFourItems[0]},
    [LOAD_TABLE_MELEE] = {k_meleeItems, sizeof k_meleeItems / sizeof k_meleeItems[0]},
};

static_assert((sizeof g_loadoutColumnOneItems + sizeof g_loadoutWeaponItems + sizeof g_loadoutColumnFourItems) /
                      sizeof(EquipEntry) ==
                  EQUIP_ITEMS,
              "the three tables hold every gun of the loadout page");

/** Table each column of the free rack chooses from. */
static const u8 k_columnTables[EQUIP_ITEM_COLUMNS] = {LOAD_TABLE_MELEE,  LOAD_TABLE_MAIN,   LOAD_TABLE_MAIN,
                                                      LOAD_TABLE_WEAPON, LOAD_TABLE_WEAPON, LOAD_TABLE_FOURTH};

const EquipEntry *Equip_ColumnItem(s32 column, s32 entry) {
    const LoadTable *table = &k_tables[k_columnTables[column]];
    return entry >= 0 && entry < table->count ? &table->items[entry] : nullptr;
}

s32 Equip_ColumnEntry(s32 column, s32 weapon) {
    const LoadTable *table = &k_tables[k_columnTables[column]];
    for (s32 i = 0; i < table->count; i++) {
        if (table->items[i].kind == weapon) {
            return i;
        }
    }
    return -1;
}

/** The keys of the pack weapons that join each table. The tables of guns hold one ammunition store of the game each. */
static const Pack_Keys k_tableKeys[LOAD_TABLES] = {
    [LOAD_TABLE_MAIN] = PACK_KEYS_BULLETS, [LOAD_TABLE_WEAPON] = PACK_KEYS_ENERGY, [LOAD_TABLE_FOURTH] = PACK_KEYS_EXPLOSIVES,
    [LOAD_TABLE_MELEE] = PACK_KEYS_MELEE};

/** Counts the open pack weapons that join a table. */
static s32 open_weapons(s32 table) {
    return (s32)Pack_ArsenalOpenCount(k_tableKeys[table]);
}

s32 Equip_ItemCount(s32 column) {
    if (column < 0 || column >= EQUIP_ITEM_COLUMNS) {
        return 0;
    }
    const s32 table = k_columnTables[column];
    return k_tables[table].count + open_weapons(table);
}

bool Equip_ItemAt(s32 column, s32 value, EquipItem *item) {
    if (column < 0 || column >= EQUIP_ITEM_COLUMNS || value < 0) {
        return false;
    }
    const LoadTable *table = &k_tables[k_columnTables[column]];
    if (value < table->count) {
        const EquipEntry *entry = &table->items[value];
        *item = (EquipItem){entry->item, entry->resource, entry->kind, entry->label};
        return true;
    }
    const s32 number = Pack_ArsenalOpen(k_tableKeys[k_columnTables[column]], (size_t)(value - table->count));
    if (number < 0) {
        return false;
    }
    *item = (EquipItem){Pack_ArsenalPictureOf(number, PACK_PICTURE_ICON), 0, number, Pack_ArsenalByNumber(number)->title};
    return true;
}

/** The turning models of the melee weapons of the fixed kits, which no table of the rack holds: the jump claw and the acid spit
 * of the menu archive. */
static const EquipItem k_fixedMelee[] = {
    {0, 5008, WEAPON_MELEE_RAPTOR_CLAW, "RAPTOR CLAW"},
    {0, 5010, WEAPON_MELEE_MITE_BITE, "MITE BITE"},
};

/**
 * Finds the turning model and the name of a weapon of a fixed kit.
 * @param weapon Weapon flag index.
 * @param item Receives them.
 * @return False for a weapon the loadout page cannot show.
 */
static bool fixed_item(s32 weapon, EquipItem *item) {
    for (size_t i = 0; i < sizeof k_fixedMelee / sizeof k_fixedMelee[0]; i++) {
        if (k_fixedMelee[i].weapon == weapon) {
            *item = k_fixedMelee[i];
            return true;
        }
    }
    for (s32 table = 0; table < LOAD_TABLES; table++) {
        for (s32 entry = 0; entry < k_tables[table].count; entry++) {
            const EquipEntry *found = &k_tables[table].items[entry];
            if (found->kind == weapon) {
                *item = (EquipItem){0, found->resource, found->kind, found->label};
                return true;
            }
        }
    }
    return false;
}

bool Equip_FixedItem(s32 player, EquipItem *item) {
    if (player < 0 || player >= SELECT_HANDS) {
        return false;
    }
    const Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[player];
    const s32 built_in = Weapon_BuiltIn(record->character);
    if (built_in != WEAPON_NOT_BUILT_IN) {
        return fixed_item(built_in, item);
    }
    /* Every fighter carries the Warhammer, so the kit is the first weapon past it. */
    for (s32 weapon = WEAPON_MELEE_WARHAMMER + 1; weapon < LOAD_WEAPONS; weapon++) {
        if (record->weapons[weapon] == 1 && fixed_item(weapon, item)) {
            return true;
        }
    }
    return false;
}

s32 Equip_PackWeaponShown(s32 player) {
    if (g_equipmentAndResultsScreen == nullptr || player < 0 || player >= SELECT_HANDS) {
        return -1;
    }
    const EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[player];
    const bool turns = panel->mode == EQUIP_MODE_FREE && panel->selection >= 0 && panel->selection < EQUIP_ITEM_COLUMNS;
    EquipItem item;
    if (!turns || !Equip_ItemAt(panel->selection, panel->values[panel->selection], &item)) {
        return -1;
    }
    return item.weapon >= PACK_WEAPON_FIRST ? item.weapon : -1;
}

int Equip_PackWeapons(void) {
    int count = 0;
    for (s32 table = 0; table < LOAD_TABLES; table++) {
        count += open_weapons(table);
    }
    return count;
}

/** Leaves a seat the first weapon alone, at level 0. */
static void disarm(Shared_PlayerSettingsRecord *record) {
    for (int weapon = 0; weapon < LOAD_WEAPONS; weapon++) {
        record->weapons[weapon] = 0;
        record->loadout[weapon] = 0;
    }
    memset(record->packWeapons, 0, sizeof record->packWeapons);
    record->weapons[0] = 1;
    record->drawnRack = 0;
}

/** Gives a seat a weapon at the level of a column. A pack weapon of level 0 takes the place of the Warhammer. A number that is no
 * weapon of a loadout adds nothing. */
static void own_weapon(Shared_PlayerSettingsRecord *record, s32 weapon, s32 column) {
    if (weapon > 0 && weapon < LOAD_WEAPONS) {
        record->weapons[weapon] = 1;
        record->loadout[weapon] = k_columnLevels[column];
    } else if (weapon >= PACK_WEAPON_FIRST) {
        record->packWeapons[k_columnLevels[column]] = (s16)weapon;
        if (column == EQUIP_MELEE_COLUMN) {
            record->weapons[WEAPON_MELEE_WARHAMMER] = 0;
        }
    }
}

/** The weapon at a place counted through the tables of guns and then through the open pack weapons of every column. */
static s32 drawn_weapon(s32 place) {
    if (place < 0) {
        return -1;
    }
    for (s32 table = 0; table < LOAD_GUN_TABLES; table++) {
        if (place < k_tables[table].count) {
            return k_tables[table].items[place].kind;
        }
        place -= k_tables[table].count;
    }
    for (s32 table = 0; table < LOAD_TABLES; table++) {
        const s32 open = open_weapons(table);
        if (place < open) {
            return Pack_ArsenalOpen(k_tableKeys[table], (size_t)place);
        }
        place -= open;
    }
    return -1;
}

void Equip_ArmRecord(Shared_PlayerSettingsRecord *record, const s32 values[EQUIP_ITEM_COLUMNS]) {
    disarm(record);
    for (s32 column = 0; column < EQUIP_ITEM_COLUMNS; column++) {
        EquipItem item;
        if (Equip_ItemAt(column, values[column], &item)) {
            own_weapon(record, item.weapon, column);
        }
    }
}

void Equip_ArmDrawn(Shared_PlayerSettingsRecord *record, const s32 items[EQUIP_GUN_COLUMNS]) {
    disarm(record);
    record->drawnRack = 1;
    for (s32 gun = 0; gun < EQUIP_GUN_COLUMNS; gun++) {
        own_weapon(record, drawn_weapon(items[gun]), EQUIP_FIRST_GUN + gun);
    }
}

/** Gives every seated player whose panel turns freely the weapons of its rack. */
void Equip_ApplySelectedPlayerLoadouts(void) {
    if (g_equipmentAndResultsScreen == nullptr) {
        return;
    }
    for (int player = 0; player < SELECT_HANDS; player++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[player];
        const EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[player];
        if (record->enabled == 1 && panel->mode == EQUIP_MODE_FREE) {
            Equip_ArmRecord(record, panel->values);
        }
    }
}
