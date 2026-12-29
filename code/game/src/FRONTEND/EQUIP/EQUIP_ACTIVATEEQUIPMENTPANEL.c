/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Cursor and item choice of one player's rack on the loadout page.
 */
#include <stdint.h>

#include "COMMON/PLAYERPROFILES.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/EQUIP_ACTIVATEEQUIPMENTPANEL.H"
#include "PORT/GAME_OPTIONS.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "TYPES.H"

extern s32 Player_HasProfileUnlockFlag(u8 *profileBytes, s32 unlockIndex);

extern void Model_SetPreviewModel(void *, s32);

/** Players the loadout page seats and the column values of a rack. */
enum { RACK_PLAYERS = 4, RACK_COLUMNS = 6 };

/** The panel mode of the three column rack. The free mode has five columns. */
enum { RACK_MODE_SHORT = 1 };

/** The item a profile must unlock, and the game flag that opens it to every profile. */
enum { RACK_LOCKED_ITEM = 15, RACK_UNLOCK_FLAG = 15 };
static constexpr u32 RACK_ALL_ITEMS_FLAG = 0x10000000u;

/**
 * Reads the panel of a player.
 * @param player Player slot.
 * @return The panel, or nullptr when the page is closed or the slot is no player.
 */
static EquipmentPanel *rack_panel(s32 player) {
    if (g_equipmentAndResultsScreen == nullptr || player < 0 || player >= RACK_PLAYERS) {
        return nullptr;
    }
    return &g_equipmentAndResultsScreen->panels[player];
}

/**
 * Puts a player's column cursor on a column and shows that column's current choice.
 * @param player Player slot.
 * @param column Column to select, 0 to 5. Another value or slot changes nothing.
 */
void Equip_SelectEquipmentColumn(s32 player, s32 column) {
    EquipmentPanel *panel = rack_panel(player);

    if (panel == nullptr || column < 0 || column >= RACK_COLUMNS) {
        return;
    }
    panel->selection = column;
    Equip_ShowEquipChoice(player, column, panel->values[column]);
}

/**
 * Tells whether a weapon of the rack is closed to a player.
 * @param player Player slot.
 * @param value Index of the weapon in its column.
 * @return True until the profile, the game flag or Unlock All Weapons opens it.
 */
static bool weapon_locked(s32 player, s32 value) {
    if (g_loadoutWeaponItems[value].kind != RACK_LOCKED_ITEM) {
        return false;
    }
    const bool all = ((u32)g_gameSettings.flags & RACK_ALL_ITEMS_FLAG) || G_OptionToggle("g_unlockAllWeapons");
    return !all && !Player_HasProfileUnlockFlag((u8 *)&g_localPlayerProfiles[player], RACK_UNLOCK_FLAG);
}

/**
 * Tells whether an item is shut for a player: a weapon a run has not found, or outside a run the locked weapon.
 * @param player Player slot.
 * @param category Equipment column.
 * @param value Index of the item in its column.
 * @return True for one the player may not take.
 */
static bool item_shut(s32 player, s32 category, s32 value) {
    if (g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH) {
        return !TrialsFlow_WeaponOpen(player, Equip_ColumnItem(category, value)->kind);
    }
    const bool weapon = category == 2 || category == 3;
    return weapon && weapon_locked(player, value);
}

/**
 * Turns the item of the column under a player's cursor to the next one that no paired column holds and that the player may
 * take.
 * @param player Player slot.
 * @param step Below zero turns back, any other value turns forward.
 */
void Equip_CycleEquipmentChoice(s32 player, s32 step) {
    EquipmentPanel *panel = rack_panel(player);

    if (panel == nullptr || panel->mode != EQUIP_MODE_FREE) {
        return;
    }
    const s32 category = panel->selection;
    s32 count;
    s32 low;
    s32 high;
    switch (category) {
    case 0:
    case 1:
        count = 4;
        low = 0;
        high = 1;
        break;
    case 2:
    case 3:
        count = 8;
        low = 2;
        high = 3;
        break;
    case 4:
        count = 3;
        low = 4;
        high = 4;
        break;
    default:
        return;
    }
    const s32 turn = step < 0 ? -1 : 1;
    s32 value = panel->values[category];
    if (value < 0 || value >= count) {
        value = turn > 0 ? -1 : 0; /* a free slot turns to the first item, or back to the last */
    }
    /* Each pass looks at the next entry, so one lap sees them all. */
    for (s32 tries = 0; tries < count; tries++) {
        value = (value + turn + count) % count;
        bool taken = false;
        for (s32 i = low; i <= high; i++) {
            taken = taken || panel->values[i] == value;
        }
        if (!taken && !item_shut(player, category, value)) {
            Equip_ShowEquipChoice(player, category, value);
            panel->values[category] = value;
            return;
        }
    }
}

/**
 * Shows the badge model of a player's chosen equipment. The scene owns the labels.
 * @param player Player slot.
 * @param category Equipment column.
 * @param choice Index of the chosen entry in the column table. An index outside the table shows no badge.
 */
void Equip_ShowEquipChoice(s32 player, s32 category, s32 choice) {
    const EquipmentPanel *panel = rack_panel(player);
    const EquipEntry *table = nullptr;
    s32 count = 0;

    if (panel == nullptr || panel->mode == EQUIP_MODE_FIXED) {
        return;
    }
    /* The three column rack shows columns 0, 2 and 4 of the free one. */
    const bool inRack = category >= 0 && category < RACK_COLUMNS;
    s32 column = -1;
    if (inRack)
        column = panel->mode == RACK_MODE_SHORT ? category * 2 : category;
    if (column == 0 || column == 1) {
        table = g_loadoutColumnOneItems;
        count = 4;
    } else if (column == 2 || column == 3) {
        table = g_loadoutWeaponItems;
        count = 8;
    } else if (column == 4) {
        table = g_loadoutColumnFourItems;
        count = 3;
    }
    const s32 resource = table != nullptr && choice >= 0 && choice < count ? table[choice].resource : 0;
    Model_SetPreviewModel(g_equipmentAndResultsScreen->badges[player], resource);
}
