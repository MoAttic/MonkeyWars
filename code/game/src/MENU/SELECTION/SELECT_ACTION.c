/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Game side of the character select (7), equipment select (8) and bot configuration (12) screens: the snapshot their
 * trees are built from and the actions of their rows.
 */
#include "PORT/MENU_SEAM.H"

#include <stdio.h>
#include <string.h>

#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/RESOURCELOADSTATE.H"
#include "COMMON/RUNTIME_GLOBALS.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/REQUESTRECAT10.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "SELECT_EVENTS.H"
#include "TYPES.H"
#include "motech/status.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"

extern void *g_characterSelectionMenu;

extern s32 Selection_DestroyCharacterSelectionMenu(void);
extern void Equip_SelectEquipmentColumn(s32 player, s32 column);
extern void Equip_CycleEquipmentChoice(s32 player, s32 step);
extern s32 Frontend_SelectNextJoinModel(void *unused0, void *unused1, void *unused2, s32 event);
extern s32 Frontend_SelectPreviousJoinModel(void *unused0, void *unused1, void *unused2, s32 event);
extern void Join_RandomizeJoinRequestEntries(s32 count, s32 level);

/** Cue played when a select row is accepted. */
static constexpr uint32_t SELECT_CUE_ACCEPT = 3711;
/** Cue played when a player's costume turns. */
static constexpr uint32_t SELECT_CUE_COSTUME = 3708;
/** Cue played when a select row turns. */
static constexpr uint32_t SELECT_CUE_TURN = 3712;
/** Cue played when a select page is left. */
static constexpr uint32_t SELECT_CUE_BACK = 3708;

/** The tiers a bot of the reward table comes in, as the results name them. */
static const char *const k_bot_tiers[] = {"EASY", "NORMAL", "HARD"};

/**
 * Finds the player whose turn it is to choose a character.
 * @return The first player still choosing, or -1.
 */
static int choosing_character(void) {
    for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
        if (Menu_PlayerIsChoosing(player)) {
            return player;
        }
    }
    return -1;
}

/**
 * Copies the seats of the character page and the characters that may be chosen.
 * @param state Receives them.
 */
static void snapshot_characters(UI_SelectState *state) {
    const SelectionScreenState *menu = g_characterSelectionMenu;

    memset(state->seat, 0, sizeof state->seat);
    Menu_OpenCharacters(state->open);
    if (!menu) {
        return;
    }
    state->player = choosing_character();
    for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
        const SelectionScreenPlayer *slot = &menu->players[player];
        const int costumes = Menu_CountCostumes(player, slot->kind);
        state->seat[player] = (UI_SelectSeat){.seated = slot->selectionState > 0,
                                              .choosing = Menu_PlayerIsChoosing(player),
                                              .cell = Key_FindCharacterPreviewRow(slot->kind),
                                              .costume = slot->choice,
                                              .costumes = costumes > UI_SELECT_COSTUMES ? UI_SELECT_COSTUMES : costumes};
    }
}

/**
 * Finds the loadout table of a column.
 * @param column The column.
 * @return The table.
 */
static const EquipEntry *column_items(int column) {
    return column < 2 ? g_loadoutColumnOneItems : column < 4 ? g_loadoutWeaponItems : g_loadoutColumnFourItems;
}

/**
 * Copies the loadout of every seated player, each item by its badge and the one under the cursor by its name.
 * @param state Receives them.
 */
static void snapshot_loadouts(UI_SelectState *state) {
    const EquipmentScreen *screen = g_equipmentAndResultsScreen;

    memset(state->loadout, 0, sizeof state->loadout);
    if (!screen) {
        return;
    }
    state->player = Equip_ChoosingPlayer();
    for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
        const EquipmentPanel *panel = &screen->panels[player];
        UI_SelectLoadout *loadout = &state->loadout[player];
        if (panel->state == EQUIP_PANEL_EMPTY) {
            continue;
        }
        loadout->seated = true;
        loadout->choosing = panel->state == EQUIP_PANEL_CHOOSING;
        loadout->fixed = panel->mode == EQUIP_MODE_FIXED;
        loadout->column = panel->selection;
        for (int column = 0; column < UI_SELECT_EQUIP_COLUMNS && !loadout->fixed; column++) {
            const EquipEntry *item = &column_items(column)[panel->values[column]];
            loadout->badge[column] = item->item;
            if (column == panel->selection) {
                (void)snprintf(loadout->item, sizeof loadout->item, "%s", item->label);
            }
        }
    }
}

/**
 * Copies the bot the bot configuration page edits.
 * @param state Holds the bot in player and receives its words.
 */
static void snapshot_bot(UI_SelectState *state) {
    const int bots = Join_CountUsedSlots();

    if (state->player < 0 || state->player >= bots) {
        state->player = 0;
    }
    const struct PlayerJoinRequestEntry *bot = &g_joinRequestEntries[state->player];
    const bool tiered = bot->variant >= 0 && (size_t)bot->variant < sizeof k_bot_tiers / sizeof k_bot_tiers[0];
    (void)snprintf(state->join_bot, sizeof state->join_bot, "%d", state->player + 1);
    (void)snprintf(state->join_model, sizeof state->join_model, "%s", bot->id >= 0 ? bot->name : "");
    (void)snprintf(state->join_rank, sizeof state->join_rank, "%s", bot->id >= 0 && tiered ? k_bot_tiers[bot->variant] : "");
}

void G_SelectSnapshot(int owner, UI_SelectState *state) {
    switch (owner) {
    case UI_SELECT_OWNER_CHARACTER:
        snapshot_characters(state);
        break;
    case UI_SELECT_OWNER_EQUIPMENT:
        snapshot_loadouts(state);
        break;
    default:
        snapshot_bot(state);
        break;
    }
}

/**
 * Handles one character select action. The cursor chooses the character it stands on for the player whose turn it is, accept
 * confirms it, the question mark draws one, the strap turns the costume and back takes the last confirm back before it leaves.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id the screen has not, or the refusal of the choice or the confirm.
 */
static int select_character_action(const MwuiAction *action) {
    const int id = action->id;
    if (action->kind == MWUI_ACT_BACK) {
        (void)Select_PlayCue(SELECT_CUE_BACK);
        if (Menu_ReopenPlayerCharacter() == MOTECH_OK) {
            return MOTECH_OK;
        }
        if (g_characterSelectionMenu) {
            (void)Selection_DestroyCharacterSelectionMenu();
        }
        return UI_ScreenClose(UI_SELECT_OWNER_CHARACTER);
    }
    const int player = choosing_character();
    if (player < 0) {
        return MOTECH_ERR_INVALID;
    }
    const bool accept = action->kind == MWUI_ACT_ACTIVATE;
    if (id >= UI_SELECT_ID_CHARACTER_CELL && id < UI_SELECT_ID_CHARACTER_CELL + UI_SELECT_ROSTER) {
        const int chosen = Menu_ChoosePlayerCharacter(player, id - UI_SELECT_ID_CHARACTER_CELL);
        if (chosen != MOTECH_OK || !accept) {
            return chosen;
        }
        (void)Select_PlayCue(SELECT_CUE_ACCEPT);
        return Menu_ConfirmPlayerCharacter(player);
    }
    if (id == UI_SELECT_ID_CHARACTER_RANDOM) {
        if (accept) {
            (void)Select_PlayCue(SELECT_CUE_ACCEPT);
            Menu_RandomizeCharacterPreview(player);
        }
        return MOTECH_OK;
    }
    if (id == UI_SELECT_ID_CHARACTER_COSTUME) {
        if (accept) {
            (void)Select_PlayCue(SELECT_CUE_COSTUME);
            return Menu_StepPlayerCostume(player);
        }
        return MOTECH_OK;
    }
    return action->kind == MWUI_ACT_FOCUS ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Handles one equipment select action for the player whose turn it is.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id the screen has not, or MOTECH_ERR_INVALID with nobody choosing.
 */
static int select_equipment_action(const MwuiAction *action) {
    const int id = action->id;
    if (action->kind == MWUI_ACT_BACK) {
        (void)Select_PlayCue(SELECT_CUE_BACK);
        if (Equip_ReopenSelection() == MOTECH_OK) {
            return MOTECH_OK;
        }
        Equip_EndSelection();
        const int closed = UI_ScreenClose(UI_SELECT_OWNER_EQUIPMENT);
        return closed == MOTECH_OK ? G_MenuOpenCharacterSelect() : closed;
    }
    const s32 player = Equip_ChoosingPlayer();
    if (player < 0) {
        return MOTECH_ERR_INVALID;
    }
    if (id >= UI_SELECT_ID_EQUIP_CHOICE && id < UI_SELECT_ID_EQUIP_CHOICE + UI_SELECT_EQUIP_COLUMNS) {
        Equip_SelectEquipmentColumn(player, id - UI_SELECT_ID_EQUIP_CHOICE);
        if (action->kind == MWUI_ACT_ADJUST || action->kind == MWUI_ACT_ACTIVATE) {
            (void)Select_PlayCue(SELECT_CUE_TURN);
            Equip_CycleEquipmentChoice(player, action->kind == MWUI_ACT_ADJUST ? action->delta : 1);
        }
        return MOTECH_OK;
    }
    if (id == UI_SELECT_ID_EQUIP_CONFIRM) {
        Equip_SelectEquipmentColumn(player, UI_SELECT_EQUIP_COLUMNS);
        if (action->kind != MWUI_ACT_ACTIVATE) {
            return MOTECH_OK;
        }
        (void)Select_PlayCue(SELECT_CUE_ACCEPT);
        return Equip_ConfirmSelection(player);
    }
    return action->kind == MWUI_ACT_FOCUS ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Handles one bot configuration action.
 * @param state Shared select state, which holds the bot the page edits.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id the screen has not, or the refusal of the model table.
 */
static int select_join_action(UI_SelectState *state, const MwuiAction *action) {
    const int id = action->id;
    const int bots = Join_CountUsedSlots();
    const bool accept = action->kind == MWUI_ACT_ACTIVATE;
    if (action->kind == MWUI_ACT_BACK || (accept && (id == UI_SELECT_ID_JOIN_BACK || id == UI_SELECT_ID_JOIN_ACCEPT))) {
        (void)Select_PlayCue(id == UI_SELECT_ID_JOIN_ACCEPT ? SELECT_CUE_ACCEPT : SELECT_CUE_BACK);
        return UI_ScreenClose(UI_SELECT_OWNER_JOIN);
    }
    if (action->kind == MWUI_ACT_FOCUS) {
        return MOTECH_OK;
    }
    const int step = action->kind == MWUI_ACT_ADJUST ? action->delta : 1;
    switch (id) {
    case UI_SELECT_ID_JOIN_BOT:
        (void)Select_PlayCue(SELECT_CUE_TURN);
        state->player = bots > 0 ? (state->player + step + bots) % bots : 0;
        return MOTECH_OK;
    case UI_SELECT_ID_JOIN_MODEL:
        return step < 0 ? Frontend_SelectPreviousJoinModel(nullptr, nullptr, nullptr, 0)
                        : Frontend_SelectNextJoinModel(nullptr, nullptr, nullptr, 0);
    case UI_SELECT_ID_JOIN_RANDOM:
        (void)Select_PlayCue(SELECT_CUE_TURN);
        Join_RandomizeJoinRequestEntries(bots, Match_StateGet()->options.skill);
        return MOTECH_OK;
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
}

int G_MenuOpenBotConfiguration(void) {
    UI_SelectStateGet()->player = 0;
    return UI_ScreenOpen(UI_SELECT_OWNER_JOIN);
}

/**
 * Handles character select, equipment select and bot configuration actions, then refreshes the open screen.
 * @param owner Screen owner 7, 8 or 12.
 * @param action Solved menu action from UI_ScreenInput.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an owner or id the slice has not, or MOTECH_ERR_INVALID.
 */
int G_MenuSelectAction(int owner, const MwuiAction *action) {
    int status;
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    switch (owner) {
    case UI_SELECT_OWNER_CHARACTER:
        status = select_character_action(action);
        break;
    case UI_SELECT_OWNER_EQUIPMENT:
        status = select_equipment_action(action);
        break;
    case UI_SELECT_OWNER_JOIN:
        status = select_join_action(UI_SelectStateGet(), action);
        break;
    default:
        return MOTECH_ERR_NOT_FOUND;
    }
    if (status == MOTECH_OK) {
        const int refreshed = UI_ScreenRefresh(owner);
        if (refreshed != MOTECH_OK && refreshed != MOTECH_ERR_NOT_FOUND) {
            return refreshed;
        }
    }
    return status;
}
