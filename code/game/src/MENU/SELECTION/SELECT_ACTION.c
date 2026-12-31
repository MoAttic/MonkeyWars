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
extern void Equip_SelectEquipmentColumn(s32 player, s32 column);
extern void Equip_CycleEquipmentChoice(s32 player, s32 step);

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
    const bool plain = asks || slot->leveled;
    const int earned = plain ? 1 : Menu_CountCostumes(fighter, slot->number);
    const int costumes = earned > UI_SELECT_COSTUMES ? UI_SELECT_COSTUMES : earned;
    state->seat[seat] = (UI_SelectSeat){.seated = true,
                                        .choosing = choosing,
                                        .idle = Menu_FighterIsIdle(fighter),
                                        .number = fighter + 1,
                                        .step = Menu_FighterStep(fighter),
                                        .team = slot->team,
                                        .leveled = slot->leveled,
                                        .level = slot->level,
                                        .cell = Fighter_Cell(slot->number),
                                        .costume = plain ? 0 : slot->choice,
                                        .costumes = costumes};
    for (int level = 0; slot->leveled && level < UI_SELECT_LEVELS; level++) {
        state->seat[seat].levels[level] = Join_PlaysTier(slot->number, level);
    }
    name_seat(&state->seat[seat], asks, slot->number);
    /* The seats whose bay the game draws into: a fighter who is chosen and one who is ready. */
    const bool drawn = slot->selectionState == 1 || slot->selectionState == 3;
    state->waiting[seat] = drawn && Menu_BayWaits(seat);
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
    for (int player = 0; player < UI_SELECT_PLAYERS; player++) {
        state->drives[player] = Menu_DrivenSeat(player);
    }
    state->teams = menu ? menu->teams : 0;
    Menu_LeaveHiddenCharacters();
    Menu_OpenCharacters(state->open);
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
 * Copies the loadout of every seated player, each item by its badge and the one under the cursor by its name. An empty slot has
 * the badge -1 and no name.
 * @param state Receives them.
 */
static void snapshot_loadouts(UI_SelectState *state) {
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
        loadout->column = panel->selection;
        for (int column = 0; column < UI_SELECT_EQUIP_COLUMNS && !loadout->fixed; column++) {
            EquipItem item;
            if (panel->values[column] < 0) {
                loadout->badge[column] = -1; /* an empty slot of a run stays empty */
                continue;
            }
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

/** Counts the fighters whose turn has not come. */
static int count_idle(void) {
    int idle = 0;
    for (int fighter = 0; fighter < COM_SEAT_MAX; fighter++) {
        idle += Menu_FighterIsIdle(fighter);
    }
    return idle;
}

/**
 * Takes what a fighter stands on, goes on to its next step and lets it be heard. When that starts the turn of another fighter, whose
 * cursor and portrait appear, the cue of a cursor on a new fighter is heard with it.
 * @param fighter Fighter of the match.
 * @return MOTECH_OK or the refusal of the choice, which is silent.
 */
static int lock_in(int fighter) {
    const int idle = count_idle();
    const int status = Menu_AcceptStep(fighter);
    if (status == MOTECH_OK) {
        const bool starts = count_idle() < idle;
        const unsigned turn = starts ? (unsigned)MWUI_EVENT_MOVE_SOUND : 0u;
        UI_SceneRaise(UI_LAYER_MENU, (int)((unsigned)MWUI_EVENT_CHOICE | turn));
    }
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
 * Answers the skins strap. A cursor that moves onto it leaves the portraits. A press turns the costume and moves no cursor, since the
 * options input presses the strap from any square. The question mark and a bot of a match offer no costume.
 * @param seat The seat of the page, whose fighter is not ready.
 * @param press True for a press, false for a cursor that moved there.
 * @return MOTECH_OK, or the refusal of the costume.
 */
static int press_strap(int seat, bool press) {
    UI_SelectState *state = UI_SelectStateGet();
    const int fighter = Menu_FirstOnShow() + seat;
    const SelectionScreenPlayer *entry = &((const SelectionScreenState *)g_characterSelectionMenu)->players[fighter];
    if (press) {
        const bool plain = entry->leveled || state->cursor[seat] == UI_SELECT_ID_CHARACTER_RANDOM;
        return plain ? MOTECH_OK : Menu_StepPlayerCostume(fighter, 1);
    }
    state->cursor[seat] = UI_SELECT_ID_CHARACTER_COSTUME;
    state->named = -1;
    return MOTECH_OK;
}

/**
 * Answers an action on a level of the selector of a bot. In the level step the cursor sets the level and accept takes it.
 * @param seat The seat the player chooses for.
 * @param plate The plate, counted through every seat.
 * @param accept True for a press.
 * @return MOTECH_OK or the refusal of the confirm.
 */
static int press_plate(int seat, int plate, bool accept) {
    const int fighter = Menu_FirstOnShow() + seat;
    const bool own = plate / UI_SELECT_LEVELS == seat;
    if (!own || Menu_FighterStep(fighter) != SELECT_STEP_LEVEL) {
        return MOTECH_OK;
    }
    const bool set = Menu_SetBotLevel(fighter, plate % UI_SELECT_LEVELS) == MOTECH_OK;
    return set && accept ? lock_in(fighter) : MOTECH_OK;
}

/**
 * Answers an action on the emblem of a team. In the team step the cursor sets the team and accept takes it.
 * @param seat The seat the player chooses for.
 * @param emblem The emblem, counted through every corner.
 * @param accept True for a press.
 * @return MOTECH_OK or the refusal of the confirm.
 */
static int press_emblem(int seat, int emblem, bool accept) {
    const int fighter = Menu_FirstOnShow() + seat;
    const bool own = emblem / UI_SELECT_TEAMS == seat % SELECT_CORNERS;
    if (!own || Menu_FighterStep(fighter) != SELECT_STEP_TEAM) {
        return MOTECH_OK;
    }
    const bool set = Menu_SetFighterTeam(fighter, emblem % UI_SELECT_TEAMS) == MOTECH_OK;
    return set && accept ? lock_in(fighter) : MOTECH_OK;
}

/**
 * Answers a press on an arrow of a selector: it turns the level or the skin of the fighter by one and moves no cursor.
 * @param seat The seat the player of the action chooses for, or SELECT_NOBODY.
 * @param action Solved menu action.
 * @return True for an action of an arrow.
 */
static bool press_arrow(int seat, const MwuiAction *action) {
    const int level = action->id - UI_SELECT_ID_CHARACTER_LEVEL_TURN, skin = action->id - UI_SELECT_ID_CHARACTER_SKIN_TURN;
    const bool levels = level >= 0 && level < 2 * UI_SELECT_SEATS, skins = skin >= 0 && skin < 2 * UI_SELECT_SEATS;
    if (!levels && !skins) {
        return false;
    }
    const int arrow = levels ? level : skin; /* two for each seat, the one back and the one on */
    const int way = arrow % 2 != 0 ? 1 : -1;
    const int fighter = Menu_FirstOnShow() + seat;
    const bool own = seat != SELECT_NOBODY && arrow / 2 == seat;
    const SelectStep step = levels ? SELECT_STEP_LEVEL : SELECT_STEP_FIGHTER;
    if (!own || action->kind != MWUI_ACT_ACTIVATE || Menu_FighterStep(fighter) != step) {
        return true;
    }
    if (skins) {
        (void)Menu_StepPlayerCostume(fighter, way);
        return true;
    }
    const UI_SelectSeat *entry = &UI_SelectStateGet()->seat[seat];
    (void)Menu_SetBotLevel(fighter, UI_SelectLevelBeside(entry->levels, entry->level, way));
    return true;
}

/**
 * Answers an action on a plate or an emblem. The pointer reaches those of every corner and moves the ones of its own fighter alone.
 * @param seat The seat the player of the action chooses for, or SELECT_NOBODY.
 * @param action Solved menu action.
 * @param status Receives MOTECH_OK or the refusal of the confirm.
 * @return True for an action of a plate or an emblem.
 */
static bool press_step(int seat, const MwuiAction *action, int *status) {
    const int plate = action->id - UI_SELECT_ID_CHARACTER_LEVEL, emblem = action->id - UI_SELECT_ID_CHARACTER_TEAM;
    const bool level = plate >= 0 && plate < UI_SELECT_SEATS * UI_SELECT_LEVELS;
    const bool team = emblem >= 0 && emblem < SELECT_CORNERS * UI_SELECT_TEAMS;
    const bool accept = action->kind == MWUI_ACT_ACTIVATE;
    *status = MOTECH_OK;
    if (!level && !team) {
        return false;
    }
    if (seat != SELECT_NOBODY) {
        *status = level ? press_plate(seat, plate, accept) : press_emblem(seat, emblem, accept);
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
 * Answers an action on a square of the grid or on the strap. While a level or a team is chosen the pointer passes over the grid, and a
 * press on a portrait goes back and chooses another fighter.
 * @param seat The seat of the page, whose fighter is not ready.
 * @param id The id of the square or the strap.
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
    if (id == UI_SELECT_ID_CHARACTER_COSTUME) {
        return press_strap(seat, accept);
    }
    return accept ? MOTECH_ERR_NOT_FOUND : MOTECH_OK;
}

/**
 * Handles one character select action on the seat its player chooses for. The cursor chooses the character it stands on and accept
 * goes on to the level of a bot, then to the team where the match plays in teams, and then the fighter is ready. On the question mark
 * the bay runs through every fighter and accept locks the one it shows. The strap turns the costume. Back goes one step back, takes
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
    if (turn_ring(UI_SelectStateGet(), action) || press_arrow(seat, action)) {
        return MOTECH_OK;
    }
    if (press_step(seat, action, &status)) {
        return status;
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
 * confirms.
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
    return action->kind == MWUI_ACT_ACTIVATE ? Equip_ConfirmSelection(player) : MOTECH_OK;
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
    const int corner = player % SELECT_CORNERS;
    if (player != corner && Equip_PlayerIsChoosing(corner)) {
        return MOTECH_OK; /* the corner still belongs to the first player there */
    }
    if (action->kind == MWUI_ACT_BACK) {
        return leave_racks(player);
    }
    if (g_equipmentAndResultsScreen == nullptr) {
        return MOTECH_ERR_INVALID;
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
