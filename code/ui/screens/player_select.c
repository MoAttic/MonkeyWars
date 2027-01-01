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

/** The rows of the list that show at once, for one player alone and over the slots of more. */
enum { SHOWN_ALONE = 6, SHOWN_OVER_SLOTS = 4 };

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
    return state.players == 1 ? SHOWN_ALONE : SHOWN_OVER_SLOTS;
}

bool PlayerSelect_AllReady(void)
{
    return state.players > 0 && state.turn >= player_count();
}

int PlayerSelect_Active(void)
{
    return PlayerSelect_AllReady() ? player_count() - 1 : state.turn;
}

/**
 * Tells whether a number names the player the rows belong to.
 * @param player The number.
 * @return True for that player.
 */
static bool is_active(int player)
{
    return player_count() > 0 && player == PlayerSelect_Active();
}

/**
 * Tells whether a controller moves the cursor now.
 * @param seat Zero based controller.
 * @return False for a player who waits for the turn or had it.
 */
static bool drives(int seat)
{
    if (state.players == 1)
        return true; /* every controller moves the cursor of a page for one player */
    return PlayerSelect_AllReady() ? seat >= 0 && seat < player_count() : seat == state.turn;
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

bool PlayerSelect_Can(int player, int row)
{
    if (!is_active(player))
        return false;
    const PlayerSelectPhase phase = state.panel[player].phase;
    if (row == PLAYER_ROW_BACK)
        return true;
    if (row == PLAYER_ROW_CONTINUE)
        return phase == PLAYER_READY;
    if (row >= PLAYER_ROW_LETTER && row < PLAYER_ROW_COUNT)
        return phase == PLAYER_NAMING;
    if (phase != PLAYER_PICKING || row < 0)
        return false;
    if (row == PLAYER_ROW_CREATE)
        return can_create(player);
    return row == PLAYER_ROW_GUEST || can_load(player, row);
}

int PlayerSelect_Rows(int player, int rows[PLAYER_ROW_COUNT])
{
    int count = 0;
    if (player < 0 || player >= player_count())
        return 0;
    for (int place = 0; place < PAK_PLAYERS; ++place)
        if (state.panel[player].pak.name[place][0] != 0)
            rows[count++] = place;
    if (can_create(player))
        rows[count++] = PLAYER_ROW_CREATE;
    rows[count++] = PLAYER_ROW_GUEST;
    return count;
}

/**
 * Puts the row of a player in sight. GUEST, the last row, is pinned in the last place that shows, so only the rows over it scroll.
 * @param player Zero based player.
 */
static void scroll(int player)
{
    int rows[PLAYER_ROW_COUNT];
    PlayerSelectPanel *panel = &state.panel[player];
    const int count = PlayerSelect_Rows(player, rows) - 1, shown = PlayerSelect_Shown() - 1; /* without GUEST and its place */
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
 * Moves the cursor of a player who picks off a row that can no longer be taken, to the next one that can or to GO BACK.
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

/**
 * Lets the player whose turn it is pick from what the own pak holds now.
 * @param row The row to start on. One that cannot be taken gives way to the first that can.
 */
static void start_picking(int row)
{
    if (state.turn < 0 || state.turn >= PLAYER_SELECT_MOST)
        return; /* nobody picks once every player is ready */
    PlayerSelectPanel *panel = &state.panel[state.turn];
    panel->phase = PLAYER_PICKING;
    panel->row = row;
    panel->top = 0;
    panel->notice = nullptr;
    Pak_PlayersList(panel->slot, &panel->pak);
    settle(state.turn);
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
    start_picking(PLAYER_ROW_NONE);
    return MOTECH_OK;
}

int PlayerSelect_Focus(int seat)
{
    if (player_count() == 0 || !drives(seat))
        return 0;
    const int player = PlayerSelect_Active();
    const PlayerSelectPanel *panel = &state.panel[player];
    if (panel->phase == PLAYER_NAMING)
        return PlayerSelect_Id(player, panel->turns % 2 ? PLAYER_ROW_LETTER_ODD : PLAYER_ROW_LETTER);
    return PlayerSelect_Id(player, panel->row);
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

/** The letters of a name that is being typed. */
typedef struct NameLetters {
    uint32_t letter[COM_PAKNAME_LETTERS];
    int count;
} NameLetters;

/** The last place of a name. */
static constexpr int NAME_LAST = (int)COM_PAKNAME_LETTERS - 1;

/**
 * Reads the letters of the typed name.
 * @param panel The player.
 * @return Them.
 */
static NameLetters name_read(const PlayerSelectPanel *panel)
{
    NameLetters name = {0};
    const size_t size = strlen(panel->name);
    for (size_t at = 0; at < size && name.count <= NAME_LAST;)
        name.letter[name.count++] = Com_Utf8Next(panel->name, size, &at);
    return name;
}

/**
 * Writes the letters of the typed name back.
 * @param panel The player.
 * @param name Them, each one of a pak name.
 */
static void name_write(PlayerSelectPanel *panel, const NameLetters *name)
{
    size_t length = 0;
    memset(panel->name, 0, sizeof panel->name);
    for (int i = 0; i < name->count; ++i)
        length += Com_Utf8Put(name->letter[i], panel->name + length);
}

/**
 * Turns the letter at the cursor of a name.
 * @param panel The player.
 * @param delta Plus one for the next letter, minus one for the one before.
 */
static void name_turn(PlayerSelectPanel *panel, int delta)
{
    NameLetters name = name_read(panel);
    if (panel->cursor < name.count)
        name.letter[panel->cursor] = Com_PakNameStep(name.letter[panel->cursor], delta);
    else
        name.letter[name.count++] = 'A';
    name_write(panel, &name);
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
    else if (delta > 0 && panel->cursor < NAME_LAST)
        ++panel->cursor;
    NameLetters name = name_read(panel);
    while (name.count <= panel->cursor)
        name.letter[name.count++] = 'A';
    name_write(panel, &name);
}

/**
 * Types a letter at the cursor of a name and moves on, up to the last place.
 * @param panel The player.
 * @param letter A letter of the order.
 */
static void name_type(PlayerSelectPanel *panel, uint32_t letter)
{
    NameLetters name = name_read(panel);
    name.letter[panel->cursor] = letter;
    if (name.count <= panel->cursor)
        name.count = panel->cursor + 1;
    name_write(panel, &name);
    if (panel->cursor < NAME_LAST)
        ++panel->cursor;
}

/**
 * Takes back the letter at the cursor and all after it, or the one before when the cursor stands on an empty place.
 * @param panel The player.
 */
static void name_erase(PlayerSelectPanel *panel)
{
    NameLetters name = name_read(panel);
    if (panel->cursor >= name.count && panel->cursor > 0)
        --panel->cursor;
    name.count = panel->cursor;
    name_write(panel, &name);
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
    MoTechUtf8 name = {};
    int status = motech_utf8_view(panel->name, length, &name);
    if (status == MOTECH_OK)
        status = Pak_PlayerCreate(panel->slot, name, &place);
    if (status < 0) {
        PlayerSelect_Refuse(player, "NOT SAVED");
        return;
    }
    Pak_PlayersList(panel->slot, &panel->pak);
    *answer = (PlayerSelectAnswer){.wish = PLAYER_WISH_PICK, .player = player, .pick = place};
}

/**
 * Undoes one step: out of the name, to the turn of the player who picked last, or out of the page. A player who picks again starts on
 * the row taken before.
 * @param answer Receives the wish to leave.
 */
static void back(PlayerSelectAnswer *answer)
{
    PlayerSelectPanel *panel = &state.panel[PlayerSelect_Active()];
    if (panel->phase == PLAYER_NAMING) {
        start_picking(PLAYER_ROW_NONE);
        return;
    }
    if (panel->phase == PLAYER_PICKING && state.turn == 0) {
        answer->wish = PLAYER_WISH_LEAVE;
        return;
    }
    if (panel->phase == PLAYER_PICKING)
        *panel = (PlayerSelectPanel){.slot = panel->slot};
    if (state.turn < 1)
        return;
    --state.turn;
    const int pick = state.panel[state.turn].pick;
    start_picking(pick == PLAYER_PICK_GUEST ? PLAYER_ROW_GUEST : pick);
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
        back(answer);
        break;
    case PLAYER_ROW_CONTINUE:
        answer->wish = PLAYER_WISH_CONTINUE;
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
    if (panel->phase == PLAYER_NAMING)
        return;
    panel->row = row;
    if (panel->phase == PLAYER_PICKING)
        scroll(player);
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
    if (!PlayerSelect_Can(player, row))
        return MOTECH_ERR_NOT_FOUND;
    if (action->kind == MWUI_ACT_FOCUS) {
        move(player, row);
        return MOTECH_OK;
    }
    if (action->kind == MWUI_ACT_ACTIVATE)
        press(player, row, answer);
    else if (row == PLAYER_ROW_LETTER || row == PLAYER_ROW_LETTER_ODD)
        name_move(&state.panel[player], action->delta);
    return MOTECH_OK;
}

/**
 * Tells whether a controller has to wait. The registry sends no input of one that does, so an action of the first seat out of its turn
 * is the pointer.
 * @param seat The seat of the controller.
 * @return True for one that has to wait.
 */
static bool seat_waits(int seat)
{
    if (player_count() == 0)
        return true;
    return seat != 0 && !drives(seat);
}

int PlayerSelect_Act(const MwuiAction *action, PlayerSelectAnswer *answer)
{
    if (!action || !answer)
        return MOTECH_ERR_INVALID;
    *answer = (PlayerSelectAnswer){0};
    const bool waits = seat_waits(action->seat);
    switch (action->kind) {
    case MWUI_ACT_NONE:
        return MOTECH_OK;
    case MWUI_ACT_BACK:
        if (waits)
            return MOTECH_OK;
        state.panel[PlayerSelect_Active()].notice = nullptr;
        back(answer);
        return MOTECH_OK;
    case MWUI_ACT_FOCUS:
        if (action->id == 0) /* the pointer left every row: the cursors stay */
            return MOTECH_OK;
        break;
    case MWUI_ACT_ACTIVATE:
    case MWUI_ACT_ADJUST:
        break;
    case MWUI_ACT_LEVEL:
    case MWUI_ACT_PAGE:
    default:
        return MOTECH_ERR_INVALID;
    }
    if (waits)
        return MOTECH_OK;
    return action->id > 0 ? row_act(action, answer) : MOTECH_ERR_NOT_FOUND;
}

int PlayerSelect_Typist(void)
{
    const int player = PlayerSelect_Active();
    if (player_count() == 0 || player < 0 || player >= PLAYER_SELECT_MOST)
        return -1;
    return state.panel[player].phase == PLAYER_NAMING ? player : -1;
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
        name_type(panel, (uint32_t)key->ch);
        break;
    case UI_NAME_KEY_BACKSPACE:
        name_erase(panel);
        break;
    case NAME_KEY_CONFIRM:
        name_done(player, answer);
        break;
    case UI_NAME_KEY_CANCEL:
        back(answer);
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
    while (PlayerSelect_Typist() == player && name_entry_take(player, &key)) {
        key_apply(player, &key, answer);
        changed = true;
        if (answer->wish != PLAYER_WISH_NOTHING)
            break;
    }
    return changed;
}

void PlayerSelect_Ready(int player, int pick)
{
    if (PlayerSelect_AllReady() || !is_active(player))
        return;
    PlayerSelectPanel *panel = &state.panel[player];
    panel->phase = PLAYER_READY;
    panel->pick = pick;
    panel->notice = nullptr;
    ++state.turn;
    if (PlayerSelect_AllReady())
        panel->row = PLAYER_ROW_CONTINUE;
    else
        start_picking(PLAYER_ROW_NONE);
}

void PlayerSelect_Refuse(int player, const char *why)
{
    if (PlayerSelect_AllReady() || !is_active(player))
        return;
    start_picking(PLAYER_ROW_NONE);
    state.panel[player].notice = why;
    UI_SceneRaise(UI_LAYER_MENU, MWUI_EVENT_REFUSE);
}
