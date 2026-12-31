/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Game side of the character select (7) and equipment select (8) screens: the snapshot their trees are built from and the
 * actions of their rows.
 */
#include "PORT/MENU_SEAM.H"
#include "PORT/PLAYER_FLOW.H"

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
#include "FRONTEND/EQUIP_ACTIVATEEQUIPMENTPANEL.H"
#include "PORT/FIGHTER_ROSTER.H"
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
#include "ui/ui_screen.h"

extern void *g_characterSelectionMenu;
extern struct ResultsHeadingCharacter g_resultCharacterHeadings[]; /* by roster row */

extern s32 Selection_DestroyCharacterSelectionMenu(void);

/**
 * Keeps the title under the grid while a seat stands on its pack character, else shows none.
 * @param state The select state with its seats set.
 */
static void keep_named(UI_SelectState *state) {
    for (int player = 0; player < UI_SELECT_SEATS; player++) {
        if (state->seat[player].seated && state->seat[player].cell == UI_SELECT_ROSTER + state->named) {
            return;
        }
    }
    state->named = -1;
}

/**
 * Tells whether the pack character at a place of the cast has no square. A category has squares for those of its own who may be chosen,
 * and the page of everybody for the faded ones too.
 */
static bool pack_hidden(int place) {
    const SelectCategory category = UI_SelectStateGet()->category;
    const TrialsShow show = Menu_PackShow(place);
    if (category == SELECT_CATEGORY_ALL) {
        return show == TRIALS_SHOW_HIDDEN;
    }
    return show != TRIALS_SHOW_OPEN || !Menu_InCategory(category, PACK_CHARACTER_FIRST + place);
}

/** Tells whether the pack character at a place of the cast is faded and may not be chosen. */
static bool pack_shut(int place) {
    return Menu_PackShow(place) == TRIALS_SHOW_FADED;
}

/**
 * Names the character of a fighter for the selector of its window.
 * @param seat The seat.
 * @param asks Whether the cursor is on the question mark, which names no one fighter.
 * @param number The number of the character.
 */
static void name_seat(UI_SelectSeat *seat, bool asks, int number) {
    const char *name = "RANDOM";
    if (!asks && number >= PACK_CHARACTER_FIRST) {
        const Pack_Character *character = Pack_CastByNumber(number);
        if (character == nullptr) {
            G_Fatal("a seat plays character %d, which no pack has", number);
        }
        name = character->title;
    } else if (!asks) {
        name = *(const char *const *)g_resultCharacterHeadings[Fighter_RosterRow(number)].name;
    }
    Com_Text(seat->name, sizeof seat->name, "%s", name);
}

/**
 * Copies one fighter of the character page.
 * @param state The select state, which receives the seat.
 * @param seat The seat of the page.
 * @param fighter The number of the fighter.
 * @param slot The fighter, seated.
 */
static void snapshot_seat(UI_SelectState *state, int seat, int fighter, const SelectionScreenPlayer *slot) {
    const bool choosing = Menu_PlayerIsChoosing(fighter);
    /* On the question mark the fighter changes all the time, so its costumes are not on offer. */
    const bool asks = choosing && state->cursor[seat] == UI_SELECT_ID_CHARACTER_RANDOM;
    const int earned = asks ? 1 : Menu_CountCostumes(fighter, slot->number);
    const int costumes = earned > UI_SELECT_COSTUMES ? UI_SELECT_COSTUMES : earned;
    state->seat[seat] = (UI_SelectSeat){.seated = true,
                                        .choosing = choosing,
                                        .idle = Menu_FighterIsIdle(fighter),
                                        .number = fighter + 1,
                                        .step = Menu_FighterStep(fighter),
                                        .team = slot->team,
                                        .barred = Menu_BarredTeam(fighter),
                                        .leveled = slot->leveled,
                                        .level = slot->level,
                                        .cell = Fighter_Cell(slot->number),
                                        .costume = asks ? 0 : slot->choice,
                                        .costumes = costumes};
    name_seat(&state->seat[seat], asks, slot->number);
    /* The seats whose bay the game draws into: a fighter who is chosen and one who is ready. */
    const bool drawn = slot->selectionState == 1 || slot->selectionState == 3;
    state->waiting[seat] = drawn && Menu_BayWaits(seat);
}

/**
 * Copies the seats of the character page, the characters of the category that may be chosen and the title of the pack character named.
 * A player whose pack character got hidden or locked, or whose character the category does not have, is moved off it first.
 * @param state Receives them.
 */
static void snapshot_characters(UI_SelectState *state) {
    const SelectionScreenState *menu = g_characterSelectionMenu;

    memset(state->seat, 0, sizeof state->seat);
    memset(state->waiting, 0, sizeof state->waiting);
    for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
        state->drives[player] = Menu_DrivenSeat(player);
    }
    state->teams = menu ? menu->teams : 0;
    Menu_LeaveHiddenCharacters();
    Menu_KeepToCategory();
    state->category = UI_SelectStateGet()->category;
    Menu_OpenCharacters(state->open);
    for (int row = 0; row < UI_SELECT_ROSTER; row++) {
        state->open[row] = state->open[row] && Menu_InCategory(state->category, Fighter_OfCell(row));
    }
    state->packs = Menu_OfferedPacks();
    state->pack_hidden = pack_hidden;
    state->pack_shut = pack_shut;
    if (!menu) {
        state->named = -1;
        return;
    }
    for (int i = 0; i < UI_SELECT_SEATS; i++) {
        const int fighter = menu->first + i;
        if (menu->players[fighter].selectionState > 0) {
            snapshot_seat(state, i, fighter, &menu->players[fighter]);
        }
    }
    keep_named(state);
    if (state->named >= 0) {
        Com_Text(state->named_title, sizeof state->named_title, "%s", Pack_CastAt((size_t)state->named)->title);
    }
}

/**
 * Copies one column of a rack that turns: the badge of its item, and the name when the cursor is on it. An empty slot has the badge -1
 * and no name.
 * @param player The player.
 * @param column The equipment column.
 * @param loadout The loadout of the player, which knows its cursor and whether it is packed.
 */
static void snapshot_column(int player, int column, UI_SelectLoadout *loadout) {
    s32 *value = &g_equipmentAndResultsScreen->panels[player].values[column];
    EquipItem item;
    if (*value < 0) {
        loadout->badge[column] = -1; /* an empty slot of a run stays empty */
        loadout->spare[column] = loadout->packed && Equip_ColumnTurns(player, column);
        return;
    }
    if (!Equip_ItemAt(column, *value, &item)) {
        /* The weapon was hidden while the page stood open. The column goes back to its first item. */
        *value = 0;
        (void)Equip_ItemAt(column, 0, &item);
    }
    loadout->badge[column] = item.badge;
    if (column == loadout->column) {
        Com_Text(loadout->item, sizeof loadout->item, "%s", item.label);
    }
}

/**
 * Copies the loadout of every seated player, each item by its badge and the one under the cursor by its name. The rack of
 * The Netherscape is packed, since a climb starts with most of its slots empty.
 * @param state Receives them.
 */
static void snapshot_loadouts(UI_SelectState *state) {
    static_assert(UI_SELECT_EQUIP_COLUMNS == EQUIP_ITEM_COLUMNS && UI_SELECT_EQUIP_MELEE == EQUIP_MELEE_COLUMN, "the page shows every column of the rack");
    const EquipmentScreen *screen = g_equipmentAndResultsScreen;

    memset(state->loadout, 0, sizeof state->loadout);
    memset(state->waiting, 0, sizeof state->waiting);
    if (!screen) {
        return;
    }
    for (int corner = 0; corner < SELECT_CORNERS; corner++) {
        const bool seated = screen->panels[Equip_CornerPlayer(screen, corner)].state != EQUIP_PANEL_EMPTY;
        state->waiting[corner] = seated && Menu_BayWaits(corner);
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
        loadout->packed = !loadout->fixed && TrialsFlow_RackPacked(player);
        loadout->column = panel->selection;
        EquipItem kit;
        if (loadout->fixed && Equip_FixedItem(player, &kit)) {
            Com_Text(loadout->item, sizeof loadout->item, "%s", kit.label);
        }
        for (int column = 0; column < UI_SELECT_EQUIP_COLUMNS && !loadout->fixed; column++) {
            snapshot_column(player, column, loadout);
        }
    }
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
 * Turns the ring of the character page for its pointer: the wheel over a portrait and the two arrows. None of them
 * chooses a character, so a player who confirmed may turn it too.
 * @param state Shared select state.
 * @param action Solved menu action.
 * @return True for an action of the ring.
 */
static bool turn_ring(UI_SelectState *state, const MwuiAction *action) {
    const int id = action->id;
    const int columns = ring_columns(state);
    if (action->kind == MWUI_ACT_ADJUST) {
        state->ring.turn = SelectRing_Wrap(state->ring.turn + (action->delta > 0 ? -1 : 1), columns);
        return true;
    }
    if (action->kind == MWUI_ACT_PAGE) {
        state->ring.turn = SelectRing_Wrap(state->ring.turn + action->delta, columns);
        return true;
    }
    if (id != UI_SELECT_ID_RING_PREV && id != UI_SELECT_ID_RING_NEXT) {
        return false;
    }
    if (action->kind == MWUI_ACT_ACTIVATE) {
        state->ring.turn = SelectRing_Wrap(state->ring.turn + (id == UI_SELECT_ID_RING_NEXT ? 1 : -1), columns);
    }
    return true;
}

/**
 * Answers the strap of a console, which turns the category of the page. It chooses nobody, so a player who confirmed may press it too.
 * @param action Solved menu action.
 * @return True for an action of a strap.
 */
static bool turn_category(const MwuiAction *action) {
    /* Compared before any subtraction: an id far below the straps would overflow it. */
    if (action->id < UI_SELECT_ID_CATEGORY || action->id > UI_SELECT_ID_CATEGORY + 1) {
        return false;
    }
    if (action->kind == MWUI_ACT_ACTIVATE) {
        Menu_TurnCategory();
    }
    return true;
}

/** Counts the fighters whose turn has not come. */
static int count_idle(void) {
    int idle = 0;
    for (int fighter = 0; fighter < COM_SEAT_MAX; fighter++) {
        idle += Menu_FighterIsIdle(fighter);
    }
    return idle;
}

/**
 * Names what a step of a fighter is heard as while it turns and when it is taken: each has a light cue of its own.
 * @param step The step.
 * @return One MWUI_EVENT_* bit, or 0 for a fighter who is ready.
 */
static int step_event(SelectStep step) {
    switch (step) {
    case SELECT_STEP_FIGHTER:
        return MWUI_EVENT_FIGHTER;
    case SELECT_STEP_LEVEL:
        return MWUI_EVENT_SKILL;
    case SELECT_STEP_SKIN:
        return MWUI_EVENT_SKIN;
    case SELECT_STEP_TEAM:
        return MWUI_EVENT_TEAM;
    case SELECT_STEP_DONE:
        break;
    }
    return 0;
}

/**
 * Takes what a fighter stands on and goes on to its next step, which is heard as the step it took. The last step it has, whatever they are for a
 * person, a bot or a match in teams, makes it ready: that alone is heard as the lock, with its flash. When it starts the turn of another
 * fighter, whose cursor and portrait appear, the cue of a cursor on a new fighter is heard with it.
 * @param fighter Fighter of the match.
 * @return MOTECH_OK or the refusal of the choice, which is silent.
 */
static int lock_in(int fighter) {
    const int idle = count_idle();
    const SelectStep taken = Menu_FighterStep(fighter);
    const int status = Menu_AcceptStep(fighter);
    if (status != MOTECH_OK) {
        return status;
    }
    const bool ready = !Menu_PlayerIsChoosing(fighter), starts = count_idle() < idle;
    const unsigned turn = starts ? (unsigned)MWUI_EVENT_MOVE_SOUND : 0u;
    UI_SceneRaise(UI_LAYER_MENU, ready ? (int)((unsigned)MWUI_EVENT_CHOICE | turn) : step_event(taken));
    return status;
}

/**
 * Locks the fighter the question mark of a seat shows: it stands as in its bay again, the cursor goes to its square and it is
 * ready.
 * @param seat The seat of the page, whose fighter is not ready.
 * @return MOTECH_OK, or the refusal of the preview or the confirm.
 */
static int lock_random(int seat) {
    UI_SelectState *state = UI_SelectStateGet();
    const int fighter = Menu_FirstOnShow() + seat;
    SelectionScreenPlayer *entry = &((SelectionScreenState *)g_characterSelectionMenu)->players[fighter];
    state->cursor[seat] = UI_SELECT_ID_NONE;
    state->named = entry->number >= PACK_CHARACTER_FIRST ? entry->number - PACK_CHARACTER_FIRST : -1;
    const int status = Menu_LoadCharacterPreview(entry, fighter);
    return status == MOTECH_OK ? lock_in(fighter) : status;
}

/**
 * Answers back on character select. It goes one step back, takes the last choice of the player back, a bot before the own fighter, and
 * leaves the page for a player who made nobody ready.
 * @param fighter The fighter the player chooses for or stands on.
 * @return MOTECH_OK or the status of the screen change.
 */
static int leave_characters(int fighter) {
    if (Menu_StepBack(fighter) == MOTECH_OK || Menu_TakeChoiceBack(fighter) == MOTECH_OK) {
        return MOTECH_OK;
    }
    if (g_characterSelectionMenu) {
        (void)Selection_DestroyCharacterSelectionMenu();
    }
    const int closed = UI_ScreenClose(UI_SELECT_OWNER_CHARACTER);
    return closed != MOTECH_OK ? closed : G_PlayerFlowBeforeFighters();
}

/**
 * Answers an action on the selector of a window: left and right, the wheel or an arrow turn what is chosen for the fighter, and accept
 * or a press in its middle takes it. The pointer reaches those of every corner and moves the one of its own fighter alone.
 * @param seat The seat the player of the action chooses for, or SELECT_NOBODY.
 * @param action Solved menu action.
 * @param status Receives MOTECH_OK, or the refusal of the preview or the confirm.
 * @return True for an action of a selector.
 */
static bool act_on_selector(int seat, const MwuiAction *action, int *status) {
    const int row = action->id - UI_SELECT_ID_CHARACTER_ROW, take = action->id - UI_SELECT_ID_CHARACTER_TAKE;
    const bool rows = row >= 0 && row < UI_SELECT_SEATS, takes = take >= 0 && take < UI_SELECT_SEATS;
    *status = MOTECH_OK;
    if (!rows && !takes) {
        return false;
    }
    if (seat == SELECT_NOBODY || (takes ? take : row) != seat || !Menu_PlayerIsChoosing(Menu_FirstOnShow() + seat)) {
        return true;
    }
    const int fighter = Menu_FirstOnShow() + seat;
    if (Menu_FighterStep(fighter) == SELECT_STEP_FIGHTER) {
        return true; /* the grid chooses the fighter, and its name turns nothing */
    }
    if (action->kind == MWUI_ACT_ADJUST) {
        *status = Menu_TurnStep(fighter, action->delta < 0 ? -1 : 1);
        if (*status == MOTECH_OK) {
            UI_SceneRaise(UI_LAYER_MENU, step_event(Menu_FighterStep(fighter)));
        }
    } else if (action->kind == MWUI_ACT_ACTIVATE) {
        *status = lock_in(fighter);
    }
    return true;
}

/**
 * Moves the cursor of a seat to a character and goes on to the next step on accept.
 * @param seat The seat of the page, whose fighter is not ready.
 * @param id The id of the square, of the roster or of the cast.
 * @param accept True for a press.
 * @return MOTECH_OK, or the refusal of the choice or the confirm.
 */
static int choose_character(int seat, int id, bool accept) {
    UI_SelectState *state = UI_SelectStateGet();
    const int fighter = Menu_FirstOnShow() + seat;
    const bool pack = id >= UI_SELECT_ID_PACK_CELL;
    state->cursor[seat] = UI_SELECT_ID_NONE;
    const Pack_Character *character =
        pack ? Pack_CastByNumber(PACK_CHARACTER_FIRST + id - UI_SELECT_ID_PACK_CELL) : nullptr;
    int status = Menu_ChoosePlayerCharacter(
        fighter, pack ? UI_SELECT_ROSTER + id - UI_SELECT_ID_PACK_CELL : id - UI_SELECT_ID_CHARACTER_CELL);
    if (status == MOTECH_OK) {
        state->named = pack ? id - UI_SELECT_ID_PACK_CELL : -1;
    }
    if (status == MOTECH_OK && accept) {
        status = lock_in(fighter);
    }
    if (status != MOTECH_OK && character && character->hidden) {
        state->named = -1;
        return MOTECH_OK; /* it did not load: the page is built again without it */
    }
    return status;
}

/**
 * Answers an action on the question mark. The bay runs through every fighter while the cursor is there, and accept locks the one it
 * shows. A tap accepts with no hover before it, so the first fighter is drawn at once.
 * @param seat The seat of the page, whose fighter is not ready.
 * @param accept True for a press.
 * @return MOTECH_OK, or the refusal of the preview or the confirm.
 */
static int ask_random(int seat, bool accept) {
    UI_SelectState *state = UI_SelectStateGet();
    if (state->cursor[seat] != UI_SELECT_ID_CHARACTER_RANDOM) {
        state->cursor[seat] = UI_SELECT_ID_CHARACTER_RANDOM;
        Menu_RandomizeCharacterPreview(Menu_FirstOnShow() + seat);
    }
    state->named = -1;
    return accept ? lock_random(seat) : MOTECH_OK;
}

/**
 * Answers an action on a square of the grid. Past the choice of the character the pointer passes over the grid, and a
 * press on a portrait goes back and chooses another fighter.
 * @param seat The seat of the page, whose fighter is not ready.
 * @param id The id of the square.
 * @param accept True for a press.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for a press on an id the screen has not, or the refusal of the choice or the confirm.
 */
static int press_square(int seat, int id, bool accept) {
    const int fighter = Menu_FirstOnShow() + seat;
    const bool roster = id >= UI_SELECT_ID_CHARACTER_CELL && id < UI_SELECT_ID_CHARACTER_CELL + UI_SELECT_ROSTER;
    /* Any place a cast could have. Menu_ChoosePlayerCharacter refuses one that this cast lacks. */
    const bool pack = id >= UI_SELECT_ID_PACK_CELL && id <= UI_SELECT_ID_PACK_CELL + (PACK_CHARACTER_LAST - PACK_CHARACTER_FIRST);
    const bool portrait = roster || pack;
    if (Menu_FighterStep(fighter) != SELECT_STEP_FIGHTER) {
        if (!accept || !portrait) {
            return MOTECH_OK;
        }
        Menu_ReturnToGrid(fighter);
    }
    if (portrait) {
        return choose_character(seat, id, accept);
    }
    if (id == UI_SELECT_ID_CHARACTER_RANDOM) {
        return ask_random(seat, accept);
    }
    return accept ? MOTECH_ERR_NOT_FOUND : MOTECH_OK;
}

/**
 * Handles one character select action on the seat its player chooses for. The cursor chooses the character it stands on and accept
 * goes on through its steps (select_step.h), after which the fighter is ready. On the question mark
 * the bay runs through every fighter and accept locks the one it shows. Back goes one step back, takes
 * the last choice of the player back, and leaves the page for a player who has none.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id the screen has not, MOTECH_ERR_INVALID for no such seat, or the refusal
 *         of the choice or the confirm.
 */
static int select_character_action(const MwuiAction *action) {
    const int seat = action->seat;
    if (seat < SELECT_NOBODY || seat >= UI_SELECT_SEATS) {
        return MOTECH_ERR_INVALID;
    }
    const int fighter = Menu_FirstOnShow() + seat;
    if (action->kind == MWUI_ACT_BACK) {
        return seat == SELECT_NOBODY ? MOTECH_OK : leave_characters(fighter);
    }
    if (!g_characterSelectionMenu) {
        return MOTECH_ERR_INVALID;
    }
    int status = MOTECH_OK;
    if (act_on_selector(seat, action, &status)) {
        return status;
    }
    if (turn_category(action) || turn_ring(UI_SelectStateGet(), action)) {
        return MOTECH_OK;
    }
    if (seat == SELECT_NOBODY || !Menu_PlayerIsChoosing(fighter)) {
        return MOTECH_OK;
    }
    return press_square(seat, action->id, action->kind == MWUI_ACT_ACTIVATE);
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
 * Answers a turn of the model of the item under the cursor, which the pointer turns as it turns the slot of that item.
 * @param player The player.
 * @param action Solved menu action.
 * @return True for an action of a model.
 */
static bool turn_item(int player, const MwuiAction *action) {
    if (action->id < UI_SELECT_ID_EQUIP_ITEM_TURN || action->id >= UI_SELECT_ID_EQUIP_ITEM_TURN + SELECT_CORNERS) {
        return false;
    }
    const int corner = action->id - UI_SELECT_ID_EQUIP_ITEM_TURN;
    const EquipmentPanel *panel = &g_equipmentAndResultsScreen->panels[player];
    const bool own = corner == player % SELECT_CORNERS && Equip_PlayerIsChoosing(player);
    const bool item = panel->mode == EQUIP_MODE_FREE && panel->selection < UI_SELECT_EQUIP_COLUMNS;
    if (own && item && action->kind == MWUI_ACT_ADJUST) {
        Equip_CycleEquipmentChoice(player, action->delta);
    }
    return true;
}

/**
 * Answers an action on a slot of the own rack: the cursor goes to it, a turn or a press goes through the items and a press on OK
 * confirms, which is heard as the lock of a fighter is.
 * @param player The player, who chooses.
 * @param column The slot, UI_SELECT_EQUIP_COLUMNS for OK.
 * @param action Solved menu action.
 * @return MOTECH_OK or the refusal of the confirm.
 */
static int act_on_slot(int player, int column, const MwuiAction *action) {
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
    const int status = Equip_ConfirmSelection(player);
    if (status == MOTECH_OK) {
        UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_CHOICE);
    }
    return status;
}

/**
 * Tells whether the input of a player does nothing: the player chooses after another one, or shares a corner whose first player
 * chooses again.
 * @param player The player.
 * @return True for such a player.
 */
static bool waits_for_turn(int player) {
    const int corner = player % SELECT_CORNERS;
    const bool later = Equip_PlayerIsChoosing(player) && Equip_TurnPlayer(g_equipmentAndResultsScreen) != player;
    const bool covered = player != corner && Equip_PlayerIsChoosing(corner);
    return later || covered;
}

/**
 * Answers an action on a DEFAULT button: a press gives the player who chooses the first weapons back. A player who confirmed keeps
 * the rack as it stands.
 * @param player The player.
 * @param action Solved menu action.
 * @param status Receives MOTECH_OK, or the refusal of the reset.
 * @return True for an action of a DEFAULT button.
 */
static bool press_default(int player, const MwuiAction *action, int *status) {
    *status = MOTECH_OK;
    /* Compared before any subtraction: an id far below the buttons would overflow it. */
    if (action->id < UI_SELECT_ID_EQUIP_DEFAULT || action->id > UI_SELECT_ID_EQUIP_DEFAULT + 1) {
        return false;
    }
    const bool pressed = action->kind == MWUI_ACT_ACTIVATE && Equip_PlayerIsChoosing(player);
    if (pressed) {
        *status = Equip_ResetSelection(player);
    }
    return true;
}

/**
 * Handles one equipment select action of the player it came from, on that player's rack. The players choose one after another, and
 * one who waits for the turn moves nothing. Back takes the player's own confirm back, and leaves the page for a player who has
 * none. A player who confirmed only goes back. DEFAULT gives the player whose turn it is the first weapons back.
 * @param action Solved menu action.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND for an id the screen has not, or MOTECH_ERR_INVALID for no such player.
 */
static int select_equipment_action(const MwuiAction *action) {
    const int player = action->seat;
    if (player < 0 || player >= UI_SELECT_PLAYERS) {
        return MOTECH_ERR_INVALID;
    }
    const int corner = player % SELECT_CORNERS;
    if (waits_for_turn(player)) {
        return MOTECH_OK;
    }
    if (action->kind == MWUI_ACT_BACK) {
        return leave_racks(player);
    }
    if (g_equipmentAndResultsScreen == nullptr) {
        return MOTECH_ERR_INVALID;
    }
    int status = MOTECH_OK;
    if (press_default(player, action, &status)) {
        return status;
    }
    if (turn_item(player, action)) {
        return MOTECH_OK;
    }
    if (action->id < UI_SELECT_ID_EQUIP_ROW ||
        action->id >= UI_SELECT_ID_EQUIP_ROW + SELECT_CORNERS * UI_SELECT_EQUIP_ROWS) {
        return MOTECH_ERR_NOT_FOUND;
    }
    const int slot = action->id - UI_SELECT_ID_EQUIP_ROW;
    /* The pointer reaches every rack and turns the one of its own player alone. */
    if (slot / UI_SELECT_EQUIP_ROWS != corner || !Equip_PlayerIsChoosing(player)) {
        return MOTECH_OK;
    }
    return act_on_slot(player, slot % UI_SELECT_EQUIP_ROWS, action);
}

/**
 * Handles character select and equipment select actions, then refreshes the open screen.
 * @param owner Screen owner 7 or 8.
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
