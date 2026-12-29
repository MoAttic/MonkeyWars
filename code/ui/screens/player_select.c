/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The state of Player Select. See player_select.h.
 */
#include "ui/screens/player_select.h"

#include <string.h>

#include "input/in_pak.h"
#include "motech/status.h"
#include "ui/name_entry.h"
#include "ui/ui_scene.h"

/** The rows of a list that show at once, in the square of one player and in a corner. */
enum { SHOWN_IN_SQUARE = 5, SHOWN_IN_CORNER = 3 };

static PlayerSelectState state;

PlayerSelectState *PlayerSelect_State(void)
{
    return &state;
}

/**
 * Counts the players of the page.
 * @return The count, never more than there is room for.
 */
static int player_count(void)
{
    return state.players < PLAYER_SELECT_MOST ? state.players : PLAYER_SELECT_MOST;
}

int PlayerSelect_Shown(void)
{
    return state.players == 1 ? SHOWN_IN_SQUARE : SHOWN_IN_CORNER;
}

/**
 * Tells whether a number names a player of the page.
 * @param player The number.
 * @return True for a player.
 */
static bool is_player(int player)
{
    return player >= 0 && player < player_count();
}

/**
 * Tells whether a player has a corner or the square.
 * @param player Zero based player.
 * @return False for one who waits and for one whose corner went on to the next.
 */
static bool has_corner(int player)
{
    if (!is_player(player) || state.panel[player].phase == PLAYER_WAITING)
        return false;
    const int next = player + PLAYER_SELECT_CORNERS;
    if (next >= PLAYER_SELECT_MOST || next >= state.players)
        return true;
    return state.panel[next].phase == PLAYER_WAITING;
}

int PlayerSelect_Corner(int corner)
{
    for (int player = corner; corner >= 0 && corner < PLAYER_SELECT_CORNERS && player < player_count();
         player += PLAYER_SELECT_CORNERS)
        if (has_corner(player))
            return player;
    return -1;
}

/**
 * Tells whether another player took a place of the pak this one reads.
 * @param player Zero based player.
 * @param place The place.
 * @return True for a player who is taken.
 */
static bool taken(int player, int place)
{
    for (int other = 0; other < player_count(); ++other) {
        const PlayerSelectPanel *panel = &state.panel[other];
        const bool holds = other != player && panel->phase == PLAYER_READY && panel->pick == place;
        if (holds && IN_PakShared(panel->slot, state.panel[player].slot))
            return true;
    }
    return false;
}

/**
 * Tells whether a player can make a new one on the own pak.
 * @param player Zero based player.
 * @return True for a pak with room.
 */
static bool can_create(int player)
{
    const PakPlayers *pak = &state.panel[player].pak;
    return pak->condition == PAK_USABLE && pak->room;
}

/**
 * Tells whether a player can take a place of the own pak.
 * @param player Zero based player.
 * @param place The place.
 * @return True for a player nobody took.
 */
static bool can_load(int player, int place)
{
    if (place < 0 || place >= PAK_PLAYERS)
        return false;
    return state.panel[player].pak.name[place][0] != 0 && !taken(player, place);
}

/**
 * Tells whether a player can go on as a guest, which takes a pak that offers nothing else.
 * @param player Zero based player.
 * @return True for a guest.
 */
static bool can_guest(int player)
{
    if (can_create(player))
        return false;
    for (int place = 0; place < PAK_PLAYERS; ++place)
        if (can_load(player, place))
            return false;
    return true;
}

bool PlayerSelect_Can(int player, int row)
{
    if (!has_corner(player))
        return false;
    const PlayerSelectPhase phase = state.panel[player].phase;
    if (row == PLAYER_ROW_BACK)
        return true;
    if (row >= PLAYER_ROW_LETTER && row < PLAYER_ROW_COUNT)
        return phase == PLAYER_NAMING;
    if (phase != PLAYER_PICKING || row < 0)
        return false;
    if (row == PLAYER_ROW_CREATE)
        return can_create(player);
    return row == PLAYER_ROW_GUEST ? can_guest(player) : can_load(player, row);
}

int PlayerSelect_Rows(int player, int rows[PLAYER_ROW_COUNT])
{
    int count = 0;
    if (!is_player(player))
        return 0;
    for (int place = 0; place < PAK_PLAYERS; ++place)
        if (state.panel[player].pak.name[place][0] != 0)
            rows[count++] = place;
    if (can_create(player))
        rows[count++] = PLAYER_ROW_CREATE;
    if (can_guest(player))
        rows[count++] = PLAYER_ROW_GUEST;
    return count;
}

/**
 * Puts the row of a player in sight.
 * @param player Zero based player.
 */
static void scroll(int player)
{
    int rows[PLAYER_ROW_COUNT];
    PlayerSelectPanel *panel = &state.panel[player];
    const int count = PlayerSelect_Rows(player, rows), shown = PlayerSelect_Shown();
    for (int i = 0; i < count; ++i) {
        if (rows[i] != panel->row)
            continue;
        if (i < panel->top)
            panel->top = i;
        else if (i >= panel->top + shown)
            panel->top = i - shown + 1;
    }
    const int last = count > shown ? count - shown : 0;
    panel->top = panel->top > last ? last : panel->top;
}

/**
 * Moves the cursor of a player who picks off a row that can no longer be taken, to the next one that can or to BACK.
 * @param player Zero based player.
 */
static void settle(int player)
{
    int rows[PLAYER_ROW_COUNT];
    PlayerSelectPanel *panel = &state.panel[player];
    if (panel->phase != PLAYER_PICKING)
        return;
    const int count = PlayerSelect_Rows(player, rows);
    int at = 0;
    while (at < count && rows[at] != panel->row)
        ++at;
    if (panel->row != PLAYER_ROW_BACK && !PlayerSelect_Can(player, panel->row)) {
        panel->row = PLAYER_ROW_BACK;
        for (int i = 0; i < count && panel->row == PLAYER_ROW_BACK; ++i) {
            const int row = rows[(at + i) % count];
            if (PlayerSelect_Can(player, row))
                panel->row = row;
        }
    }
    scroll(player);
}

/** Settles the cursor of every player. */
static void settle_all(void)
{
    for (int player = 0; player < player_count(); ++player)
        settle(player);
}

/**
 * Lets a player pick from what the own pak holds now, from the first row on.
 * @param player Zero based player.
 */
static void start_picking(int player)
{
    PlayerSelectPanel *panel = &state.panel[player];
    panel->phase = PLAYER_PICKING;
    panel->row = PLAYER_ROW_NONE;
    panel->top = 0;
    panel->notice = nullptr;
    Pak_PlayersList(panel->slot, &panel->pak);
    settle(player);
}

int PlayerSelect_Begin(int players, int slot)
{
    const bool players_ok = players >= 1 && players <= PLAYER_SELECT_MOST;
    const bool slot_ok = slot >= 0 && slot < IN_PAK_SLOTS;
    if (!players_ok || !slot_ok)
        return MOTECH_ERR_INVALID;
    state = (PlayerSelectState){.players = players};
    for (int player = 0; player < players; ++player)
        state.panel[player].slot = players == 1 ? slot : player;
    for (int player = 0; player < players && player < PLAYER_SELECT_CORNERS; ++player)
        start_picking(player);
    return MOTECH_OK;
}

int PlayerSelect_Focus(int player)
{
    /* Every controller moves the one cursor of a page for one player. */
    const int who = state.players == 1 ? 0 : player;
    if (!has_corner(who))
        return 0;
    const PlayerSelectPanel *panel = &state.panel[who];
    if (panel->phase == PLAYER_NAMING)
        return PlayerSelect_Id(who, panel->turns % 2 ? PLAYER_ROW_LETTER_ODD : PLAYER_ROW_LETTER);
    return PlayerSelect_Id(who, panel->row);
}

/**
 * Opens the name entry of a player. A new name starts at A.
 * @param panel The player.
 */
static void name_open(PlayerSelectPanel *panel)
{
    panel->phase = PLAYER_NAMING;
    memset(panel->name, 0, sizeof panel->name);
    panel->name[0] = 'A';
    panel->cursor = 0;
}

/**
 * Turns the letter at the cursor of a name.
 * @param panel The player.
 * @param delta Plus one for the next letter, minus one for the one before.
 */
static void name_turn(PlayerSelectPanel *panel, int delta)
{
    char *letter = &panel->name[panel->cursor];
    *letter = *letter == '\0' ? 'A' : Pak_LetterStep(*letter, delta);
    ++panel->turns;
}

/**
 * Moves the cursor of a name one place. A place never visited starts at A.
 * @param panel The player.
 * @param delta Below zero for left, else right.
 */
static void name_move(PlayerSelectPanel *panel, int delta)
{
    if (delta < 0 && panel->cursor > 0)
        --panel->cursor;
    else if (delta > 0 && panel->cursor < PAK_NAME_CHARS - 1)
        ++panel->cursor;
    if (panel->name[panel->cursor] == '\0')
        panel->name[panel->cursor] = 'A';
}

/**
 * Types a character at the cursor of a name and moves on, up to the last place.
 * @param panel The player.
 * @param letter A character of the order.
 */
static void name_type(PlayerSelectPanel *panel, char letter)
{
    panel->name[panel->cursor] = letter;
    if (panel->cursor < PAK_NAME_CHARS - 1)
        ++panel->cursor;
}

/**
 * Takes back the letter at the cursor and all after it, or the one before when the cursor stands on an empty place.
 * @param panel The player.
 */
static void name_erase(PlayerSelectPanel *panel)
{
    if (panel->name[panel->cursor] == '\0' && panel->cursor > 0)
        --panel->cursor;
    memset(panel->name + panel->cursor, 0, sizeof panel->name - (size_t)panel->cursor);
}

/**
 * Makes the player of the typed name on the pak and asks the game to load it.
 * @param player Zero based player.
 * @param answer Receives the pick.
 */
static void name_done(int player, PlayerSelectAnswer *answer)
{
    PlayerSelectPanel *panel = &state.panel[player];
    int place = 0;
    size_t length = strlen(panel->name);
    while (length > 0 && panel->name[length - 1] == ' ')
        panel->name[--length] = '\0';
    if (length == 0) {
        name_open(panel);
        panel->notice = "A NAME NEEDS A LETTER";
        return;
    }
    const int status = Pak_PlayerCreate(panel->slot, panel->name, &place);
    if (status < 0) {
        PlayerSelect_Refuse(player, "COULD NOT BE SAVED");
        return;
    }
    for (int other = 0; other < player_count(); ++other)
        if (state.panel[other].phase != PLAYER_WAITING && IN_PakShared(state.panel[other].slot, panel->slot))
            Pak_PlayersList(state.panel[other].slot, &state.panel[other].pak);
    *answer = (PlayerSelectAnswer){.wish = PLAYER_WISH_PICK, .player = player, .pick = place};
}

/**
 * Takes the back action of a player: out of the name, back to picking, or out of the page. A player who took over a corner
 * gives it back.
 * @param player Zero based player.
 * @param answer Receives the wish to leave.
 */
static void back(int player, PlayerSelectAnswer *answer)
{
    PlayerSelectPanel *panel = &state.panel[player];
    const int before = player - PLAYER_SELECT_CORNERS;
    if (panel->phase != PLAYER_PICKING) {
        start_picking(player);
    } else if (before >= 0) {
        panel->phase = PLAYER_WAITING;
        start_picking(before);
    } else {
        answer->wish = PLAYER_WISH_LEAVE;
    }
    settle_all();
}

/**
 * Takes a press of a row.
 * @param player Zero based player.
 * @param row The row, which can be taken.
 * @param answer Receives what the game has to do.
 */
static void press(int player, int row, PlayerSelectAnswer *answer)
{
    PlayerSelectPanel *panel = &state.panel[player];
    panel->notice = nullptr;
    switch (row) {
    case PLAYER_ROW_BACK:
        back(player, answer);
        break;
    case PLAYER_ROW_CREATE:
        name_open(panel);
        break;
    case PLAYER_ROW_GUEST:
        *answer = (PlayerSelectAnswer){.wish = PLAYER_WISH_PICK, .player = player, .pick = PLAYER_PICK_GUEST};
        break;
    case PLAYER_ROW_LETTER_UP:
    case PLAYER_ROW_ARROW_UP:
        name_turn(panel, 1);
        break;
    case PLAYER_ROW_LETTER_DOWN:
    case PLAYER_ROW_ARROW_DOWN:
        name_turn(panel, -1);
        break;
    case PLAYER_ROW_ARROW_LEFT:
    case PLAYER_ROW_ARROW_RIGHT:
        name_move(panel, row == PLAYER_ROW_ARROW_LEFT ? -1 : 1);
        break;
    case PLAYER_ROW_LETTER:
    case PLAYER_ROW_LETTER_ODD:
    case PLAYER_ROW_DONE:
        name_done(player, answer);
        break;
    default:
        *answer = (PlayerSelectAnswer){.wish = PLAYER_WISH_PICK, .player = player, .pick = row};
        break;
    }
}

/**
 * Takes the move of a cursor to a row. The rows above and below a letter turn it and leave the cursor where it was.
 * @param player Zero based player.
 * @param row The row, which can be taken.
 */
static void move(int player, int row)
{
    PlayerSelectPanel *panel = &state.panel[player];
    if (row == PLAYER_ROW_LETTER_UP || row == PLAYER_ROW_LETTER_DOWN)
        name_turn(panel, row == PLAYER_ROW_LETTER_UP ? 1 : -1);
    if (panel->phase != PLAYER_PICKING)
        return;
    panel->row = row;
    scroll(player);
}

/**
 * Takes the back button of a controller.
 * @param seat The controller.
 * @param answer Receives the wish to leave.
 */
static void back_button(int seat, PlayerSelectAnswer *answer)
{
    const int player = state.players == 1 ? 0 : seat;
    if (!has_corner(player))
        return;
    state.panel[player].notice = nullptr;
    back(player, answer);
}

/**
 * Takes an action of a row.
 * @param action The action, whose id is above zero.
 * @param answer Receives what the game has to do.
 * @return MOTECH_OK, or MOTECH_ERR_NOT_FOUND for a row nobody has now.
 */
static int row_act(const MwuiAction *action, PlayerSelectAnswer *answer)
{
    const int player = (action->id - 1) / PLAYER_ROW_COUNT, row = (action->id - 1) % PLAYER_ROW_COUNT;
    if (!is_player(player))
        return MOTECH_ERR_NOT_FOUND;
    PlayerSelectPanel *panel = &state.panel[player];
    if (!PlayerSelect_Can(player, row))
        return panel->phase == PLAYER_READY ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
    if (action->kind == MWUI_ACT_FOCUS) {
        move(player, row);
        return MOTECH_OK;
    }
    /* A cursor stays with its own player, so this one is the pointer: the keyboard types for the name it was put on. */
    if (panel->phase == PLAYER_NAMING && action->seat != player)
        state.typist = player;
    if (action->kind == MWUI_ACT_ACTIVATE)
        press(player, row, answer);
    else if (row == PLAYER_ROW_LETTER || row == PLAYER_ROW_LETTER_ODD)
        name_move(panel, action->delta);
    return MOTECH_OK;
}

int PlayerSelect_Act(const MwuiAction *action, PlayerSelectAnswer *answer)
{
    if (!action || !answer)
        return MOTECH_ERR_INVALID;
    *answer = (PlayerSelectAnswer){0};
    switch (action->kind) {
    case MWUI_ACT_NONE:
        return MOTECH_OK;
    case MWUI_ACT_BACK:
        back_button(action->seat, answer);
        return MOTECH_OK;
    case MWUI_ACT_FOCUS:
        if (action->id == 0) /* the pointer left every row: the cursors stay */
            return MOTECH_OK;
        break;
    case MWUI_ACT_ACTIVATE:
    case MWUI_ACT_ADJUST:
        break;
    default:
        return MOTECH_ERR_INVALID;
    }
    return action->id > 0 ? row_act(action, answer) : MOTECH_ERR_NOT_FOUND;
}

/**
 * Tells whether a player types a name.
 * @param player Zero based player.
 * @return True in the name entry.
 */
static bool names(int player)
{
    return has_corner(player) && state.panel[player].phase == PLAYER_NAMING;
}

int PlayerSelect_Typist(void)
{
    if (names(state.typist))
        return state.typist;
    return names(0) ? 0 : -1;
}

/**
 * Applies one typed key to the name of a player.
 * @param player Zero based player, who types a name.
 * @param key The key.
 * @param answer Receives what the game has to do.
 */
static void key_apply(int player, const NameKey *key, PlayerSelectAnswer *answer)
{
    PlayerSelectPanel *panel = &state.panel[player];
    panel->notice = nullptr;
    switch (key->kind) {
    case NAME_KEY_CHAR:
        name_type(panel, (char)key->ch);
        break;
    case UI_NAME_KEY_BACKSPACE:
        name_erase(panel);
        break;
    case NAME_KEY_CONFIRM:
        name_done(player, answer);
        break;
    case UI_NAME_KEY_CANCEL:
        back(player, answer);
        break;
    default:
        break;
    }
}

bool PlayerSelect_Keys(PlayerSelectAnswer *answer)
{
    NameKey key;
    bool changed = false;
    const int player = PlayerSelect_Typist();
    *answer = (PlayerSelectAnswer){0};
    name_entry_set_active(player < 0 ? 0u : 1u << (unsigned)player);
    if (player < 0)
        return false;
    /* A key that ends the name leaves the rest to whatever follows. */
    while (names(player) && name_entry_take(player, &key)) {
        key_apply(player, &key, answer);
        changed = true;
        if (answer->wish != PLAYER_WISH_NOTHING)
            break;
    }
    return changed;
}

void PlayerSelect_Ready(int player, int pick)
{
    if (!is_player(player))
        return;
    PlayerSelectPanel *panel = &state.panel[player];
    panel->phase = PLAYER_READY;
    panel->pick = pick;
    panel->row = pick == PLAYER_PICK_GUEST ? PLAYER_ROW_GUEST : pick;
    panel->notice = nullptr;
    scroll(player);
    const int next = player + PLAYER_SELECT_CORNERS;
    if (next < player_count())
        start_picking(next);
    settle_all();
}

void PlayerSelect_Refuse(int player, const char *why)
{
    if (!is_player(player))
        return;
    start_picking(player);
    state.panel[player].notice = why;
    UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_REFUSE);
}

bool PlayerSelect_AllReady(void)
{
    for (int player = 0; player < player_count(); ++player)
        if (state.panel[player].phase != PLAYER_READY)
            return false;
    return state.players > 0;
}
