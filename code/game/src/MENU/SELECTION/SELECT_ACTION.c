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
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/REQUESTRECAT10.H"
#include "COMMON/RESULTS_HEADING_CHARACTER.H"
#include "FRONTEND/ENTRYRECAT4D4.H"
#include "PORT/FIGHTER_SEAT.H"
#include "PORT/GAME_FAIL.H"
#include "PORT/GAME_OPTIONS.H"
#include "TRIALS/TRIALS_FLOW.H"
#include "TRIALS/TRIALS_MATCH.H"
#include "TYPES.H"
#include "assets/pack_cast.h"
#include "motech/status.h"
#include "qcommon/com_format.h"
#include "ui/screens/match_ids.h"
#include "ui/screens/select_state.h"
#include "ui/screens/trials_screens.h"
#include "ui/ui_screen.h"

extern void *g_characterSelectionMenu;
extern struct ResultsHeadingCharacter g_resultCharacterHeadings[]; /* by roster row */

extern s32 Selection_DestroyCharacterSelectionMenu(void);
extern void Equip_SelectEquipmentColumn(s32 player, s32 column);
extern void Equip_CycleEquipmentChoice(s32 player, s32 step);
extern s32 Frontend_SelectNextJoinModel(void *unused0, void *unused1, void *unused2, s32 event);
extern s32 Frontend_SelectPreviousJoinModel(void *unused0, void *unused1, void *unused2, s32 event);
extern s32 Join_CycleJoinRequestRank(s32 unused0, s32 unused1, u32 eventData, s32 eventValue);

/** The main menu, which character select of a match goes back to with no page under it. */
static constexpr int SELECT_NEXT_MAIN_MENU = 3;

/** The tiers a bot of the reward table comes in, as the results name them. */
static const char *const k_bot_tiers[] = {"EASY", "NORMAL", "HARD"};

/**
 * Keeps the title under the grid while a seat stands on its pack character, else shows none.
 * @param state The select state with its seats set.
 */
static void keep_named(UI_SelectState *state) {
    for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
        if (state->seat[player].seated && state->seat[player].cell == UI_SELECT_ROSTER + state->named) {
            return;
        }
    }
    state->named = -1;
}

/** Tells whether the square of the pack character at a place of the cast stays empty. */
static bool pack_hidden(int place) {
    return Menu_PackShow(place) == TRIALS_SHOW_HIDDEN;
}

/** Tells whether the pack character at a place of the cast is faded and may not be chosen. */
static bool pack_shut(int place) {
    return Menu_PackShow(place) == TRIALS_SHOW_FADED;
}

/**
 * Names the character of a seated player for the nameplate of the bay.
 * @param seat The seat, its cell set.
 * @param asks Whether the cursor is on the question mark, which names no one fighter.
 * @param pack The number of a pack character, or -1 for a character of the cartridge.
 */
static void name_seat(UI_SelectSeat *seat, bool asks, int pack) {
    const char *name = "RANDOM";
    if (!asks && pack >= 0) {
        const Pack_Character *character = Pack_CastByNumber(pack);
        if (character == nullptr) {
            G_Fatal("a seat plays character %d, which no pack has", pack);
        }
        name = character->title;
    } else if (!asks) {
        name = *(const char *const *)g_resultCharacterHeadings[seat->cell].name;
    }
    Com_Text(seat->name, sizeof seat->name, "%s", name);
}

/**
 * Copies the seats of the character page, the characters that may be chosen and the title of the pack character named. A player
 * whose pack character got hidden or locked is moved off it first.
 * @param state Receives them.
 */
static void snapshot_characters(UI_SelectState *state) {
    const SelectionScreenState *menu = g_characterSelectionMenu;

    memset(state->seat, 0, sizeof state->seat);
    memset(state->waiting, 0, sizeof state->waiting);
    Menu_LeaveHiddenCharacters();
    Menu_OpenCharacters(state->open);
    state->packs = Menu_OfferedPacks();
    state->pack_hidden = pack_hidden;
    state->pack_shut = pack_shut;
    if (!menu) {
        state->named = -1;
        return;
    }
    for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
        const SelectionScreenPlayer *slot = &menu->players[player];
        /* On the question mark the fighter changes all the time, so its costumes are not on offer. */
        const bool asks = Menu_PlayerIsChoosing(player) && state->cursor[player] == UI_SELECT_ID_CHARACTER_RANDOM;
        const int costumes = asks ? 1 : Menu_CountCostumes(player, slot->kind);
        const int pack = Menu_PackNumber(slot->kind);
        const int cell = pack >= 0 ? UI_SELECT_ROSTER + pack - PACK_CHARACTER_FIRST
                                   : Key_FindCharacterPreviewRow(slot->kind);
        state->seat[player] = (UI_SelectSeat){.seated = slot->selectionState > 0,
                                              .choosing = Menu_PlayerIsChoosing(player),
                                              .cell = cell,
                                              .costume = asks ? 0 : slot->choice,
                                              .costumes = costumes > UI_SELECT_COSTUMES ? UI_SELECT_COSTUMES : costumes};
        if (slot->selectionState > 0) {
            name_seat(&state->seat[player], asks, pack);
        }
        /* The seats whose bay the game draws into: a player who chooses and one who is done. */
        const bool drawn = slot->selectionState == 1 || slot->selectionState == 3;
        state->waiting[player] = drawn && Menu_BayWaits(player);
    }
    keep_named(state);
    if (state->named >= 0) {
        Com_Text(state->named_title, sizeof state->named_title, "%s", Pack_CastAt((size_t)state->named)->title);
    }
}

/**
 * Copies the loadout of every seated player, each item by its badge and the one under the cursor by its name.
 * @param state Receives them.
 */
static void snapshot_loadouts(UI_SelectState *state) {
    const EquipmentScreen *screen = g_equipmentAndResultsScreen;

    memset(state->loadout, 0, sizeof state->loadout);
    memset(state->waiting, 0, sizeof state->waiting);
    if (!screen) {
        return;
    }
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
        state->waiting[player] = Menu_BayWaits(player);
        for (int column = 0; column < UI_SELECT_EQUIP_COLUMNS && !loadout->fixed; column++) {
            EquipItem item;
            if (!Equip_ItemAt(column, panel->values[column], &item)) {
                /* The weapon was hidden while the page stood open. The column goes back to its first item. */
                g_equipmentAndResultsScreen->panels[player].values[column] = 0;
                (void)Equip_ItemAt(column, 0, &item);
            }
            loadout->badge[column] = item.badge;
            if (column == panel->selection) {
                Com_Text(loadout->item, sizeof loadout->item, "%s", item.label);
            }
        }
    }
}

/**
 * Copies the bots of the match for the bot configuration page.
 * @param state Holds the bot under the cursor and receives the bots.
 */
static void snapshot_bots(UI_SelectState *state) {
    const int bots = Join_CountUsedSlots();
    static_assert(UI_SELECT_BOTS == JOIN_REQUESTS, "the page holds every bot of a match");

    state->bots = bots;
    state->packs = (int)Pack_CastCount(); /* a bot row may hold any character of the cast */
    if (state->bot < 0 || state->bot >= bots) {
        state->bot = 0;
    }
    memset(state->join, 0, sizeof state->join);
    for (int i = 0; i < bots && i < UI_SELECT_BOTS; i++) {
        const struct PlayerJoinRequestEntry *entry = &g_joinRequestEntries[i];
        UI_SelectBot *bot = &state->join[i];
        const bool tiered = entry->variant >= 0 && (size_t)entry->variant < sizeof k_bot_tiers / sizeof k_bot_tiers[0];
        const char *model = entry->name;
        if (entry->id >= PACK_CHARACTER_FIRST) {
            const Pack_Character *pack = Pack_CastByNumber(entry->id);
            if (pack == nullptr) {
                G_Fatal("bot %d plays character %d, which no pack has", i + 1, (int)entry->id);
            }
            model = pack->title;
            bot->cell = UI_SELECT_ROSTER + entry->id - PACK_CHARACTER_FIRST;
        } else {
            bot->cell = Key_FindKeyIndex(entry->id);
        }
        bot->team = entry->word8;
        Com_Text(bot->name, sizeof bot->name, "%s", model);
        Com_Text(bot->tier, sizeof bot->tier, "%s", tiered ? k_bot_tiers[entry->variant] : "");
    }
    state->join_gauntlet = Match_StateGet()->selection == 0;
}

void G_SelectSnapshot(int owner, UI_SelectState *state) {
    state->second_is_bot = Menu_SeatIsBot(UI_SELECT_SECOND);
    switch (owner) {
    case UI_SELECT_OWNER_CHARACTER:
        snapshot_characters(state);
        break;
    case UI_SELECT_OWNER_EQUIPMENT:
        snapshot_loadouts(state);
        break;
    case UI_SELECT_OWNER_BAG:
        TrialsFlow_ReadBag(&state->bag);
        break;
    default:
        snapshot_bots(state);
        break;
    }
}

/**
 * Counts the columns of the ring of the character page.
 * @param state The select state with its characters set.
 * @return The columns.
 */
static int ring_columns(const UI_SelectState *state) {
    int spare = 0, shown = 0;
    for (int i = 0; i < UI_SELECT_ROSTER; i++) {
        spare += !state->open[i];
    }
    for (int place = 0; place < state->packs; place++) {
        shown += !state->pack_hidden(place);
    }
    return SelectSlots_Columns(spare, shown);
}

/**
 * Turns the ring of the character page for its pointer: the wheel over a portrait, the two arrows and the track. None of them
 * chooses a character, so a player who confirmed may turn it too.
 * @param state Shared select state.
 * @param action Solved menu action.
 * @return True for an action of the ring.
 */
static bool turn_ring(UI_SelectState *state, const MwuiAction *action) {
    const int id = action->id;
    const int columns = ring_columns(state);
    const int segments = columns < UI_SELECT_TRACK ? columns : UI_SELECT_TRACK;
    const bool arrow = id == UI_SELECT_ID_RING_PREV || id == UI_SELECT_ID_RING_NEXT;
    const bool track = id >= UI_SELECT_ID_RING_TRACK && id < UI_SELECT_ID_RING_TRACK + segments;
    if (action->kind == MWUI_ACT_ADJUST) {
        state->ring.turn = SelectRing_Wrap(state->ring.turn + (action->delta > 0 ? -1 : 1), columns);
        return true;
    }
    if (!arrow && !track) {
        return false;
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return true;
    }
    if (arrow) {
        state->ring.turn = SelectRing_Wrap(state->ring.turn + (id == UI_SELECT_ID_RING_NEXT ? 1 : -1), columns);
    } else {
        /* The first column of the segment comes to the middle of the grid. */
        state->ring.turn = SelectRing_Wrap((id - UI_SELECT_ID_RING_TRACK) * columns / segments - 1, columns);
    }
    return true;
}

/**
 * Locks the fighter the question mark of a player shows: he stands as in his bay again, the cursor goes to his square and the
 * player has confirmed.
 * @param player Player slot 0 to 3, who chooses.
 * @return MOTECH_OK, or the refusal of the preview or the confirm.
 */
static int lock_random(int player) {
    UI_SelectState *state = UI_SelectStateGet();
    SelectionScreenPlayer *entry = &((SelectionScreenState *)g_characterSelectionMenu)->players[player];
    const int pack = Menu_PackNumber(entry->kind);
    state->cursor[player] = UI_SELECT_ID_NONE;
    state->named = pack >= 0 ? pack - PACK_CHARACTER_FIRST : -1;
    const int status = Menu_LoadCharacterPreview(entry, player);
    return status == MOTECH_OK ? Menu_ConfirmPlayerCharacter(player) : status;
}

/**
 * Answers back on character select. It takes the confirm of the player back, from the choice for a bot that of the first
 * player, and else leaves the page.
 * @param player The player.
 * @return MOTECH_OK or the status of the screen change.
 */
static int leave_characters(int player) {
    if (Menu_ReopenPlayerCharacter(player) == MOTECH_OK) {
        return MOTECH_OK;
    }
    if (Menu_SeatIsBot(player) && Menu_ReopenPlayerCharacter(0) == MOTECH_OK) {
        return MOTECH_OK;
    }
    if (g_characterSelectionMenu) {
        (void)Selection_DestroyCharacterSelectionMenu();
    }
    const int closed = UI_ScreenClose(UI_SELECT_OWNER_CHARACTER);
    if (closed != MOTECH_OK) {
        return closed;
    }
    if (Menu_InTrial()) { /* its pages take the place of each other, so only the main menu can lie under this one */
        return UI_ScreenOpen(TRIALS_OWNER_PLAYERS);
    }
    /* A match that ended leaves no page under this one. */
    return UI_ScreenTop(UI_LAYER_MENU) >= 0 ? MOTECH_OK : UI_ScreenOpen(SELECT_NEXT_MAIN_MENU);
}

/**
 * Answers the skins strap. A cursor that moves onto it leaves the portraits. A press turns the costume and moves no cursor,
 * since the options input presses the strap from any square. The question mark offers no costume.
 * @param player Player slot 0 to 3, who chooses.
 * @param press True for a press, false for a cursor that moved there.
 * @return MOTECH_OK, or the refusal of the costume.
 */
static int press_strap(int player, bool press) {
    UI_SelectState *state = UI_SelectStateGet();
    if (press) {
        return state->cursor[player] == UI_SELECT_ID_CHARACTER_RANDOM ? MOTECH_OK : Menu_StepPlayerCostume(player);
    }
    state->cursor[player] = UI_SELECT_ID_CHARACTER_COSTUME;
    state->named = -1;
    return MOTECH_OK;
}

/**
 * Handles one character select action of the player it came from. The cursor chooses the character it stands on and accept
 * confirms it. On the question mark the bay runs through every fighter and accept locks the one it shows. The strap turns the
 * costume. Back takes the player's own confirm back, and
 * leaves the page for a player who has none. A player who confirmed only goes back.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id the screen has not, MOTECH_ERR_INVALID for no such player, or the refusal
 *         of the choice or the confirm.
 */
static int select_character_action(const MwuiAction *action) {
    const int id = action->id;
    const int player = action->seat;
    if (player < 0 || player >= UI_SELECT_PLAYERS) {
        return MOTECH_ERR_INVALID;
    }
    if (action->kind == MWUI_ACT_BACK) {
        return leave_characters(player);
    }
    if (!g_characterSelectionMenu) {
        return MOTECH_ERR_INVALID;
    }
    if (turn_ring(UI_SelectStateGet(), action)) {
        return MOTECH_OK;
    }
    if (!Menu_PlayerIsChoosing(player)) {
        return MOTECH_OK;
    }
    int *cursor = &UI_SelectStateGet()->cursor[player];
    int *named = &UI_SelectStateGet()->named;
    const bool accept = action->kind == MWUI_ACT_ACTIVATE;
    const bool roster = id >= UI_SELECT_ID_CHARACTER_CELL && id < UI_SELECT_ID_CHARACTER_CELL + UI_SELECT_ROSTER;
    /* Any place a cast could have. Menu_ChoosePlayerCharacter refuses one that this cast lacks. */
    const bool pack = id >= UI_SELECT_ID_PACK_CELL &&
                      id <= UI_SELECT_ID_PACK_CELL + (PACK_CHARACTER_LAST - PACK_CHARACTER_FIRST);
    if (roster || pack) {
        *cursor = UI_SELECT_ID_NONE;
        const Pack_Character *character =
            pack ? Pack_CastByNumber(PACK_CHARACTER_FIRST + id - UI_SELECT_ID_PACK_CELL) : nullptr;
        const int chosen = Menu_ChoosePlayerCharacter(
            player, pack ? UI_SELECT_ROSTER + id - UI_SELECT_ID_PACK_CELL : id - UI_SELECT_ID_CHARACTER_CELL);
        if (chosen == MOTECH_OK) {
            *named = pack ? id - UI_SELECT_ID_PACK_CELL : -1;
        }
        int status = chosen;
        if (chosen == MOTECH_OK && accept) {
            status = Menu_ConfirmPlayerCharacter(player);
        }
        if (status != MOTECH_OK && character && character->hidden) {
            *named = -1;
            return MOTECH_OK; /* it did not load: the page is built again without it */
        }
        return status;
    }
    if (id == UI_SELECT_ID_CHARACTER_RANDOM) {
        if (*cursor != id) { /* a tap accepts with no hover before it, so the first fighter is drawn at once */
            *cursor = id;
            Menu_RandomizeCharacterPreview(player);
        }
        *named = -1;
        return accept ? lock_random(player) : MOTECH_OK;
    }
    if (id == UI_SELECT_ID_CHARACTER_COSTUME) {
        return press_strap(player, accept);
    }
    return action->kind == MWUI_ACT_FOCUS ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
}

/**
 * Answers back on equipment select. It takes the confirm of the player back, from the rack of a bot that of the first player,
 * and else leaves the page.
 * @param player The player.
 * @return MOTECH_OK or the status of the screen change.
 */
static int leave_racks(int player) {
    if (Equip_ReopenSelection(player) == MOTECH_OK) {
        return MOTECH_OK;
    }
    if (Menu_SeatIsBot(player) && Equip_ReopenSelection(0) == MOTECH_OK) {
        return MOTECH_OK;
    }
    Equip_EndSelection();
    const int closed = UI_ScreenClose(UI_SELECT_OWNER_EQUIPMENT);
    if (g_gameSettings.controllerMode == PLAY_MODE_TRIALS_GRAPH) {
        return closed; /* the map of the run lies under the page */
    }
    return closed == MOTECH_OK ? G_MenuOpenCharacterSelect() : closed;
}

/**
 * Handles one equipment select action of the player it came from, on that player's rack. Back takes the player's own confirm
 * back, and leaves the page for a player who has none. A player who confirmed only goes back.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id the screen has not, or MOTECH_ERR_INVALID for no such player.
 */
static int select_equipment_action(const MwuiAction *action) {
    const int player = action->seat;
    if (player < 0 || player >= UI_SELECT_PLAYERS) {
        return MOTECH_ERR_INVALID;
    }
    if (action->kind == MWUI_ACT_BACK) {
        return leave_racks(player);
    }
    if (g_equipmentAndResultsScreen == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    if (action->id < UI_SELECT_ID_EQUIP_ROW ||
        action->id >= UI_SELECT_ID_EQUIP_ROW + UI_SELECT_PLAYERS * UI_SELECT_EQUIP_ROWS) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const int slot = action->id - UI_SELECT_ID_EQUIP_ROW;
    /* The pointer reaches every rack and turns the one of its own player alone. */
    if (slot / UI_SELECT_EQUIP_ROWS != player || !Equip_PlayerIsChoosing(player)) {
        return MOTECH_OK;
    }
    const int column = slot % UI_SELECT_EQUIP_ROWS;
    Equip_SelectEquipmentColumn(player, column);
    if (action->kind == MWUI_ACT_FOCUS) {
        return MOTECH_OK;
    }
    if (column < UI_SELECT_EQUIP_COLUMNS) {
        Equip_CycleEquipmentChoice(player, action->kind == MWUI_ACT_ADJUST ? action->delta : 1);
        return MOTECH_OK;
    }
    if (action->kind != MWUI_ACT_ACTIVATE) {
        return MOTECH_OK;
    }
    return Equip_ConfirmSelection(player);
}

/**
 * Handles one bot configuration action. The row under the cursor is the bot the page edits: left and right turn its
 * character, the strap turns its team, and accept or back leave the page.
 * @param state Shared select state, which holds the bot under the cursor.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id the screen has not, or the refusal of the model table.
 */
static int select_join_action(UI_SelectState *state, const MwuiAction *action) {
    const bool row = action->id >= UI_SELECT_ID_JOIN_ROW && action->id < UI_SELECT_ID_JOIN_ROW + Join_CountUsedSlots();

    if (action->kind == MWUI_ACT_BACK) {
        return UI_ScreenClose(UI_SELECT_OWNER_JOIN);
    }
    if (action->id == UI_SELECT_ID_JOIN_TEAM) {
        if (action->kind != MWUI_ACT_ACTIVATE) {
            return MOTECH_OK;
        }
        return Join_CycleJoinRequestRank(0, 0, 0, 0);
    }
    if (!row) {
        return MOTECH_ERR_NOT_FOUND;
    }
    state->bot = action->id - UI_SELECT_ID_JOIN_ROW;
    switch (action->kind) {
    case MWUI_ACT_ACTIVATE:
        return UI_ScreenClose(UI_SELECT_OWNER_JOIN);
    case MWUI_ACT_ADJUST:
        return action->delta < 0 ? Frontend_SelectPreviousJoinModel(nullptr, nullptr, nullptr, 0)
                                 : Frontend_SelectNextJoinModel(nullptr, nullptr, nullptr, 0);
    default:
        return MOTECH_OK;
    }
}

int G_MenuOpenBotConfiguration(void) {
    UI_SelectStateGet()->bot = 0;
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
