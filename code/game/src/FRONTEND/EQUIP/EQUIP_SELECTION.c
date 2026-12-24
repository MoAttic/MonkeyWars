/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Life of the weapon loadout state (screen 8): created for the seated players, confirmed in turn, then released.
 */
#include <string.h>

#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "MENU/MENU_MODELS.H"
#include "COMMON/SHAREDPLAYER.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/WORLD.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/EQUIP_LOADEQUIPMENTSELECTIONS.H"
#include "PORT/MENU_SEAM.H"
#include "PORT/QUICKMATCH.H"
#include "PORT/SCREEN_SWITCH.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "TYPES.H"
#include "motech/status.h"

extern struct Model *Scene_FindActorDefinition(Shared_World *, s32, s32);

/** Players the loadout page seats. */
static constexpr s32 EQUIP_PLAYERS = 4;
/** Definition class of a playable character in the world. */
static constexpr s32 EQUIP_CHARACTER_CLASS = 11;
/** Weapon slots a character definition lists. */
static constexpr s32 EQUIP_CHARACTER_SLOTS = 8;
/** The place of the cursor past the item columns, on OK. */
static constexpr s32 EQUIP_COLUMN_OK = 5;

extern void Equip_SelectEquipmentColumn(s32 player, s32 column);

/**
 * Tells whether a character keeps its own weapons and turns no column.
 * @param character Character number.
 * @return True for the three characters with a fixed loadout.
 */
static bool equip_is_fixed(s32 character) {
    return character == 14 || character == 17 || character == 18;
}

/**
 * Finds the page a play mode opens after the loadouts.
 * @param mode Play mode of the game settings.
 * @return Screen owner, or -1 for a mode that has no loadout page.
 */
static int equip_next_page(u8 mode) {
    switch (mode) {
    case 0:
        return 20; /* scenario and arena */
    case 2:
        return 15; /* trial options */
    case 3:
        return 10; /* trial catalog */
    default:
        return -1;
    }
}

/**
 * Gives a seated player the weapons of the character, each at the level of its slot, and shows them in the panel.
 * @param player Player slot 0 to 3.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when the world lacks the character.
 */
static int equip_seat(s32 player) {
    Shared_PlayerSettingsRecord *record = &g_gameSettings.playerSettings[player];
    EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[player];
    const struct Model *model = Scene_FindActorDefinition(&g_world, EQUIP_CHARACTER_CLASS, record->character);

    if (model == nullptr) {
        return MOTECH_ERR_NOT_FOUND;
    }
    memset(record->weapons, 0, sizeof record->weapons);
    memset(record->loadout, 0, sizeof record->loadout);
    for (s32 slot = 0; slot < EQUIP_CHARACTER_SLOTS; slot++) {
        const s32 weapon = Weapon_IndexOfModelId(model->slots[slot]);
        if (weapon >= 0) {
            record->weapons[weapon] = 1;
            record->loadout[weapon] = (u8)slot;
        }
    }
    panel->mode = equip_is_fixed(record->character) ? EQUIP_MODE_FIXED : EQUIP_MODE_FREE;
    panel->state = EQUIP_PANEL_CHOOSING;
    Equip_LoadEquipmentSelections(player);
    Menu_PlaceLoadoutItem((struct MenuModelItem *)g_equipmentAndResultsScreen->badges[player], player);
    Equip_SelectEquipmentColumn(player, panel->mode == EQUIP_MODE_FIXED ? EQUIP_COLUMN_OK : 0);
    return Menu_LoadLoadoutPreview(&panel->preview, record->character, player);
}

/** Releases the loadout state. */
void Equip_EndSelection(void) {
    if (g_equipmentAndResultsScreen != nullptr) {
        Cache_FreeMemory(g_equipmentAndResultsScreen);
        g_equipmentAndResultsScreen = nullptr;
    }
    G_FrontendSetModeOne(2);
}

/**
 * Creates the loadout state of the players the match roster seats, each starting from the weapons of the character.
 * @return MOTECH_OK, MOTECH_ERR_NOMEM or MOTECH_ERR_NOT_FOUND.
 */
int Equip_BeginSelection(void) {
    Equip_EndSelection();
    g_equipmentAndResultsScreen = Cache_AllocateMemory((s32)sizeof(EquipmentScreen));
    if (g_equipmentAndResultsScreen == nullptr) {
        return MOTECH_ERR_NOMEM;
    }
    memset(g_equipmentAndResultsScreen, 0, sizeof *g_equipmentAndResultsScreen);
    for (s32 player = 0; player < EQUIP_PLAYERS; player++) {
        if (g_gameSettings.playerSettings[player].enabled != 1) {
            continue;
        }
        const int status = equip_seat(player);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "weapon loadout: the world has no character %d for player %d\n",
                          (int)g_gameSettings.playerSettings[player].character, (int)player + 1);
            Equip_EndSelection();
            return status;
        }
    }
    G_FrontendSetModeOne(1);
    return MOTECH_OK;
}

/**
 * Finds the player whose turn it is to choose a loadout.
 * @return The first player still choosing, or -1.
 */
s32 Equip_ChoosingPlayer(void) {
    for (s32 player = 0; g_equipmentAndResultsScreen != nullptr && player < EQUIP_PLAYERS; player++) {
        if (g_equipmentAndResultsScreen->panels[player].state == EQUIP_PANEL_CHOOSING) {
            return player;
        }
    }
    return -1;
}

/**
 * Confirms a player's loadout. The last confirm writes every loadout to the match and opens the page that follows.
 * @param player Player slot 0 to 3.
 * @return MOTECH_OK or MOTECH_ERR_INVALID.
 */
int Equip_ConfirmSelection(s32 player) {
    const int next = equip_next_page(g_gameSettings.controllerMode);

    if (g_equipmentAndResultsScreen == nullptr || next < 0 || player < 0 || player >= EQUIP_PLAYERS ||
        g_equipmentAndResultsScreen->panels[player].state != EQUIP_PANEL_CHOOSING) {
        return MOTECH_ERR_INVALID;
    }
    g_equipmentAndResultsScreen->panels[player].state = EQUIP_PANEL_CONFIRMED;
    if (Equip_ChoosingPlayer() >= 0) {
        return MOTECH_OK;
    }
    Equip_ApplySelectedPlayerLoadouts();
    Equip_EndSelection();
    G_ScreenSwitch(next);
    return MOTECH_OK;
}

/**
 * Takes back the loadout confirmed last.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND.
 */
int Equip_ReopenSelection(void) {
    for (s32 player = EQUIP_PLAYERS - 1; g_equipmentAndResultsScreen != nullptr && player >= 0; player--) {
        if (g_equipmentAndResultsScreen->panels[player].state == EQUIP_PANEL_CONFIRMED) {
            g_equipmentAndResultsScreen->panels[player].state = EQUIP_PANEL_CHOOSING;
            return MOTECH_OK;
        }
    }
    return MOTECH_ERR_NOT_FOUND;
}
