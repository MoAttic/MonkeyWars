/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Choices the loadout page starts from and the loadouts it writes back into the match.
 */
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/EQUIP_LOADEQUIPMENTSELECTIONS.H"
#include "TYPES.H"

/** Players the loadout page seats, the item columns of a rack and the weapons a player record holds. */
enum { LOAD_PLAYERS = 4, LOAD_COLUMNS = 6, LOAD_WEAPONS = 22 };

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

/**
 * Names the table a column of the free rack chooses from and the level its item takes.
 * @param column Column 0 to 5.
 * @param count Receives the entries of the table.
 * @param level Receives the level.
 * @return The table, or nullptr for a column with no item.
 */
static const EquipEntry *load_column(s32 column, s32 *count, u8 *level) {
    switch (column) {
    case 0:
    case 1:
        *count = 4;
        *level = (u8)(column + 1);
        return g_loadoutColumnOneItems;
    case 2:
    case 3:
        *count = 8;
        *level = (u8)(column + 3);
        return g_loadoutWeaponItems;
    case 4:
        *count = 3;
        *level = 4;
        return g_loadoutColumnFourItems;
    default:
        return nullptr;
    }
}

/**
 * Rebuilds the loadout of every seated player whose panel turns freely: only the chosen items are owned, each at the level
 * of its column, and item 0 at level 0. A column value that names no entry of its table adds nothing.
 */
void Equip_ApplySelectedPlayerLoadouts(void) {
    if (g_equipmentAndResultsScreen == nullptr) {
        return;
    }
    for (int player = 0; player < LOAD_PLAYERS; player++) {
        Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[player];
        const EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[player];
        if (record->enabled != 1 || panel->mode != EQUIP_MODE_FREE) {
            continue;
        }
        for (int weapon = 0; weapon < LOAD_WEAPONS; weapon++) {
            record->weapons[weapon] = 0;
            record->loadout[weapon] = 0;
        }
        for (s32 column = 0; column < LOAD_COLUMNS; column++) {
            s32 count = 0;
            u8 level = 0;
            const EquipEntry *table = load_column(column, &count, &level);
            const s32 value = panel->values[column];
            if (table == nullptr || value < 0 || value >= count) {
                continue;
            }
            const s32 kind = table[value].kind;
            if (kind >= 0 && kind < LOAD_WEAPONS) {
                record->weapons[kind] = 1;
                record->loadout[kind] = level;
            }
        }
        record->weapons[0] = 1;
        record->loadout[0] = 0;
    }
}
