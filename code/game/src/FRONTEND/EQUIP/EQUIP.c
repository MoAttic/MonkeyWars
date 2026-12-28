/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Choices the loadout page starts from and the loadouts it writes back into the match.
 */
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/EQUIP_LOADEQUIPMENTSELECTIONS.H"
#include "TYPES.H"

/** Players the loadout page seats and the weapons a player record holds. */
enum { LOAD_PLAYERS = 4, LOAD_WEAPONS = 22 };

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
 * group takes no more items than it has columns.
 * @param player Player slot 0 to 3.
 */
void Equip_LoadEquipmentSelections(s32 player) {
    if (g_equipmentAndResultsScreen == nullptr || player < 0 || player >= LOAD_PLAYERS) {
        return;
    }
    EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[player];
    if (panel->mode == EQUIP_MODE_FIXED) {
        return;
    }
    const bool shortRack = panel->mode == LOAD_MODE_SHORT;
    const int step = shortRack ? 1 : 2;
    const int lastColumn = shortRack ? 2 : 4;
    const LoadGroup groups[3] = {
        {g_loadoutColumnOneItems, 4, 0, step},
        {g_loadoutColumnFourItems, 3, lastColumn, 1},
        {g_loadoutWeaponItems, 8, step, step},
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

/** Level the item of each column of the free rack takes. Level 1 is in hand when a match starts. */
static const u8 k_columnLevels[EQUIP_ITEM_COLUMNS] = {1, 2, 5, 6, 4};

/** One item table of the free rack. */
typedef struct LoadTable {
    const EquipEntry *items;
    s32 count;
} LoadTable;

enum { LOAD_TABLE_MAIN, LOAD_TABLE_WEAPON, LOAD_TABLE_FOURTH, LOAD_TABLES };

static const LoadTable k_tables[LOAD_TABLES] = {
    [LOAD_TABLE_MAIN] = {g_loadoutColumnOneItems, sizeof g_loadoutColumnOneItems / sizeof g_loadoutColumnOneItems[0]},
    [LOAD_TABLE_WEAPON] = {g_loadoutWeaponItems, sizeof g_loadoutWeaponItems / sizeof g_loadoutWeaponItems[0]},
    [LOAD_TABLE_FOURTH] = {g_loadoutColumnFourItems,
                           sizeof g_loadoutColumnFourItems / sizeof g_loadoutColumnFourItems[0]},
};

static_assert((sizeof g_loadoutColumnOneItems + sizeof g_loadoutWeaponItems + sizeof g_loadoutColumnFourItems) /
                      sizeof(EquipEntry) ==
                  EQUIP_ITEMS,
              "the three tables hold every item of the loadout page");

/** Table each column of the free rack chooses from. */
static const u8 k_columnTables[EQUIP_ITEM_COLUMNS] = {LOAD_TABLE_MAIN, LOAD_TABLE_MAIN, LOAD_TABLE_WEAPON,
                                                      LOAD_TABLE_WEAPON, LOAD_TABLE_FOURTH};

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

/** Leaves a seat the first weapon alone, at level 0. */
static void disarm(Shared_PlayerSettingsRecord *record) {
    for (int weapon = 0; weapon < LOAD_WEAPONS; weapon++) {
        record->weapons[weapon] = 0;
        record->loadout[weapon] = 0;
    }
    record->weapons[0] = 1;
    record->drawnRack = 0;
}

/** Gives a seat the item of a table at the level of a column. An entry outside the table adds nothing. */
static void own_item(Shared_PlayerSettingsRecord *record, const LoadTable *table, s32 entry, s32 column) {
    if (entry < 0 || entry >= table->count) {
        return;
    }
    const s32 kind = table->items[entry].kind;
    if (kind > 0 && kind < LOAD_WEAPONS) {
        record->weapons[kind] = 1;
        record->loadout[kind] = k_columnLevels[column];
    }
}

void Equip_ArmRecord(Shared_PlayerSettingsRecord *record, const s32 values[EQUIP_ITEM_COLUMNS]) {
    disarm(record);
    for (s32 column = 0; column < EQUIP_ITEM_COLUMNS; column++) {
        own_item(record, &k_tables[k_columnTables[column]], values[column], column);
    }
}

void Equip_ArmDrawn(Shared_PlayerSettingsRecord *record, const s32 items[EQUIP_ITEM_COLUMNS]) {
    disarm(record);
    record->drawnRack = 1;
    for (s32 column = 0; column < EQUIP_ITEM_COLUMNS; column++) {
        s32 entry = items[column];
        s32 table = 0;
        while (table < LOAD_TABLES - 1 && entry >= k_tables[table].count) {
            entry -= k_tables[table].count;
            table++;
        }
        own_item(record, &k_tables[table], entry, column);
    }
}

/** Gives every seated player whose panel turns freely the weapons of its rack. */
void Equip_ApplySelectedPlayerLoadouts(void) {
    if (g_equipmentAndResultsScreen == nullptr) {
        return;
    }
    for (int player = 0; player < LOAD_PLAYERS; player++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[player];
        const EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[player];
        if (record->enabled == 1 && panel->mode == EQUIP_MODE_FREE) {
            Equip_ArmRecord(record, panel->values);
        }
    }
}
