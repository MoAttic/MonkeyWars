/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Life of the weapon loadout state (screen 8): created for the seated players, confirmed by each, then released.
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
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/MENU_SEAM.H"
#include "assets/pack_cast.h"
#include "PORT/QUICKMATCH.H"
#include "PORT/SCREEN_SWITCH.H"
#include "SCENE/CACHE_FREEMEMORY.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "TYPES.H"
#include "motech/status.h"
#include "ui/preview_blink.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"

extern struct Model *Scene_FindActorDefinition(Shared_World *, s32, s32);

/** Definition class of a playable character in the world. */
static constexpr s32 EQUIP_CHARACTER_CLASS = 11;
/** Weapon slots a character definition lists. */
static constexpr s32 EQUIP_CHARACTER_SLOTS = 8;
/** The place of the cursor past the item columns, on OK. */
static constexpr s32 EQUIP_COLUMN_OK = EQUIP_ITEM_COLUMNS;

extern void Equip_SelectEquipmentColumn(s32 player, s32 column);

/** The page of the play mode of a match, whose options follow the loadouts. */
static constexpr int EQUIP_NEXT_OPTIONS = 21;

/**
 * Finds the page a play mode opens after the loadouts.
 * @param mode Play mode of the game settings.
 * @return Screen owner, or -1 for a mode that has no loadout page.
 */
static int equip_next_page(u8 mode) {
    switch (mode) {
    case 0:
        return EQUIP_NEXT_OPTIONS;
    case 2:
        return 15; /* trial options */
    case 3:
        return 10; /* trial catalog */
    default:
        return -1;
    }
}

/**
 * Fills the columns of a panel with what a visit starts from: the weapons of the character, and in a Trials run the rack the run
 * carries.
 * @param player Player slot below SELECT_HANDS.
 */
static void seed_rack(s32 player) {
    EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[player];
    memset(panel->values, 0, sizeof panel->values);
    if (g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH) {
        TrialsFlow_ReadRack(player, panel->values);
    } else {
        Equip_LoadEquipmentSelections(player);
    }
}

/**
 * Gives a seated player the weapons of the character, each at the level of its slot, and shows them in the panel.
 * @param player Player slot below SELECT_HANDS.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND when the world lacks the character or a fixed kit has no weapon.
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
    memset(record->packWeapons, 0, sizeof record->packWeapons);
    record->drawnRack = 0;
    for (s32 slot = 0; slot < EQUIP_CHARACTER_SLOTS; slot++) {
        const s32 weapon = Weapon_IndexOfModelId(model->slots[slot]);
        if (weapon >= 0) {
            record->weapons[weapon] = 1;
            record->loadout[weapon] = (u8)slot;
        }
    }
    panel->mode = Equip_IsFixed(record->character) ? EQUIP_MODE_FIXED : EQUIP_MODE_FREE;
    panel->state = EQUIP_PANEL_CHOOSING;
    EquipItem kit;
    if (panel->mode == EQUIP_MODE_FIXED && !Equip_FixedItem(player, &kit)) {
        return MOTECH_ERR_NOT_FOUND;
    }
    seed_rack(player);
    Menu_PlaceLoadoutItem((struct MenuModelItem *)(void *)g_equipmentAndResultsScreen->badges[player], player);
    Equip_SelectEquipmentColumn(player, panel->mode == EQUIP_MODE_FIXED ? EQUIP_COLUMN_OK : 0);
    /* The bay of a pack character is drawn from its look, so the model of its base body is not loaded. */
    if (Fighter_Number(record) >= PACK_CHARACTER_FIRST) {
        return MOTECH_OK;
    }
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
    for (s32 player = 0; player < SELECT_HANDS; player++) {
        const Shared_PlayerSettingsRecord *seat = &g_gameSettings.playerSettings[player];
        /* A bot of a match that was about to start has no rack. The bot of a Trial has one. */
        const bool racked = !seat->locked || seat->partner;
        if (seat->enabled != 1 || !racked) {
            continue;
        }
        const int status = equip_seat(player);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "weapon loadout: the world has no character %d, or no weapon for it, for player %d\n",
                          (int)g_gameSettings.playerSettings[player].character, (int)player + 1);
            Equip_EndSelection();
            return status;
        }
    }
    G_FrontendSetModeOne(1);
    return MOTECH_OK;
}

/* True when the page is up and holds a panel for the player. */
static bool holds_panel(s32 player) {
    return g_equipmentAndResultsScreen != nullptr && player >= 0 && player < SELECT_HANDS;
}

bool Equip_PlayerIsChoosing(s32 player) {
    return holds_panel(player) && g_equipmentAndResultsScreen->panels[player].state == EQUIP_PANEL_CHOOSING;
}

/**
 * Gives the racks of the players to their run and goes back to its map. The page closes before its state goes, so a refusal
 * leaves both as they stand.
 * @return MOTECH_OK, or the refusal of a rack or of the page.
 */
static int give_run_racks(void) {
    for (s32 player = 0; player < SELECT_HANDS; player++) {
        const EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[player];
        if (panel->state == EQUIP_PANEL_EMPTY || panel->mode == EQUIP_MODE_FIXED) {
            continue;
        }
        const int status = TrialsFlow_TakeRack(player, panel->values);
        if (status != MOTECH_OK) {
            return status;
        }
    }
    const int left = TrialsFlow_AfterRacks();
    if (left == MOTECH_OK) {
        Equip_EndSelection();
    }
    return left;
}

/**
 * Confirms the racks of a run. After a refusal every player chooses again, so nobody stands confirmed on a page that stays.
 * @return MOTECH_OK, or the refusal of a rack or of the page.
 */
static int confirm_run_racks(void) {
    const int status = give_run_racks();
    for (s32 player = 0; status != MOTECH_OK && player < SELECT_HANDS; player++) {
        (void)Equip_ReopenSelection(player); /* refuses a player with no seat alone */
    }
    return status;
}

/** Tells whether the play mode in force has a page after the loadouts. */
static bool leads_on(void) {
    return g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH || equip_next_page(g_gameSettings.controllerMode) >= 0;
}

/**
 * Confirms a player's loadout, whose window blinks. G_EquipReadyStep leaves the page after the last one.
 * @param player Player slot below SELECT_HANDS.
 * @return MOTECH_OK or MOTECH_ERR_INVALID.
 */
int Equip_ConfirmSelection(s32 player) {
    if (!leads_on() || !Equip_PlayerIsChoosing(player)) {
        return MOTECH_ERR_INVALID;
    }
    EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[player];
    panel->state = EQUIP_PANEL_CONFIRMED;
    panel->blink = PREVIEW_BLINK_SECONDS;
    return MOTECH_OK;
}

/** Tells whether every player of the page confirmed. A page with no player has nobody who did. */
static bool all_confirmed(const EquipmentScreen *screen) {
    bool confirmed = false;
    for (s32 player = 0; player < SELECT_HANDS; player++) {
        confirmed = confirmed || screen->panels[player].state == EQUIP_PANEL_CONFIRMED;
    }
    return confirmed && Equip_TurnPlayer(screen) == SELECT_NOBODY;
}

/**
 * Writes every loadout to the match and opens the page that follows. A run goes back to its map, and a refusal there lets every player
 * choose again.
 * @return MOTECH_OK or the refusal of a rack or of the page.
 */
static int leave_confirmed(void) {
    if (g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH) {
        return confirm_run_racks();
    }
    const int next = equip_next_page(g_gameSettings.controllerMode);
    Equip_ApplySelectedPlayerLoadouts();
    Equip_EndSelection();
    if (next == EQUIP_NEXT_OPTIONS) {
        const int closed = UI_ScreenClose(UI_SELECT_OWNER_EQUIPMENT);
        return closed != MOTECH_OK ? closed : G_MenuOpenMatchOptions();
    }
    G_ScreenSwitch(next);
    return MOTECH_OK;
}

int G_EquipReadyStep(double seconds) {
    EquipmentScreen *screen = g_equipmentAndResultsScreen;
    if (screen == nullptr || UI_ScreenTop(UI_LAYER_MENU) != UI_SELECT_OWNER_EQUIPMENT) {
        return MOTECH_OK;
    }
    for (s32 player = 0; player < SELECT_HANDS; player++) {
        screen->panels[player].blink = preview_blink_step(screen->panels[player].blink, seconds);
    }
    screen->ready = all_confirmed(screen) ? screen->ready + seconds : 0.0;
    if (screen->ready < MENU_READY_SECONDS) {
        return MOTECH_OK;
    }
    screen->ready = 0.0;
    return leave_confirmed();
}

int Equip_ReopenSelection(s32 player) {
    if (!holds_panel(player) || g_equipmentAndResultsScreen->panels[player].state != EQUIP_PANEL_CONFIRMED) {
        return MOTECH_ERR_NOT_FOUND;
    }
    g_equipmentAndResultsScreen->panels[player].state = EQUIP_PANEL_CHOOSING;
    g_equipmentAndResultsScreen->panels[player].blink = 0.0;
    return MOTECH_OK;
}

int Equip_ResetSelection(s32 player) {
    if (!Equip_PlayerIsChoosing(player)) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[player];
    if (panel->mode != EQUIP_MODE_FIXED) {
        seed_rack(player);
        Equip_SelectEquipmentColumn(player, panel->selection);
    }
    return MOTECH_OK;
}
