/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The player, bindings, input device and assignment screens as UI_Scene trees over the config binds.
 *
 * Screens 5, 20003, 20004, 20013, 20017, 20022, 20023 and 20031. Every tree is built from nodes alone: the design size
 * comes from the scene and the placement from the solved boxes. The words and values of the rows are read live through
 * the text callback, so a bind or a tuning row edited by the game side shows on the next emit without a rebuild.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/in_actions.h"
#include "input/in_control_labels.h"
#include "input/in_keyboard.h"
#include "input/in_pad.h"
#include "input/in_seat.h"
#include "input/in_tune.h"
#include "motech/status.h"
#include "ui/binding_menu.h"
#include "ui/screens/players_state.h"
#include "ui/screens/rom_text.h"

enum {
    GAME_PAGES = IN_BIND_CAMERA + 1,
    TEXT_SLOTS = 16,
    TEXT_BYTES = 96,
    KEYS_SHOWN = 3,
    SLIDER_STEPS = 20,
    LIST_NODES = PLAYERS_MAX_ROWS + 6,
    SCREEN_COUNT = 8
};

/**
 * Display words of the fixed keys. A row with rom_id 0 is a port word of the binding pages (20003, 20004, 20013, 20017,
 * 20022 and 20023): the cartridge has no binding, device or rebind strings, and its lone PLAYER is a fragment of a
 * longer sentence.
 */
static const struct {
    const char *key;
    int rom_id;
    const char *text;
} words[] = {
    {"players.player", 0, "PLAYER"},
    {"players.bindings", 0, "GAME BINDINGS"},
    {"players.menu", 0, "MENU BINDINGS"},
    {"players.options", ROM_TEXT_PLAYER_OPTIONS, nullptr},
    {"players.devices", 0, "INPUT DEVICES"},
    {"players.reset", 0, "RESET BINDINGS"},
    {"players.back", ROM_TEXT_BACK, nullptr},
    {"bindings.reset", 0, "RESET TO FACTORY BINDS"},
    {"reset.warning", 0, "EVERY BIND RETURNS TO THE FACTORY KEYS"},
    {"reset.yes", ROM_TEXT_YES, nullptr},
    {"reset.no", ROM_TEXT_NO, nullptr},
    {"assign.bindings", 0, "PLAYER BINDINGS"},
    {"assign.options", ROM_TEXT_PLAYER_OPTIONS, nullptr},
    {"page.movement", 0, "MOVEMENT"},
    {"page.combat", 0, "COMBAT"},
    {"page.camera", 0, "CAMERA"},
    {"status.idle", 0, "SELECT A ROW TO REBIND IT"},
    {"status.capture", 0, "PRESS A KEY, ESCAPE CANCELS"},
};

/** The cartridge's PLAYER 1 to PLAYER 4 strings, one per seat. */
static const int player_words[IN_PLAYERS] = {ROM_TEXT_PLAYER_1, ROM_TEXT_PLAYER_2, ROM_TEXT_PLAYER_3, ROM_TEXT_PLAYER_4};

/** The Player Options rows: the tuning row each edits and whether it is a slider. Every gamepad row edits the table of the
 * seat the page shows, and the mouse rows are global. The mouse invert row and the stick invert rows are separate rows.
 * PLAYERS_OPTION_LAYOUT is no cvar: it is the confirm layout of the seat. */
static const struct {
    int tune;
    bool slider;
    const char *name;
} option_rows[PLAYERS_OPTION_ROWS] = {
    {IN_TUNE_MOUSE_SENSITIVITY, true, "MOUSE SENSITIVITY"},
    {IN_TUNE_MOUSE_INVERT, false, "MOUSE INVERT Y"},
    {IN_TUNE_LOOK_SENSITIVITY, true, "STICK LOOK SENSITIVITY"},
    {IN_TUNE_LOOK_INVERT_Y, false, "STICK INVERT Y"},
    {IN_TUNE_LOOK_INVERT_X, false, "STICK INVERT X"},
    {IN_TUNE_WALK_MODE, false, "WALK MODE"},
    {IN_TUNE_VIBRATION, false, "VIBRATION"},
    {IN_TUNE_VIBRATION_STRENGTH, true, "VIBRATION STRENGTH"},
    {IN_TUNE_TRIGGER_THRESHOLD, true, "TRIGGER THRESHOLD"},
    {PLAYERS_OPTION_LAYOUT, false, "CONFIRM BUTTON"},
};

static int player;
static int category;
static int capture_owner;
static int capture_row = -1;
static char text_pool[TEXT_SLOTS][TEXT_BYTES];
static unsigned text_next;

static int owners[SCREEN_COUNT] = {PLAYERS_SCREEN_PLAYER,    PLAYERS_SCREEN_BINDINGS, PLAYERS_SCREEN_OPTIONS,
                                   PLAYERS_SCREEN_RESET,     PLAYERS_SCREEN_MENU_BINDINGS, PLAYERS_SCREEN_ASSIGN,
                                   PLAYERS_SCREEN_DEVICES,   PLAYERS_SCREEN_SETTINGS};
static UI_ScreenDef defs[SCREEN_COUNT];

/** Takes the next text slot, so several values of one frame stay valid together. */
static char *slot(void)
{
    char *text = text_pool[text_next++ % TEXT_SLOTS];
    text[0] = '\0';
    return text;
}

/**
 * Gives the zero based row of a node key such as "bindings.row.3".
 * @param key The key to read.
 * @param prefix The part before the row number.
 * @return The row, or -1 when the key does not start with prefix or holds no number.
 */
static int row_of(const char *key, const char *prefix)
{
    const size_t length = strlen(prefix);
    if (strncmp(key, prefix, length))
        return -1;
    char *end = nullptr;
    const long row = strtol(key + length, &end, 10);
    return end != key + length && !*end && row >= 0 ? (int)row : -1;
}

/**
 * Gives the display text of the keys bound to one target.
 * @param owner The Bindings or Menu Bindings screen.
 * @param row Zero based row of the page.
 * @return The labels joined by a slash, or the unbound word.
 */
static const char *bound_text(int owner, int row)
{
    if (capture_row == row && capture_owner == owner)
        return "PRESS A KEY";
    const int target = Players_RowTarget(owner, row);
    if (target < 0)
        return "";
    const char *names[KEYS_SHOWN];
    const size_t count = owner == PLAYERS_SCREEN_MENU_BINDINGS ? UI_BindingMenuKeys(target, names, KEYS_SHOWN)
                                                               : UI_BindingKeys(player, target, names, KEYS_SHOWN);
    char *text = slot();
    if (!count)
        return "UNBOUND";
    size_t used = 0;
    for (size_t i = 0; i < count && used + 1 < TEXT_BYTES; ++i) {
        char label[UI_BINDING_LABEL];
        UI_BindingLabel(names[i], label, sizeof label);
        used += (size_t)snprintf(text + used, TEXT_BYTES - used, "%s%s", i ? " / " : "", label);
    }
    return text;
}

/**
 * Gives the state line of an input device row: connected or not, and the prompt family the seat shows.
 * @param seat Zero based seat.
 * @return The text, which lives in the text pool.
 */
static const char *device_text(int seat)
{
    char *text = slot();
    if (!((IN_PadPresence() >> seat) & 1))
        return "NOT CONNECTED";
    const char *family = motech_prompt_family_name(IN_SeatPadFamily(seat));
    size_t used = (size_t)snprintf(text, TEXT_BYTES, "CONNECTED ");
    for (size_t i = 0; family && family[i] && used + 1 < TEXT_BYTES; ++i)
        text[used++] = (char)toupper((unsigned char)family[i]);
    text[used] = '\0';
    return text;
}

/**
 * Polls a running capture so the key it caught is applied on the emit that follows the press.
 */
static void capture_poll(void)
{
    if (capture_row < 0)
        return;
    if (UI_BindingPoll() != 0)
        capture_row = -1;
}

/**
 * Gives the words of a text key of any screen of this slice.
 * @param state The owner of the screen, unused because the words do not depend on it.
 * @param key The text or value key of a node.
 * @return The words, or nullptr for a key this slice does not know.
 */
static const char *text_of(void *state, const char *key)
{
    (void)state;
    capture_poll();
    for (size_t i = 0; i < sizeof words / sizeof words[0]; ++i)
        if (!strcmp(words[i].key, key))
            return words[i].rom_id ? RomText(words[i].rom_id) : words[i].text;
    char *text = slot();
    int row;
    if (!strcmp(key, "players.player.value") || !strcmp(key, "assign.player"))
        return RomText(player_words[player]);
    if (!strcmp(key, "bindings.page")) {
        static const char *const pages[GAME_PAGES] = {"page.movement", "page.combat", "page.camera"};
        return text_of(state, pages[category]);
    }
    if (!strcmp(key, "bindings.status") || !strcmp(key, "menubind.status")) {
        if (capture_row >= 0)
            return text_of(state, "status.capture");
        return UI_BindingError()[0] ? UI_BindingError() : text_of(state, "status.idle");
    }
    if ((row = row_of(key, "bindings.row.")) >= 0 || (row = row_of(key, "menubind.row.")) >= 0) {
        const int target = Players_RowTarget(key[0] == 'b' ? PLAYERS_SCREEN_BINDINGS : PLAYERS_SCREEN_MENU_BINDINGS, row);
        const char *label = target < 0 ? nullptr : key[0] == 'b' ? IN_TargetLabel(target) : IN_MenuLabel(target);
        return label ? label : "";
    }
    if ((row = row_of(key, "bindings.value.")) >= 0)
        return bound_text(PLAYERS_SCREEN_BINDINGS, row);
    if ((row = row_of(key, "menubind.value.")) >= 0)
        return bound_text(PLAYERS_SCREEN_MENU_BINDINGS, row);
    if ((row = row_of(key, "options.row.")) >= 0)
        return row < PLAYERS_OPTION_ROWS ? option_rows[row].name : nullptr;
    if ((row = row_of(key, "options.value.")) >= 0 && row < PLAYERS_OPTION_ROWS) {
        if (option_rows[row].tune == PLAYERS_OPTION_LAYOUT)
            return IN_SeatLayout(player) == MOTECH_SEAT_EAST_CONFIRM ? "EAST" : "SOUTH";
        const int value = UI_BindingTuneGet(player, option_rows[row].tune);
        if (option_rows[row].slider)
            snprintf(text, TEXT_BYTES, "%d", value);
        else if (option_rows[row].tune == IN_TUNE_WALK_MODE)
            return value == IN_WALK_HOLD ? "HOLD" : "TOGGLE";
        else
            return value ? "ON" : "OFF";
        return text;
    }
    if ((row = row_of(key, "devices.row.")) >= 0 && row < IN_PLAYERS)
        return RomText(player_words[row]);
    if ((row = row_of(key, "devices.value.")) >= 0 && row < IN_PLAYERS)
        return device_text(row);
    if (!strcmp(key, "assign.state"))
        return device_text(player);
    return nullptr;
}

/**
 * Gives the level of a slider row of the Player Options page.
 * @param state The owner of the screen, unused.
 * @param id The node id of the row.
 * @return The value of the row between its range ends as a fraction from zero to one, zero for an id that is no slider.
 */
static float level_of(void *state, int id)
{
    (void)state;
    const int row = id - PLAYERS_ID_ROW_FIRST;
    int minimum = 0;
    int maximum = 0;
    if (row < 0 || row >= PLAYERS_OPTION_ROWS || !option_rows[row].slider ||
        !IN_TuneRange(option_rows[row].tune, &minimum, &maximum) || maximum <= minimum)
        return 0.0f;
    return (float)(UI_BindingTuneGet(player, option_rows[row].tune) - minimum) / (float)(maximum - minimum);
}

/* The trees. A constant tree never holds a position, an inset or a color. */
static const MwuiNode hub_rows[] = {
    {.kind = MWUI_CHOICE, .id = PLAYERS_ID_PLAYER, .text_key = "players.player", .value_key = "players.player.value"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_BINDINGS, .text_key = "players.bindings"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_MENU_BINDINGS, .text_key = "players.menu"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_OPTIONS, .text_key = "players.options"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_DEVICES, .text_key = "players.devices"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_BACK, .text_key = "players.back"},
};
static const MwuiNode hub_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(hub_rows)};

static const MwuiNode settings_rows[] = {
    {.kind = MWUI_CHOICE, .id = PLAYERS_ID_PLAYER, .text_key = "players.player", .value_key = "players.player.value"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_BINDINGS, .text_key = "players.bindings"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_MENU_BINDINGS, .text_key = "players.menu"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_OPTIONS, .text_key = "players.options"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_DEVICES, .text_key = "players.devices"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_RESET, .text_key = "players.reset"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_BACK, .text_key = "players.back"},
};
static const MwuiNode settings_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(settings_rows)};

static const MwuiNode reset_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "reset.warning"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_YES, .text_key = "reset.yes"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_NO, .text_key = "reset.no"},
};
static const MwuiNode reset_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(reset_rows)};

static const MwuiNode devices_rows[] = {
    {.kind = MWUI_CHOICE, .id = PLAYERS_ID_ROW_FIRST + 0, .text_key = "devices.row.0", .value_key = "devices.value.0"},
    {.kind = MWUI_CHOICE, .id = PLAYERS_ID_ROW_FIRST + 1, .text_key = "devices.row.1", .value_key = "devices.value.1"},
    {.kind = MWUI_CHOICE, .id = PLAYERS_ID_ROW_FIRST + 2, .text_key = "devices.row.2", .value_key = "devices.value.2"},
    {.kind = MWUI_CHOICE, .id = PLAYERS_ID_ROW_FIRST + 3, .text_key = "devices.row.3", .value_key = "devices.value.3"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_BACK, .text_key = "players.back"},
};
static const MwuiNode devices_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(devices_rows)};

static const MwuiNode assign_rows[] = {
    {.kind = MWUI_CHOICE, .id = PLAYERS_ID_PLAYER, .text_key = "assign.player", .value_key = "assign.state"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_BINDINGS, .text_key = "assign.bindings"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_OPTIONS, .text_key = "assign.options"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_BACK, .text_key = "players.back"},
};
static const MwuiNode assign_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(assign_rows)};

static const MwuiNode options_rows[] = {
    {.kind = MWUI_SLIDER, .id = PLAYERS_ID_ROW_FIRST + 0, .text_key = "options.row.0", .value_key = "options.value.0"},
    {.kind = MWUI_CHOICE, .id = PLAYERS_ID_ROW_FIRST + 1, .text_key = "options.row.1", .value_key = "options.value.1"},
    {.kind = MWUI_SLIDER, .id = PLAYERS_ID_ROW_FIRST + 2, .text_key = "options.row.2", .value_key = "options.value.2"},
    {.kind = MWUI_CHOICE, .id = PLAYERS_ID_ROW_FIRST + 3, .text_key = "options.row.3", .value_key = "options.value.3"},
    {.kind = MWUI_CHOICE, .id = PLAYERS_ID_ROW_FIRST + 4, .text_key = "options.row.4", .value_key = "options.value.4"},
    {.kind = MWUI_CHOICE, .id = PLAYERS_ID_ROW_FIRST + 5, .text_key = "options.row.5", .value_key = "options.value.5"},
    {.kind = MWUI_CHOICE, .id = PLAYERS_ID_ROW_FIRST + 6, .text_key = "options.row.6", .value_key = "options.value.6"},
    {.kind = MWUI_SLIDER, .id = PLAYERS_ID_ROW_FIRST + 7, .text_key = "options.row.7", .value_key = "options.value.7"},
    {.kind = MWUI_SLIDER, .id = PLAYERS_ID_ROW_FIRST + 8, .text_key = "options.row.8", .value_key = "options.value.8"},
    {.kind = MWUI_CHOICE, .id = PLAYERS_ID_ROW_FIRST + 9, .text_key = "options.row.9", .value_key = "options.value.9"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_BACK, .text_key = "players.back"},
};
/* The page is as wide as its longest slider label asks, so every label draws at the one row text size. A label that does
 * not fit its row would shrink to fit, and the rows would read at two sizes. */
static const MwuiNode options_root = {.kind = MWUI_PANEL, .min_w = PLAYERS_OPTIONS_PANEL_W, MWUI_CHILDREN(options_rows)};

/* The list pages are built per open: a page lists only the targets it has and greys the rest. */
static MwuiNode list_nodes[LIST_NODES];
static char list_keys[PLAYERS_MAX_ROWS][2][24];
static MwuiNode list_root;

/**
 * Builds the Bindings or Menu Bindings tree for the page now shown.
 * @param owner The Bindings or Menu Bindings screen.
 * @return The root of the tree, which lives in static storage until the next build.
 */
static const MwuiNode *build_list(int owner)
{
    const bool menu = owner == PLAYERS_SCREEN_MENU_BINDINGS;
    const char *prefix = menu ? "menubind" : "bindings";
    int count = 0;
    list_nodes[count++] = (MwuiNode){.kind = MWUI_LABEL, .text_key = menu ? "menubind.status" : "bindings.status"};
    if (!menu) {
        list_nodes[count++] = (MwuiNode){.kind = MWUI_CHOICE, .id = PLAYERS_ID_PLAYER, .text_key = "players.player",
                                         .value_key = "players.player.value"};
        list_nodes[count++] = (MwuiNode){.kind = MWUI_TABS, .id = PLAYERS_ID_TABS, .text_key = "bindings.page"};
    }
    for (int row = 0; row < PLAYERS_MAX_ROWS; ++row) {
        const bool listed = Players_RowTarget(owner, row) >= 0;
        if (!listed && row >= (menu ? IN_MENU_COUNT : IN_BINDING_PAGE_ROWS))
            break;
        snprintf(list_keys[row][0], sizeof list_keys[row][0], "%s.row.%d", prefix, row);
        snprintf(list_keys[row][1], sizeof list_keys[row][1], "%s.value.%d", prefix, row);
        list_nodes[count++] = (MwuiNode){.kind = MWUI_CHOICE, .id = PLAYERS_ID_ROW_FIRST + row, .text_key = list_keys[row][0],
                                         .value_key = list_keys[row][1], .disabled = !listed};
    }
    if (!menu)
        list_nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = PLAYERS_ID_RESET, .text_key = "bindings.reset"};
    list_nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = PLAYERS_ID_BACK, .text_key = "players.back"};
    list_root = (MwuiNode){.kind = MWUI_PANEL, .children = list_nodes, .child_count = count};
    return &list_root;
}

/**
 * Builds the tree of one screen of this slice.
 * @param state Points at the owner id of the screen.
 * @param focus_id Receives the id the focus starts on.
 * @return The root of the tree, or nullptr for an owner this slice does not own.
 */
static const MwuiNode *build_of(void *state, int *focus_id)
{
    const int owner = *(const int *)state;
    switch (owner) {
    case PLAYERS_SCREEN_PLAYER:
        *focus_id = PLAYERS_ID_BINDINGS;
        return &hub_root;
    case PLAYERS_SCREEN_SETTINGS:
        *focus_id = PLAYERS_ID_BINDINGS;
        return &settings_root;
    case PLAYERS_SCREEN_BINDINGS:
    case PLAYERS_SCREEN_MENU_BINDINGS:
        *focus_id = PLAYERS_ID_ROW_FIRST;
        return build_list(owner);
    case PLAYERS_SCREEN_OPTIONS:
        *focus_id = PLAYERS_ID_ROW_FIRST;
        return &options_root;
    case PLAYERS_SCREEN_RESET:
        *focus_id = PLAYERS_ID_NO;
        return &reset_root;
    case PLAYERS_SCREEN_DEVICES:
        *focus_id = PLAYERS_ID_ROW_FIRST;
        return &devices_root;
    case PLAYERS_SCREEN_ASSIGN:
        *focus_id = PLAYERS_ID_BINDINGS;
        return &assign_root;
    default:
        return nullptr;
    }
}

/**
 * Gives the name a screen of this slice registers under.
 * @param owner A PLAYERS_SCREEN value.
 * @return The name of the screens.h entry.
 */
static const char *name_of(int owner)
{
    switch (owner) {
    case PLAYERS_SCREEN_PLAYER: return "Player settings";
    case PLAYERS_SCREEN_BINDINGS: return "Bindings";
    case PLAYERS_SCREEN_OPTIONS: return "Player options";
    case PLAYERS_SCREEN_RESET: return "Reset bindings confirmation";
    case PLAYERS_SCREEN_MENU_BINDINGS: return "Menu bindings";
    case PLAYERS_SCREEN_ASSIGN: return "Assign input devices";
    case PLAYERS_SCREEN_DEVICES: return "Input devices";
    default: return "Player settings";
    }
}

/**
 * Registers the player, bindings, input device and assignment screens.
 * A definition the registry refuses is a defect of this table, so the call reports it and aborts.
 */
void UI_ScreensPlayers(void)
{
    for (int i = 0; i < SCREEN_COUNT; ++i) {
        defs[i] = (UI_ScreenDef){.owner = owners[i], .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU,
                                 .name = name_of(owners[i]), .build = build_of, .text = text_of, .level = level_of,
                                 .state = &owners[i]};
        char why[96] = "";
        int status = UI_ScreenCheck(&defs[i], why, sizeof why);
        if (status == MOTECH_OK)
            status = UI_ScreenRegister(&defs[i]);
        if (status != MOTECH_OK) {
            fprintf(stderr, "players screen %d refused: %s (%s)\n", owners[i], motech_status_name(status), why);
            abort();
        }
    }
}

/**
 * Gives the screen definition of one owner of this slice.
 * @param owner A PLAYERS_SCREEN value.
 * @return The definition, or nullptr for an owner this slice does not own or before UI_ScreensPlayers ran.
 */
const UI_ScreenDef *Players_ScreenDef(int owner)
{
    for (int i = 0; i < SCREEN_COUNT; ++i)
        if (defs[i].build && defs[i].owner == owner)
            return &defs[i];
    return nullptr;
}

/**
 * Gives the player the pages edit.
 * @return A zero based player.
 */
int Players_Player(void)
{
    return player;
}

/**
 * Sets the player the pages edit.
 * @param value Zero based player.
 * @return True when the player exists, false and no change for a player out of range.
 */
bool Players_PlayerSet(int value)
{
    if (value < 0 || value >= IN_PLAYERS)
        return false;
    player = value;
    return true;
}

/**
 * Turns the player the pages edit to the next one, wrapping after the last.
 */
void Players_PlayerNext(void)
{
    player = (player + 1) % IN_PLAYERS;
}

/**
 * Gives the bindings page shown by the Bindings screen.
 * @return An IN_BindCategory value of the game pages.
 */
int Players_Category(void)
{
    return category;
}

/**
 * Turns the bindings page by one.
 * @param delta Minus one or one. The page wraps inside the game pages.
 */
void Players_CategoryTurn(int delta)
{
    category = (category + (delta < 0 ? GAME_PAGES - 1 : 1)) % GAME_PAGES;
}

/**
 * Names what the row of a list page binds.
 * @param owner The Bindings or Menu Bindings screen.
 * @param row Zero based row of the page.
 * @return An IN_Target or IN_MenuTarget value, or -1 for a row the page does not list.
 */
int Players_RowTarget(int owner, int row)
{
    if (row < 0)
        return -1;
    if (owner == PLAYERS_SCREEN_MENU_BINDINGS)
        return row < IN_MENU_COUNT ? row : -1;
    int targets[IN_BINDING_PAGE_ROWS];
    const int count = IN_CategoryTargets(category, targets);
    return row < count ? targets[row] : -1;
}

/**
 * Names the tuning row that a Player Options row edits.
 * @param row Zero based row below PLAYERS_OPTION_ROWS.
 * @return An IN_Tune value, PLAYERS_OPTION_LAYOUT for the confirm button row, or -1 for a row out of range.
 */
int Players_OptionTune(int row)
{
    return row >= 0 && row < PLAYERS_OPTION_ROWS ? option_rows[row].tune : -1;
}

/**
 * Tells whether an Options row is a slider rather than a choice.
 * @param row Zero based row below PLAYERS_OPTION_ROWS.
 * @return True for a slider row.
 */
bool Players_OptionIsSlider(int row)
{
    return row >= 0 && row < PLAYERS_OPTION_ROWS && option_rows[row].slider;
}

/**
 * Turns one Player Options row by a step.
 * @param row Zero based row below PLAYERS_OPTION_ROWS.
 * @param delta Minus one or one. A choice row flips, a slider row moves a twentieth of its range.
 * @return True when the cvar took the new value, false and the reason in UI_BindingError otherwise.
 */
bool Players_OptionAdjust(int row, int delta)
{
    int minimum = 0;
    int maximum = 0;
    if (row >= 0 && row < PLAYERS_OPTION_ROWS && option_rows[row].tune == PLAYERS_OPTION_LAYOUT)
        return IN_SeatLayoutSet(player, IN_SeatLayout(player) == MOTECH_SEAT_EAST_CONFIRM ? MOTECH_SEAT_SOUTH_CONFIRM
                                                                                          : MOTECH_SEAT_EAST_CONFIRM) == MOTECH_OK;
    if (row < 0 || row >= PLAYERS_OPTION_ROWS || !IN_TuneRange(option_rows[row].tune, &minimum, &maximum))
        return false;
    const int now = UI_BindingTuneGet(player, option_rows[row].tune);
    int next;
    if (option_rows[row].slider) {
        int step = (maximum - minimum) / SLIDER_STEPS;
        step = step < 1 ? 1 : step;
        next = now + (delta < 0 ? -step : step);
        next = next < minimum ? minimum : next > maximum ? maximum : next;
    } else {
        next = now == minimum ? maximum : minimum;
    }
    return UI_BindingTuneSet(player, option_rows[row].tune, next);
}

/**
 * Tells whether a key capture is waiting for a key.
 * @return True while the capture runs.
 */
bool Players_Capturing(void)
{
    return capture_row >= 0;
}

/**
 * Starts the capture for a row of a bindings page.
 * @param owner The Bindings or Menu Bindings screen.
 * @param row Zero based row of the page.
 * @return True when the capture started.
 */
bool Players_CaptureRow(int owner, int row)
{
    const int target = Players_RowTarget(owner, row);
    if (target < 0 || capture_row >= 0)
        return false;
    const bool started = owner == PLAYERS_SCREEN_MENU_BINDINGS ? UI_BindingCaptureMenu(target)
                                                               : UI_BindingCapture(player, target);
    if (started) {
        capture_owner = owner;
        capture_row = row;
    }
    return started;
}

/**
 * Ends a running capture without a bind.
 */
void Players_CaptureCancel(void)
{
    if (capture_row >= 0)
        UI_BindingCancel();
    capture_row = -1;
}
