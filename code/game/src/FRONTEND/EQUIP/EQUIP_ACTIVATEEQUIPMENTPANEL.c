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

/** The panel mode of the three column rack. The free mode has every column. */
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
    if (g_equipmentAndResultsScreen == nullptr || player < 0 || player >= SELECT_HANDS) {
        return nullptr;
    }
    return &g_equipmentAndResultsScreen->panels[player];
}

/**
 * Puts a player's column cursor on a column and shows that column's current choice. OK, the place past the columns, shows none.
 * @param player Player slot.
 * @param column Column to select, 0 to EQUIP_ITEM_COLUMNS. Another value or slot changes nothing.
 */
void Equip_SelectEquipmentColumn(s32 player, s32 column) {
    EquipmentPanel *panel = rack_panel(player);

    if (panel == nullptr || column < 0 || column > EQUIP_ITEM_COLUMNS) {
        return;
    }
    panel->selection = column;
    Equip_ShowEquipChoice(player, column, column < EQUIP_ITEM_COLUMNS ? panel->values[column] : -1);
}

/**
 * Tells whether a weapon of the rack is closed to a player.
 * @param player Player slot.
 * @param category Equipment column.
 * @param value Index of the entry in its column.
 * @return True for a locked weapon until the profile, the game flag or Unlock All Weapons opens it.
 */
static bool weapon_locked(s32 player, s32 category, s32 value) {
    EquipItem item;
    if (!Equip_ItemAt(category, value, &item) || item.weapon != RACK_LOCKED_ITEM) {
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
        EquipItem item;
        return !Equip_ItemAt(category, value, &item) || !TrialsFlow_WeaponOpen(player, item.weapon);
    }
    return weapon_locked(player, category, value);
}

/**
 * Finds the column that turns through the same list as a column. The first two guns share one and the next two another.
 * @param column The column.
 * @return The other column of the pair, or the column itself when it has a list of its own.
 */
static s32 paired_column(s32 column) {
    const s32 gun = column - EQUIP_FIRST_GUN;
    if (gun < 0 || gun >= EQUIP_GUN_COLUMNS - 1) {
        return column;
    }
    return gun % 2 == 0 ? column + 1 : column - 1;
}

/**
 * Finds the item a column turns to: the next one that no paired column holds and that the player may take.
 * @param player Player slot.
 * @param category Equipment column. OK has no item.
 * @param step Below zero looks back, any other value looks forward.
 * @return The index of the item in its column, or -1 when there is no other one.
 */
static s32 next_item(s32 player, s32 category, s32 step) {
    const EquipmentPanel *panel = rack_panel(player);
    const s32 count = Equip_ItemCount(category);

    if (panel == nullptr || panel->mode != EQUIP_MODE_FREE || count == 0) {
        return -1;
    }
    const s32 pair = paired_column(category);
    const s32 turn = step < 0 ? -1 : 1;
    s32 value = panel->values[category];
    if (value < 0 || value >= count) {
        value = turn > 0 ? -1 : 0; /* a free slot turns to the first item, or back to the last */
    }
    /* Each pass looks at the next entry, so one lap sees them all. */
    for (s32 tries = 0; tries < count; tries++) {
        value = (value + turn + count) % count;
        const bool taken = panel->values[category] == value || panel->values[pair] == value;
        if (!taken && !item_shut(player, category, value)) {
            return value;
        }
    }
    return -1;
}

bool Equip_ColumnTurns(s32 player, s32 column) {
    return next_item(player, column, 1) >= 0;
}

/**
 * Turns the item of the column under a player's cursor to the next one that no paired column holds and that the player may
 * take. With none of those the column stays as it is, and an empty one stays empty.
 * @param player Player slot.
 * @param step Below zero turns back, any other value turns forward.
 */
void Equip_CycleEquipmentChoice(s32 player, s32 step) {
    EquipmentPanel *panel = rack_panel(player);

    if (panel == nullptr) {
        return;
    }
    const s32 category = panel->selection;
    const s32 value = next_item(player, category, step);
    if (value >= 0) {
        Equip_ShowEquipChoice(player, category, value);
        panel->values[category] = value;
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
    EquipItem item = {0};

    if (panel == nullptr) {
        return;
    }
    if (panel->mode == EQUIP_MODE_FIXED) {
        /* A fixed kit shows its own weapon whatever slot the cursor is on. */
        if (Equip_FixedItem(player, &item)) {
            Model_SetPreviewModel(g_equipmentAndResultsScreen->badges[player], item.resource);
        }
        return;
    }
    /* The three column rack shows the first, the third and the fifth gun of the free one. */
    const bool inRack = category >= 0 && category < EQUIP_ITEM_COLUMNS;
    s32 column = -1;
    if (inRack)
        column = panel->mode == RACK_MODE_SHORT ? EQUIP_FIRST_GUN + category * 2 : category;
    (void)Equip_ItemAt(column, choice, &item);
    Model_SetPreviewModel(g_equipmentAndResultsScreen->badges[player], item.resource);
}
