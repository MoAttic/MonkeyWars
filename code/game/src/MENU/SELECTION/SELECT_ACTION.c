/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Game side actions of the character select (7), equipment select (8) and join options (12) screens.
 */
#include "PORT/MENU_SEAM.H"
#include "../../FRONTEND/MATCH/MATCH_INTERNAL.h"

#include <stdio.h>

#include "COMMON/CHARACTERSELECTIONROOT.H"
#include "COMMON/SELECTIONSCREENSTATE.H"
#include "COMMON/REQUESTRECAT10.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "FRONTEND/JOIN_PLAYER_NAMES.H"
#include "SELECT_EVENTS.H"
#include "TYPES.H"
#include "motech/status.h"
#include "ui/screens/select_state.h"
#include "ui/ui_screen.h"

extern void *g_characterSelectionMenu;

extern s32 Selection_DestroyCharacterSelectionMenu(void);
extern void Equip_SelectEquipmentColumn(s32 player, s32 column);
extern void Equip_CycleEquipmentChoice(s32 player, s32 step);
extern s32 Join_CycleJoinRequestRank(s32 unused0, s32 unused1, u32 eventData, s32 eventValue);
extern s32 Frontend_SelectNextJoinModel(void *unused0, void *unused1, void *unused2, s32 event);
extern s32 Frontend_SelectPreviousJoinModel(void *unused0, void *unused1, void *unused2, s32 event);
extern void Join_RandomizeJoinRequestEntries(s32 count, s32 level);
extern s32 Join_CountOpenPlayerSlots(void);
extern s32 Join_GetJoinRequestRank(void);
extern s32 Join_RequestJoinOptionsExit(void);
extern s32 Join_RequestJoinOptionsExitAlternate(void);

/** Characters of one costume in the join name table, the stride joinTeamName indexes by costume. */
static constexpr s32 SELECT_COSTUMES = 17;

/** Packed message the rank cycler reads as a press: event kind 3 in the high half. */
static constexpr u32 SELECT_JOIN_CYCLE_EVENT = 3u << 16;
/** Cue played when a select row is accepted. */
static constexpr uint32_t SELECT_CUE_ACCEPT = 3711;
/** Cue played when a player moves to another character. */
static constexpr uint32_t SELECT_CUE_CHARACTER = 3711;
/** Cue played when a player's costume turns. */
static constexpr uint32_t SELECT_CUE_COSTUME = 3708;
/** Cue played when a select row turns. */
static constexpr uint32_t SELECT_CUE_TURN = 3712;
/** Cue played when a select page is left. */
static constexpr uint32_t SELECT_CUE_BACK = 3708;

/**
 * Copies the legacy character select state into the words and levels the UI tree reads.
 * @param state Shared select state to fill.
 */
static void select_sync_character(UI_SelectState *state) {
    const SelectionScreenState *menu = g_characterSelectionMenu;
    if (!menu) {
        return;
    }
    for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
        const SelectionScreenPlayer *slot = &menu->players[player];
        if (slot->kind < 0) {
            state->character_name[player][0] = '\0';
        } else {
            const s32 character = Key_GetCharacterPreviewModel(slot->kind);
            const u8 *name = joinTeamName((s32)slot->choice * SELECT_COSTUMES + Key_FindKeyIndex(character));
            (void)snprintf(state->character_name[player], UI_SELECT_TEXT, "%s", (const char *)name);
        }
        (void)snprintf(state->character_phase[player], UI_SELECT_TEXT, "%s",
                       slot->selectionState >= 3 ? "Ready" : slot->selectionState > 0 ? "Choose" : "");
        state->ready[player] = slot->selectionState >= 3 ? 1.0f : 0.0f;
    }
}

/**
 * Copies the legacy equipment entry of the active player into the words and levels the UI tree reads.
 * @param state Shared select state to fill.
 */
static void select_sync_equipment(UI_SelectState *state) {
    const EquipmentScreen *screen = g_equipmentAndResultsScreen;
    if (!screen || state->player < 0 || state->player >= UI_SELECT_PLAYERS) {
        return;
    }
    for (int column = 0; column < UI_SELECT_EQUIP_COLUMNS; column++) {
        if (screen->panels[state->player].mode == EQUIP_MODE_FIXED) {
            state->equip_name[column][0] = '\0';
            state->equip_level[column] = 0.0f;
            continue;
        }
        const int row = (int)screen->panels[state->player].values[column];
        (void)snprintf(state->equip_name[column], UI_SELECT_TEXT, "Item %d", row);
        state->equip_level[column] = (float)(row + 1) / 8.0f;
    }
}

/**
 * Copies the join request rank into the words the UI tree reads.
 * @param state Shared select state to fill.
 */
static void select_sync_join(UI_SelectState *state) {
    (void)snprintf(state->join_rank, UI_SELECT_TEXT, "Rank %d", (int)Join_GetJoinRequestRank());
    (void)snprintf(state->join_model, UI_SELECT_TEXT, "Slot %d", (int)Join_CountOpenPlayerSlots());
}

/**
 * Turns the loadout page to the player who chooses next.
 * @param state Shared select state naming the player of the page.
 */
static void select_seat_loadout(UI_SelectState *state) {
    const s32 player = Equip_ChoosingPlayer();
    if (player >= 0) {
        state->player = player;
        select_sync_equipment(state);
    }
}

/**
 * Handles one character select action: left and right turn the character, accept turns the costume, the ready row confirms
 * and back takes the last confirm back before it leaves.
 * @param state Shared select state, which takes the first player of the loadout page.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id the screen has not, or the refusal of the step or the confirm.
 */
static int select_character_action(UI_SelectState *state, const MwuiAction *action) {
    const int id = action->id;
    if (action->kind == MWUI_ACT_BACK && Menu_ReopenPlayerCharacter() == MOTECH_OK) {
        (void)Select_PlayCue(SELECT_CUE_BACK);
        return MOTECH_OK;
    }
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && id == UI_SELECT_ID_CHARACTER_BACK)) {
        (void)Select_PlayCue(SELECT_CUE_BACK);
        if (g_characterSelectionMenu) {
            (void)Selection_DestroyCharacterSelectionMenu();
        }
        return UI_ScreenClose(UI_SELECT_OWNER_CHARACTER);
    }
    if (action->kind == MWUI_ACT_FOCUS) {
        return MOTECH_OK;
    }
    if (id >= UI_SELECT_ID_CHARACTER_CHOICE && id < UI_SELECT_ID_CHARACTER_CHOICE + UI_SELECT_PLAYERS) {
        const int player = id - UI_SELECT_ID_CHARACTER_CHOICE;
        if (!Menu_PlayerIsChoosing(player)) {
            return MOTECH_OK; /* an empty seat or a confirmed character does not turn */
        }
        if (action->kind == MWUI_ACT_ADJUST) {
            (void)Select_PlayCue(SELECT_CUE_CHARACTER);
            return Menu_StepPlayerCharacter(player, action->delta);
        }
        if (action->kind == MWUI_ACT_ACTIVATE) {
            (void)Select_PlayCue(SELECT_CUE_COSTUME);
            return Menu_StepPlayerCostume(player);
        }
        return MOTECH_OK;
    }
    if (id >= UI_SELECT_ID_CHARACTER_READY && id < UI_SELECT_ID_CHARACTER_READY + UI_SELECT_PLAYERS) {
        const int player = id - UI_SELECT_ID_CHARACTER_READY;
        if (action->kind != MWUI_ACT_ACTIVATE || !Menu_PlayerIsChoosing(player)) {
            return MOTECH_OK;
        }
        (void)Select_PlayCue(SELECT_CUE_ACCEPT);
        const int status = Menu_ConfirmPlayerCharacter(player);
        select_seat_loadout(state);
        return status;
    }
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Handles one equipment select action for the active player.
 * @param state Shared select state naming the player.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id the screen has not, or MOTECH_ERR_INVALID with nobody choosing.
 */
static int select_equipment_action(UI_SelectState *state, const MwuiAction *action) {
    const int id = action->id;
    if (action->kind == MWUI_ACT_BACK || (action->kind == MWUI_ACT_ACTIVATE && id == UI_SELECT_ID_EQUIP_BACK)) {
        (void)Select_PlayCue(SELECT_CUE_BACK);
        if (Equip_ReopenSelection() == MOTECH_OK) {
            select_seat_loadout(state);
            return MOTECH_OK;
        }
        Equip_EndSelection();
        const int closed = UI_ScreenClose(UI_SELECT_OWNER_EQUIPMENT);
        return closed == MOTECH_OK ? PlayerCount_OpenCharacterSelect(Match_StateGet()->players) : closed;
    }
    if (Equip_ChoosingPlayer() < 0) {
        return MOTECH_ERR_INVALID;
    }
    if (id >= UI_SELECT_ID_EQUIP_CHOICE && id < UI_SELECT_ID_EQUIP_CHOICE + UI_SELECT_EQUIP_COLUMNS) {
        if (action->kind == MWUI_ACT_ADJUST || action->kind == MWUI_ACT_ACTIVATE) {
            const int step = action->kind == MWUI_ACT_ADJUST ? action->delta : 1;
            (void)Select_PlayCue(SELECT_CUE_TURN);
            Equip_SelectEquipmentColumn(state->player, id - UI_SELECT_ID_EQUIP_CHOICE);
            Equip_CycleEquipmentChoice(state->player, step);
        }
        return MOTECH_OK;
    }
    if (id == UI_SELECT_ID_EQUIP_CONFIRM) {
        if (action->kind == MWUI_ACT_ACTIVATE) {
            (void)Select_PlayCue(SELECT_CUE_ACCEPT);
            const int status = Equip_ConfirmSelection(state->player);
            select_seat_loadout(state);
            return status;
        }
        return MOTECH_OK;
    }
    if (action->kind == MWUI_ACT_FOCUS) {
        return MOTECH_OK;
    }
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Handles one join options action.
 * @param action Solved menu action.
 * @return MOTECH_OK or MOTECH_ERR_NOT_FOUND for an id the screen has not.
 */
static int select_join_action(const MwuiAction *action) {
    const int id = action->id;
    if (action->kind == MWUI_ACT_BACK || id == UI_SELECT_ID_JOIN_BACK) {
        (void)Select_PlayCue(SELECT_CUE_BACK);
        (void)Join_RequestJoinOptionsExitAlternate();
        return UI_ScreenClose(UI_SELECT_OWNER_JOIN);
    }
    if (id == UI_SELECT_ID_JOIN_RANK) {
        if (action->kind == MWUI_ACT_ADJUST || action->kind == MWUI_ACT_ACTIVATE) {
            (void)Select_PlayCue(SELECT_CUE_TURN);
            (void)Join_CycleJoinRequestRank(0, 0, SELECT_JOIN_CYCLE_EVENT, 0);
        }
        return MOTECH_OK;
    }
    if (id == UI_SELECT_ID_JOIN_MODEL) {
        if (action->kind == MWUI_ACT_ADJUST || action->kind == MWUI_ACT_ACTIVATE) {
            const bool previous = action->kind == MWUI_ACT_ADJUST && action->delta < 0;
            (void)(previous ? Frontend_SelectPreviousJoinModel(nullptr, nullptr, nullptr, 0)
                            : Frontend_SelectNextJoinModel(nullptr, nullptr, nullptr, 0));
        }
        return MOTECH_OK;
    }
    if (id == UI_SELECT_ID_JOIN_RANDOM) {
        if (action->kind == MWUI_ACT_ACTIVATE) {
            Join_RandomizeJoinRequestEntries(Join_CountOpenPlayerSlots(), Join_GetJoinRequestRank());
        }
        return MOTECH_OK;
    }
    if (id == UI_SELECT_ID_JOIN_ACCEPT) {
        if (action->kind == MWUI_ACT_ACTIVATE) {
            (void)Select_PlayCue(SELECT_CUE_ACCEPT);
            (void)Join_RequestJoinOptionsExit();
            return UI_ScreenClose(UI_SELECT_OWNER_JOIN);
        }
        return MOTECH_OK;
    }
    if (action->kind == MWUI_ACT_FOCUS) {
        return MOTECH_OK;
    }
    return MOTECH_ERR_NOT_FOUND;
}

/**
 * Handles character select, equipment select and join options actions, then refreshes the open screen.
 * @param owner Screen owner 7, 8 or 12.
 * @param action Solved menu action from UI_ScreenInput.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an owner or id the slice has not, or MOTECH_ERR_INVALID.
 */
int G_MenuSelectAction(int owner, const MwuiAction *action) {
    UI_SelectState *state = UI_SelectStateGet();
    int status;
    if (!action) {
        return MOTECH_ERR_INVALID;
    }
    switch (owner) {
    case UI_SELECT_OWNER_CHARACTER:
        status = select_character_action(state, action);
        select_sync_character(state);
        break;
    case UI_SELECT_OWNER_EQUIPMENT:
        status = select_equipment_action(state, action);
        select_sync_equipment(state);
        break;
    case UI_SELECT_OWNER_JOIN:
        status = select_join_action(action);
        select_sync_join(state);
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
