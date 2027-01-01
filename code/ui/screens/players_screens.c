/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Controls pages as UI_Scene trees over the config binds, the seats and the tuning cvars.
 *
 * Screens 5, 20003, 20013, 20022, 20023 and 20024. Every tree is built from nodes alone: the design size comes from the
 * scene and the placement from the solved boxes. The words and values of the rows are read live through the text callback,
 * so a bind or a setting edited by the game side shows on the next emit without a rebuild.
 */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/in_actions.h"
#include "input/in_control_labels.h"
#include "input/in_keyboard.h"
#include "input/in_pad.h"
#include "input/in_script.h"
#include "input/in_sdl.h"
#include "input/in_seat.h"
#include "input/in_tune.h"
#include "motech/status.h"
#include "ui/binding_menu.h"
#include "ui/mwui_theme.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/players_state.h"
#include "ui/screens/rom_text.h"
#include "ui/steel_caps.h"
#include "ui/ui_scene.h"
#include "qcommon/com_format.h"
#include "qcommon/com_letters.h"

enum {
    TEXT_SLOTS = 16,
    TEXT_BYTES = 64,
    NAME_LETTERS = 24, /* the longest device name a row shows */
    NUMBER_BYTES = 12, /* a space, any int and the end mark behind a name */
    KEYS_READ = 8,
    BIND_CELLS = 1 + PLAYERS_SLOTS, /* the caption and the keys of a bindings row */
    BIND_NODES = IN_BINDING_PAGE_ROWS + 7,
    DEVICE_ROWS_MAX = 11,
    DEVICE_NODES = DEVICE_ROWS_MAX + 7,
    PAD_STICK_ROWS = 7, /* the rows of the first gamepad tab, the rest and the vibration test stand on the second */
    SELECT_NODES = 7,
    VIBRATION_TEST_MS = 400,
    SCREEN_COUNT = 6
};

/* The columns of a bindings row: the name of the binding, its primary key and its secondary key. The name takes all that the
 * theme's widest panel leaves beside the two keys, so every name draws at the full size of its words. */
#define BIND_LABEL_W 166.0f
#define BIND_PRIMARY_W 68.0f
#define BIND_SECONDARY_W 86.0f

/** Display words of the fixed keys. A row with rom_id 0 is a port word: the cartridge has no such string. */
static const struct {
    const char *key;
    int rom_id;
    const char *text;
} words[] = {
    {"hub.select", 0, "CONTROLLERS"},
    {"hub.bindings", 0, "KEY BINDINGS"},
    {"hub.keyboard", 0, "MOUSE AND KEYBOARD"},
    {"hub.gamepad", 0, "GAMEPAD"},
    {"select.plugged", 0, "ENABLED"},
    {"select.input", 0, "DEVICE"},
    {"select.refresh", 0, "RESCAN DEVICES"},
    {"device.vibrate", 0, "TEST RUMBLE"},
    {"device.apply", 0, "APPLY TO ALL"},
    {"bind.primary", 0, "PRIMARY"},
    {"bind.secondary", 0, "SECONDARY"},
    {"bind.reset", 0, "RESET TO DEFAULTS"},
    {"reset.title", 0, "RESET BINDINGS?"},
    {"reset.yes", ROM_TEXT_YES, nullptr},
    {"reset.no", ROM_TEXT_NO, nullptr},
    {"players.back", ROM_TEXT_GO_BACK, nullptr},
};

/** The cartridge's PLAYER 1 to PLAYER 4 strings. */
static const int player_words[] = {ROM_TEXT_PLAYER_1, ROM_TEXT_PLAYER_2, ROM_TEXT_PLAYER_3, ROM_TEXT_PLAYER_4};
/** The players past them, whom the cartridge has no words for. */
static const char *const more_players[] = {"PLAYER 5", "PLAYER 6", "PLAYER 7", "PLAYER 8"};
enum { ROM_PLAYERS = sizeof player_words / sizeof player_words[0], MORE_PLAYERS = sizeof more_players / sizeof more_players[0] };
static_assert((int)ROM_PLAYERS + (int)MORE_PLAYERS == (int)IN_PLAYERS, "every player has a name");

/** How a device row shows its value. */
typedef enum DeviceFormat { FORMAT_NUMBER, FORMAT_TENTHS, FORMAT_BAR, FORMAT_CHOICE } DeviceFormat;

/** One setting row of a device page. */
typedef struct DeviceRow {
    const char *name;
    int tune;
    DeviceFormat format;
    int step;
    const char *choices[4]; /* the words of a choice from its smallest value up */
} DeviceRow;

#define SWITCH_WORDS {"OFF", "ON"}

/** The rows of the keyboard and mouse. The look is the raw mouse count until a player turns raw input off or acceleration or
 * smoothing on. */
static const DeviceRow keyboard_rows[] = {
    {"MOUSE SENSITIVITY", IN_TUNE_MOUSE_SENSITIVITY, FORMAT_TENTHS, 1, {nullptr}},
    {"RAW MOUSE INPUT", IN_TUNE_MOUSE_RAW, FORMAT_CHOICE, 1, SWITCH_WORDS},
    {"MOUSE ACCELERATION", IN_TUNE_MOUSE_ACCEL, FORMAT_CHOICE, 1, SWITCH_WORDS},
    {"ACCEL STRENGTH", IN_TUNE_MOUSE_ACCEL_STRENGTH, FORMAT_BAR, 5, {nullptr}},
    {"MOUSE SMOOTHING", IN_TUNE_MOUSE_SMOOTHING, FORMAT_BAR, 5, {nullptr}},
    {"INVERT MOUSE Y", IN_TUNE_MOUSE_INVERT, FORMAT_CHOICE, 1, SWITCH_WORDS},
    {"WEAPON WHEEL", IN_TUNE_WHEEL_KEY, FORMAT_CHOICE, 1, {"HOLD", "TOGGLE", "OFF"}},
    {"NUMBER KEYS", IN_TUNE_NUMBER_KEYS, FORMAT_CHOICE, 1, SWITCH_WORDS},
};

/** The rows of a gamepad. Each edits the table of the seat that holds the controller on show. */
static const DeviceRow pad_rows[] = {
    {"LOOK SENSITIVITY", IN_TUNE_LOOK_SENSITIVITY, FORMAT_NUMBER, 1, {nullptr}},
    {"INVERT LOOK Y", IN_TUNE_LOOK_INVERT_Y, FORMAT_CHOICE, 1, SWITCH_WORDS},
    {"INVERT LOOK X", IN_TUNE_LOOK_INVERT_X, FORMAT_CHOICE, 1, SWITCH_WORDS},
    {"AIM RESPONSE", IN_TUNE_LOOK_CURVE, FORMAT_CHOICE, 1, {"LINEAR", "PRECISE", "DYNAMIC"}},
    {"MOVE DEAD ZONE", IN_TUNE_MOVE_DEAD_ZONE, FORMAT_BAR, 1, {nullptr}},
    {"LOOK DEAD ZONE", IN_TUNE_LOOK_DEAD_ZONE, FORMAT_BAR, 1, {nullptr}},
    {"STICK LAYOUT", IN_TUNE_STICK_LAYOUT, FORMAT_CHOICE, 1, {"DEFAULT", "SOUTHPAW"}},
    {"TRIGGER THRESHOLD", IN_TUNE_TRIGGER_THRESHOLD, FORMAT_BAR, 5, {nullptr}},
    {"RUMBLE", IN_TUNE_VIBRATION, FORMAT_CHOICE, 1, SWITCH_WORDS},
    {"RUMBLE STRENGTH", IN_TUNE_VIBRATION_STRENGTH, FORMAT_BAR, 10, {nullptr}},
    {"CONFIRM BUTTON", PLAYERS_TUNE_LAYOUT, FORMAT_CHOICE, 1, {"SOUTH", "EAST"}},
};

enum { KEYBOARD_ROWS = sizeof keyboard_rows / sizeof keyboard_rows[0], PAD_ROWS = sizeof pad_rows / sizeof pad_rows[0] };
static_assert((int)PAD_ROWS <= (int)DEVICE_ROWS_MAX && (int)KEYBOARD_ROWS <= (int)DEVICE_ROWS_MAX,
              "every device page fits its nodes");

/** The motion and the wheel of the mouse of the first player, which drive these targets with no bind of the config. */
static const struct {
    int target;
    const char *cap;
} mouse_sources[] = {
    {IN_ACT_LOOK_UP, "cap/mouse_look_up"},       {IN_ACT_LOOK_DOWN, "cap/mouse_look_down"},
    {IN_ACT_LOOK_LEFT, "cap/mouse_look_left"},   {IN_ACT_LOOK_RIGHT, "cap/mouse_look_right"},
    {IN_ACT_DLEFT, "cap/mouse_wheel_up"},        {IN_ACT_DRIGHT, "cap/mouse_wheel_down"},
};

static int player;
static int category;
static int pad_tab;
static int pad_seat; /* the seat of the controller the Gamepad page edits */
static unsigned shown_pads; /* the controllers the hub or the Gamepad page was last built for, one bit for each seat */
static char pad_title[TEXT_BYTES] = "GAMEPAD"; /* the last name of that controller, which stays while its page closes */
static PlayersDevice shown_device = PLAYERS_DEVICE_KEYBOARD;
static bool roster_fixed;
static int capture_row = -1;
static int capture_slot;
static char text_pool[TEXT_SLOTS][TEXT_BYTES];
static unsigned text_next;

static int owners[SCREEN_COUNT] = {PLAYERS_SCREEN_HUB, PLAYERS_SCREEN_BINDINGS, PLAYERS_SCREEN_RESET,
                                   PLAYERS_SCREEN_SELECT, PLAYERS_SCREEN_KEYBOARD, PLAYERS_SCREEN_GAMEPAD};
static UI_ScreenDef defs[SCREEN_COUNT];

/** Takes the next text slot, so several values of one frame stay valid together. */
static char *slot_text(void)
{
    char *text = text_pool[text_next++ % TEXT_SLOTS];
    text[0] = '\0';
    return text;
}

/**
 * Gives the zero based row of a node key such as "device.row.3".
 * @param key The key to read.
 * @param prefix The part before the row number.
 * @return The row, or -1 when the key does not start with prefix or holds no number.
 */
static int row_of(const char *key, const char *prefix)
{
    const size_t length = strlen(prefix);
    if (strncmp(key, prefix, length) != 0)
        return -1;
    char *end = nullptr;
    const long row = strtol(key + length, &end, 10);
    if (end == key + length || *end)
        return -1;
    return row >= 0 && row <= INT_MAX ? (int)row : -1;
}

/**
 * Tells whether a player is plugged in. The first player always is.
 * @param index Zero based player.
 * @return True for a player with an input.
 */
static bool plugged(int index)
{
    return (((unsigned)IN_PadPresence() >> (unsigned)index) & 1u) != 0u;
}

/**
 * Tells whether a page offers a player.
 * @param owner The page.
 * @param index Zero based player.
 * @return True when the player selector of the page stops at the player.
 */
static bool offered(int owner, int index)
{
    if (index == 0)
        return true;
    if (owner == PLAYERS_SCREEN_SELECT)
        return plugged(index - 1);
    return owner != PLAYERS_SCREEN_BINDINGS || plugged(index);
}

/**
 * Brings the player back to one the page offers, for a pad that left since the page was last up.
 * @param owner The page.
 */
static void settle_player(int owner)
{
    while (!offered(owner, player))
        --player;
}

/**
 * Tells whether the player selector of a page has another player to turn to.
 * @param owner The page.
 * @return True for more than one player.
 */
static bool player_turns(int owner)
{
    for (int i = 0; i < IN_PLAYERS; ++i)
        if (i != player && offered(owner, i))
            return true;
    return false;
}

/**
 * Tells whether a seat plays on a gamepad.
 * @param seat Zero based seat.
 * @return True for a seat with a pad, a scripted one included.
 */
static bool has_pad(int seat)
{
    return IN_SdlPadConnected(seat) || IN_ScriptPresent(seat);
}

/**
 * Lists the controllers the players hold.
 * @return One bit for each seat with a pad.
 */
static unsigned connected_pads(void)
{
    unsigned pads = 0;
    for (int seat = 0; seat < IN_PLAYERS; ++seat)
        pads |= has_pad(seat) ? 1u << (unsigned)seat : 0u;
    return pads;
}

/**
 * Tells whether a page was built for more than one controller.
 * @return True when there is another one to turn to.
 */
static bool pads_turn(void)
{
    return (shown_pads & (shown_pads - 1u)) != 0u;
}

/**
 * Notes the connected controllers a page is built for, and moves the Gamepad page to the first one when its own has left. With
 * none left it stays, so its rows stand until the page has closed.
 */
static void settle_pads(void)
{
    shown_pads = connected_pads();
    if (shown_pads != 0u && (shown_pads >> (unsigned)pad_seat & 1u) == 0u)
        pad_seat = __builtin_ctz(shown_pads);
}

/**
 * Gives the rows of the device on show.
 * @param count Receives the number of rows.
 * @return The rows.
 */
static const DeviceRow *device_rows(int *count)
{
    const bool pad = shown_device == PLAYERS_DEVICE_PAD;
    *count = pad ? PAD_ROWS : KEYBOARD_ROWS;
    return pad ? pad_rows : keyboard_rows;
}

/**
 * Finds a setting row of the device on show.
 * @param row Zero based row.
 * @return The row, or nullptr for a row out of range.
 */
static const DeviceRow *device_row(int row)
{
    int count = 0;
    const DeviceRow *rows = device_rows(&count);
    return row >= 0 && row < count ? &rows[row] : nullptr;
}

/**
 * Reads the value and the limits of a setting row of the device on show.
 * @param row The row.
 * @param minimum Receives the smallest value.
 * @param maximum Receives the largest value.
 * @return The value.
 */
static int device_value(const DeviceRow *row, int *minimum, int *maximum)
{
    if (row->tune == PLAYERS_TUNE_LAYOUT) {
        *minimum = 0;
        *maximum = 1;
        return IN_SeatLayout(Players_DeviceSeat()) == MOTECH_SEAT_EAST_CONFIRM ? 1 : 0;
    }
    (void)IN_TuneRange(row->tune, minimum, maximum);
    return UI_BindingTuneGet(Players_DeviceSeat(), row->tune);
}

/**
 * Writes the value of a setting row for a seat.
 * @param seat Zero based seat.
 * @param row The row.
 * @param value A value inside the limits of the row.
 * @return True when the setting took the value, false and the reason in UI_BindingError otherwise.
 */
static bool device_set(int seat, const DeviceRow *row, int value)
{
    if (row->tune == PLAYERS_TUNE_LAYOUT)
        return IN_SeatLayoutSet(seat, value ? MOTECH_SEAT_EAST_CONFIRM : MOTECH_SEAT_SOUTH_CONFIRM) == MOTECH_OK;
    return UI_BindingTuneSet(seat, row->tune, value);
}

/**
 * Gives the value text of a setting row.
 * @param row The row.
 * @return The words, or nullptr for a value too long for its text.
 */
static const char *device_value_text(const DeviceRow *row)
{
    int minimum = 0;
    int maximum = 0;
    const int value = device_value(row, &minimum, &maximum);
    char *text = slot_text();
    bool whole = false;
    switch (row->format) {
    case FORMAT_CHOICE: return row->choices[value - minimum];
    case FORMAT_TENTHS: whole = Com_Format(text, TEXT_BYTES, "%d.%d", value / 10, value % 10); break;
    case FORMAT_BAR: whole = Com_Format(text, TEXT_BYTES, "%d%%", value); break;
    case FORMAT_NUMBER: whole = Com_Format(text, TEXT_BYTES, "%d", value); break;
    }
    return whole ? text : nullptr;
}

/**
 * Writes the name of the pad of a seat in capitals, cut at a word end when it is longer than a row shows.
 * @param seat Zero based seat.
 * @param text Receives the words, GAMEPAD for a pad with no name.
 */
static void pad_name(int seat, char text[TEXT_BYTES])
{
    const char *name = IN_SdlPadName(seat);
    if (!name || !*name)
        name = "GAMEPAD";
    const size_t room = Com_Utf8Fit(name, TEXT_BYTES - 1), letters = Com_LettersFirst(name, NAME_LETTERS);
    size_t length = letters < room ? letters : room;
    Com_Text(text, TEXT_BYTES, "%.*s", (int)length, name);
    Com_Utf8Caption(text);
    if (name[length] && name[length] != ' ') {
        size_t word = length;
        while (word > 0 && text[word - 1] != ' ')
            --word;
        length = word > 0 ? word : length;
    }
    while (length > 0 && text[length - 1] == ' ')
        --length;
    text[length] = '\0';
}

/**
 * Gives the name of the input of the player.
 * @return The words.
 */
static const char *input_name(void)
{
    if (!has_pad(player))
        return player == 0 ? "KEYBOARD AND MOUSE" : "NONE";
    char *text = slot_text();
    pad_name(player, text);
    return text;
}

/**
 * Gives the name of the controller on show. A number tells it from the ones of the same name in the seats before it. A
 * controller that has left keeps the name it had.
 * @return The words.
 */
static const char *pad_words(void)
{
    if (!has_pad(pad_seat))
        return pad_title;
    char name[TEXT_BYTES];
    pad_name(pad_seat, name);
    int number = 1;
    for (int seat = 0; seat < pad_seat; ++seat) {
        char other[TEXT_BYTES];
        pad_name(seat, other);
        number += has_pad(seat) && !strcmp(name, other);
    }
    if (number > 1)
        Com_Text(pad_title, sizeof pad_title, "%.*s %d", (int)Com_Utf8Fit(name, TEXT_BYTES - NUMBER_BYTES), name, number);
    else
        Com_Text(pad_title, sizeof pad_title, "%s", name);
    return pad_title;
}

/**
 * Finds a row of the bindings tab on show.
 * @param row Zero based row.
 * @param out Receives the row.
 * @return True for a row the tab lists.
 */
static bool bind_row(int row, IN_BindRow *out)
{
    IN_BindRow rows[IN_BINDING_PAGE_ROWS];
    const int count = IN_CategoryRows(category, rows);
    if (row < 0 || row >= count)
        return false;
    *out = rows[row];
    return true;
}

/**
 * Lists every key of a bindings row.
 * @param row The row.
 * @param keys Receives up to KEYS_READ key names.
 * @return The number of keys written.
 */
static size_t bound_keys(IN_BindRow row, const char *keys[KEYS_READ])
{
    switch (row.kind) {
    case IN_BIND_KIND_GAME: return UI_BindingKeys(player, row.target, keys, KEYS_READ);
    case IN_BIND_KIND_MENU: return UI_BindingMenuKeys(row.target, keys, KEYS_READ);
    case IN_BIND_KIND_COMMAND: return UI_BindingCommandKeys(IN_BindRowCommand(row), keys, KEYS_READ);
    }
    return 0;
}

/**
 * Starts the capture of the key of a bindings row.
 * @param row The row.
 * @param replaced The key the caught one takes the place of, or nullptr.
 * @return True when the capture started.
 */
static bool capture_for(IN_BindRow row, const char *replaced)
{
    switch (row.kind) {
    case IN_BIND_KIND_GAME: return UI_BindingCapture(player, row.target, replaced);
    case IN_BIND_KIND_MENU: return UI_BindingCaptureMenu(row.target, replaced);
    case IN_BIND_KIND_COMMAND: return UI_BindingCaptureCommand(IN_BindRowCommand(row), replaced);
    }
    return false;
}

/**
 * Lists the keys of a bindings row that belong to the kind of device the player last used.
 * @param row The row.
 * @param keys Receives up to PLAYERS_SLOTS key names.
 * @return The number of keys written.
 */
static int row_keys(IN_BindRow row, const char *keys[PLAYERS_SLOTS])
{
    const char *all[KEYS_READ];
    const size_t count = bound_keys(row, all);
    const bool pad = IN_SeatFamily(player) != MOTECH_PROMPT_KEYBOARD;
    int written = 0;
    for (size_t i = 0; i < count && written < PLAYERS_SLOTS; ++i)
        if (!strncmp(all[i], "pad", 3) == pad)
            keys[written++] = all[i];
    return written;
}

/**
 * Gives the image key of the mouse motion or wheel that drives a bindings row, shown after the keys of the row.
 * @param row The row.
 * @return The image key, or nullptr for a row the mouse does not drive on its own.
 */
static const char *mouse_cap(IN_BindRow row)
{
    if (row.kind != IN_BIND_KIND_GAME || player != 0 || IN_SeatFamily(player) != MOTECH_PROMPT_KEYBOARD)
        return nullptr;
    for (size_t i = 0; i < sizeof mouse_sources / sizeof mouse_sources[0]; ++i)
        if (mouse_sources[i].target == row.target)
            return mouse_sources[i].cap;
    return nullptr;
}

/**
 * Gives the words of a cell of the bindings tab: the keycap of its key, or NONE.
 * @param row Zero based row.
 * @param slot 0 for the primary key, 1 for the secondary one.
 * @return The words, or nullptr for a cell the tab does not have.
 */
static const char *cell_text(int row, int slot)
{
    IN_BindRow bound;
    if (slot < 0 || slot >= PLAYERS_SLOTS || !bind_row(row, &bound))
        return nullptr;
    if (capture_row == row && capture_slot == slot)
        return "PRESS KEY";
    const char *keys[PLAYERS_SLOTS];
    const int count = row_keys(bound, keys);
    const char *image = slot == count ? mouse_cap(bound) : nullptr;
    char key[STEEL_CAP_KEY_MAX];
    if (slot < count) {
        SteelCap cap;
        if (steel_cap_for_binding(keys[slot], &cap) < 0 || steel_cap_key(&cap, key) != 0)
            return nullptr;
        image = key;
    }
    if (!image)
        return "NONE";
    char *text = slot_text();
    return Com_Format(text, TEXT_BYTES, MWUI_CAP_MARK "%s" MWUI_CAP_MARK, image) ? text : nullptr;
}

/**
 * Answers the name of the tab on show of a page that has tabs of its own.
 * @param key The text key.
 * @return The words, or nullptr for a key that names no tab.
 */
static const char *tab_words(const char *key)
{
    if (!strcmp(key, "bind.page"))
        return IN_CategoryLabel(category);
    if (!strcmp(key, "pad.page"))
        return pad_tab ? "TRIGGERS & RUMBLE" : "STICKS";
    return nullptr;
}

/**
 * Answers the words of a key that names a numbered row.
 * @param key The text key.
 * @return The words, or nullptr for a key that names no row.
 */
static const char *row_words(const char *key)
{
    int row = row_of(key, "device.row.");
    if (row >= 0) {
        const DeviceRow *found = device_row(row);
        return found ? found->name : nullptr;
    }
    row = row_of(key, "device.value.");
    if (row >= 0) {
        const DeviceRow *found = device_row(row);
        return found ? device_value_text(found) : nullptr;
    }
    row = row_of(key, "bind.row.");
    if (row >= 0) {
        IN_BindRow bound;
        return bind_row(row, &bound) ? IN_BindRowLabel(bound) : nullptr;
    }
    row = row_of(key, "bind.cell.");
    return row >= 0 ? cell_text(row / PLAYERS_SLOTS, row % PLAYERS_SLOTS) : nullptr;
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
    if (!key)
        return nullptr;
    Players_CapturePoll();
    for (size_t i = 0; i < sizeof words / sizeof words[0]; ++i)
        if (!strcmp(words[i].key, key))
            return words[i].rom_id ? RomText(words[i].rom_id) : words[i].text;
    if (!strcmp(key, "players.player"))
        return player < ROM_PLAYERS ? RomText(player_words[player]) : more_players[player - ROM_PLAYERS];
    if (!strcmp(key, "select.plugged.value"))
        return plugged(player) ? "ON" : "OFF";
    if (!strcmp(key, "select.input.value"))
        return input_name();
    if (!strcmp(key, "pad.name"))
        return pad_words();
    const char *const tab = tab_words(key);
    if (tab)
        return tab;
    return row_words(key);
}

/**
 * Gives the level of a bar row of a device page.
 * @param state The owner of the screen, unused.
 * @param id The node id of the row.
 * @return The value of the row between its range ends as a fraction from zero to one, zero for an id that is no bar.
 */
static float level_of(void *state, int id)
{
    (void)state;
    const DeviceRow *row = id >= PLAYERS_ID_ROW_FIRST ? device_row(id - PLAYERS_ID_ROW_FIRST) : nullptr;
    if (!row || row->format == FORMAT_CHOICE)
        return 0.0f;
    int minimum = 0;
    int maximum = 0;
    const int value = device_value(row, &minimum, &maximum);
    return maximum > minimum ? (float)(value - minimum) / (float)(maximum - minimum) : 0.0f;
}

/* The trees. A constant tree never holds a position, an inset or a color. */
enum { HUB_GAMEPAD = 3 }; /* the one row of the hub that greys, while no controller is connected */
static MwuiNode hub_rows[] = {
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_SELECT, .text_key = "hub.select"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_BINDINGS, .text_key = "hub.bindings"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_KEYBOARD, .text_key = "hub.keyboard"},
    [HUB_GAMEPAD] = {.kind = MWUI_BUTTON, .id = PLAYERS_ID_GAMEPAD, .text_key = "hub.gamepad"},
    {.kind = MWUI_SPACER, .min_h = MWUI_ACTIONS_GAP},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_BACK, .text_key = "players.back"},
};
static const MwuiNode hub_root = {.kind = MWUI_PANEL, .min_w = MWUI_SUBPAGE_W, .compact = 1,
                                  MWUI_CHILDREN(hub_rows)};

static const MwuiNode reset_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "reset.title"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_YES, .text_key = "reset.yes"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_NO, .text_key = "reset.no"},
};
static const MwuiNode reset_root = {.kind = MWUI_PANEL, .min_w = MWUI_SUBPAGE_W, .compact = 1, MWUI_CHILDREN(reset_rows)};

static const MwuiNode bind_header[BIND_CELLS] = {
    {.kind = MWUI_SPACER, .min_w = BIND_LABEL_W},
    {.kind = MWUI_LABEL, .text_key = "bind.primary", .min_w = BIND_PRIMARY_W},
    {.kind = MWUI_LABEL, .text_key = "bind.secondary", .min_w = BIND_SECONDARY_W},
};

/* The room under the player or the tab selector of a page. */
static const MwuiNode head_gap = {.kind = MWUI_SPACER, .min_h = MWUI_SUBPAGE_HEAD_GAP};

static const MwuiNode back_row = {.kind = MWUI_BUTTON, .id = PLAYERS_ID_BACK, .text_key = "players.back"};

/* The other pages are built per open and per refresh, because their rows follow the players, the devices and the tab. */
static MwuiNode select_nodes[SELECT_NODES];
static MwuiNode device_nodes[DEVICE_NODES];
static char device_keys[DEVICE_ROWS_MAX][2][20];
static MwuiNode bind_nodes[BIND_NODES];
static MwuiNode bind_cells[IN_BINDING_PAGE_ROWS][BIND_CELLS];
static char bind_keys[IN_BINDING_PAGE_ROWS][BIND_CELLS][20];
/* The neighbours of each primary key. It stands right of the middle of the page, so the nearest row to its left would be one of
 * the full width ones: left from it leads nowhere. */
static MwuiStep bind_steps[IN_BINDING_PAGE_ROWS];
static MwuiNode select_root, device_root, bind_root;

/**
 * Gives the player row of a page: a selector with arrows while there is another player to turn to, else a plain row.
 * @param owner The page.
 * @return The node.
 */
static MwuiNode player_row(int owner)
{
    return (MwuiNode){.kind = player_turns(owner) ? MWUI_TABS : MWUI_BUTTON, .id = PLAYERS_ID_PLAYER, .text_key = "players.player"};
}

/**
 * Builds the Controls hub for the connected controllers.
 * @param focus_id The row under the cursor, which moves to the row above when it greys.
 * @return The root of the tree.
 */
static const MwuiNode *build_hub(int *focus_id)
{
    settle_pads();
    hub_rows[HUB_GAMEPAD].disabled = shown_pads == 0u;
    if (shown_pads == 0u && *focus_id == PLAYERS_ID_GAMEPAD)
        *focus_id = PLAYERS_ID_KEYBOARD;
    return &hub_root;
}

/**
 * Builds the Controllers page.
 * @return The root of the tree.
 */
static const MwuiNode *build_select(void)
{
    int count = 0;
    select_nodes[count++] = player_row(PLAYERS_SCREEN_SELECT);
    select_nodes[count++] = head_gap;
    select_nodes[count++] = (MwuiNode){.kind = MWUI_CHOICE, .id = PLAYERS_ID_PLUGGED, .text_key = "select.plugged",
                                       .value_key = "select.plugged.value", .disabled = roster_fixed || player == 0};
    select_nodes[count++] = (MwuiNode){.kind = MWUI_CHOICE, .id = PLAYERS_ID_INPUT, .text_key = "select.input",
                                       .value_key = "select.input.value", .disabled = roster_fixed || !plugged(player)};
    select_nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = PLAYERS_ID_REFRESH, .text_key = "select.refresh"};
    select_nodes[count++] = (MwuiNode){.kind = MWUI_SPACER, .min_h = MWUI_ACTIONS_GAP};
    select_nodes[count++] = back_row;
    select_root = (MwuiNode){.kind = MWUI_PANEL, .min_w = MWUI_SUBPAGE_W, .compact = 1, .children = select_nodes,
                             .child_count = count};
    return &select_root;
}

/**
 * Adds the rows over the settings of the Gamepad page: the controllers, the tabs and, on the second tab, the rumble test.
 * @return The number of nodes of the page so far.
 */
static int pad_head(void)
{
    int count = 0;
    device_nodes[count++] = (MwuiNode){.kind = pads_turn() ? MWUI_TABS : MWUI_BUTTON, .id = PLAYERS_ID_PAD,
                                       .text_key = "pad.name"};
    device_nodes[count++] = (MwuiNode){.kind = MWUI_TABS, .id = PLAYERS_ID_PAD_TABS, .text_key = "pad.page"};
    device_nodes[count++] = head_gap;
    if (pad_tab)
        device_nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = PLAYERS_ID_VIBRATE, .text_key = "device.vibrate"};
    return count;
}

/**
 * Gives the row that copies the settings on show to every other controller. It greys while there is no other.
 * @param focus_id The row under the cursor, which moves to Back when this one greys.
 * @return The node.
 */
static MwuiNode apply_row(int *focus_id)
{
    const bool alone = !pads_turn();
    if (alone && *focus_id == PLAYERS_ID_APPLY)
        *focus_id = PLAYERS_ID_BACK;
    return (MwuiNode){.kind = MWUI_BUTTON, .id = PLAYERS_ID_APPLY, .text_key = "device.apply", .disabled = alone};
}

/**
 * Builds a device page. The gamepad page turns through the connected controllers over their settings, and ends in the copy of
 * the settings on show to all of them, which greys while there is no other.
 * @param device The device.
 * @param focus_id The row under the cursor, which moves to Back when the copy greys.
 * @return The root of the tree.
 */
static const MwuiNode *build_device(PlayersDevice device, int *focus_id)
{
    const bool pad = device == PLAYERS_DEVICE_PAD;
    shown_device = device;
    int rows = 0;
    const DeviceRow *row = device_rows(&rows);
    int count = 0;
    int from = 0;
    int to = rows;
    if (pad) {
        settle_pads();
        count = pad_head();
        from = pad_tab ? PAD_STICK_ROWS : 0;
        to = pad_tab ? rows : PAD_STICK_ROWS;
    }
    for (int i = from; i < to; ++i) {
        if (!Com_Format(device_keys[i][0], sizeof device_keys[i][0], "device.row.%d", i) ||
            !Com_Format(device_keys[i][1], sizeof device_keys[i][1], "device.value.%d", i))
            return nullptr;
        device_nodes[count++] = (MwuiNode){.kind = row[i].format == FORMAT_CHOICE ? MWUI_CHOICE : MWUI_SLIDER,
                                           .id = PLAYERS_ID_ROW_FIRST + i, .text_key = device_keys[i][0],
                                           .value_key = device_keys[i][1]};
    }
    float room = MWUI_ACTIONS_GAP;
    if (pad) {
        /* Both tabs are as tall as the longer one, so the actions stay in place. */
        const MwuiSpacing *spacing = &mwui_theme_shared()->spacing;
        const int shown = to - from + (pad_tab ? 1 : 0);
        room += (float)(PAD_STICK_ROWS - shown) * (spacing->compact_h + spacing->gap);
    }
    device_nodes[count++] = (MwuiNode){.kind = MWUI_SPACER, .min_h = room};
    if (pad)
        device_nodes[count++] = apply_row(focus_id);
    device_nodes[count++] = back_row;
    device_root = (MwuiNode){.kind = MWUI_PANEL, .min_w = MWUI_SUBPAGE_W, .compact = 1, .children = device_nodes,
                             .child_count = count};
    return &device_root;
}

/**
 * Builds the Key Bindings page for the tab on show. Every tab is as tall as the longest one, so the reset and Back right
 * under it stay in place.
 * @return The root of the tree.
 */
static const MwuiNode *build_bindings(void)
{
    const MwuiSpacing *spacing = &mwui_theme_shared()->spacing;
    IN_BindRow rows[IN_BINDING_PAGE_ROWS];
    const int listed = IN_CategoryRows(category, rows);
    int count = 0;
    bind_nodes[count++] = player_row(PLAYERS_SCREEN_BINDINGS);
    bind_nodes[count++] = (MwuiNode){.kind = MWUI_TABS, .id = PLAYERS_ID_TABS, .text_key = "bind.page"};
    bind_nodes[count++] = head_gap;
    bind_nodes[count++] = (MwuiNode){.kind = MWUI_HBOX, MWUI_CHILDREN(bind_header)};
    for (int row = 0; row < listed; ++row) {
        MwuiNode *cells = bind_cells[row];
        if (!Com_Format(bind_keys[row][0], sizeof bind_keys[row][0], "bind.row.%d", row))
            return nullptr;
        cells[0] = (MwuiNode){.kind = MWUI_LABEL, .text_key = bind_keys[row][0], .min_w = BIND_LABEL_W, .lead = 1};
        for (int slot = 0; slot < PLAYERS_SLOTS; ++slot) {
            const int cell = row * PLAYERS_SLOTS + slot;
            if (!Com_Format(bind_keys[row][1 + slot], sizeof bind_keys[row][1 + slot], "bind.cell.%d", cell))
                return nullptr;
            cells[1 + slot] = (MwuiNode){.kind = MWUI_BUTTON, .id = PLAYERS_ID_ROW_FIRST + cell,
                                         .text_key = bind_keys[row][1 + slot], .min_w = slot ? BIND_SECONDARY_W : BIND_PRIMARY_W};
        }
        const int primary = PLAYERS_ID_ROW_FIRST + row * PLAYERS_SLOTS;
        bind_steps[row] = (MwuiStep){.right = primary + 1,
                                     .up = row > 0 ? primary - PLAYERS_SLOTS : PLAYERS_ID_TABS,
                                     .down = row + 1 < listed ? primary + PLAYERS_SLOTS : PLAYERS_ID_RESET};
        cells[1].step = &bind_steps[row];
        bind_nodes[count++] = (MwuiNode){.kind = MWUI_HBOX, .children = cells, .child_count = BIND_CELLS};
    }
    const float missing = (float)(IN_BINDING_PAGE_ROWS - listed);
    bind_nodes[count++] = (MwuiNode){.kind = MWUI_SPACER,
                                     .min_h = MWUI_ACTIONS_GAP + missing * (spacing->compact_h + spacing->gap)};
    bind_nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = PLAYERS_ID_RESET, .text_key = "bind.reset"};
    bind_nodes[count++] = back_row;
    bind_root = (MwuiNode){.kind = MWUI_PANEL, .min_w = MWUI_SUBPAGE_W, .compact = 1, .children = bind_nodes,
                           .child_count = count};
    return &bind_root;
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
    const bool opening = *focus_id == 0; /* a refresh hands in the row the focus stands on, an opening none */
    int first = PLAYERS_ID_PLAYER;
    const MwuiNode *root = nullptr;
    settle_player(owner);
    switch (owner) {
    case PLAYERS_SCREEN_HUB:
        first = PLAYERS_ID_SELECT;
        root = build_hub(focus_id);
        break;
    case PLAYERS_SCREEN_RESET:
        first = PLAYERS_ID_NO;
        root = &reset_root;
        break;
    case PLAYERS_SCREEN_SELECT: root = build_select(); break;
    case PLAYERS_SCREEN_KEYBOARD:
        first = PLAYERS_ID_ROW_FIRST;
        root = build_device(PLAYERS_DEVICE_KEYBOARD, focus_id);
        break;
    case PLAYERS_SCREEN_GAMEPAD:
        first = PLAYERS_ID_PAD;
        root = build_device(PLAYERS_DEVICE_PAD, focus_id);
        break;
    case PLAYERS_SCREEN_BINDINGS: root = build_bindings(); break;
    default: return nullptr;
    }
    if (opening)
        *focus_id = first;
    return ConsoleFrame_Wrap(root);
}

/**
 * Gives the name a screen of this slice registers under.
 * @param owner A PLAYERS_SCREEN value.
 * @return The name of the screens.h entry, or nullptr for an owner this slice does not own.
 */
static const char *name_of(int owner)
{
    switch (owner) {
    case PLAYERS_SCREEN_HUB: return "Control options";
    case PLAYERS_SCREEN_BINDINGS: return "Key bindings";
    case PLAYERS_SCREEN_RESET: return "Reset bindings confirmation";
    case PLAYERS_SCREEN_SELECT: return "Controllers";
    case PLAYERS_SCREEN_KEYBOARD: return "Mouse and keyboard";
    case PLAYERS_SCREEN_GAMEPAD: return "Gamepad";
    default: return nullptr;
    }
}

/**
 * Registers the Controls pages.
 * A definition the registry refuses is a defect of this table, so the call reports it and aborts.
 */
void UI_ScreensPlayers(void)
{
    for (int i = 0; i < SCREEN_COUNT; ++i) {
        defs[i] = (UI_ScreenDef){.owner = owners[i], .backdrop = UI_BACKDROP_ROCK, .layer = UI_LAYER_MENU,
                                 .name = name_of(owners[i]), .build = build_of, .text = text_of, .level = level_of,
                                 .state = &owners[i], .type = &UI_SCREEN_MENU,
                                 .console_type = &UI_SCREEN_CONSOLE};
        char why[96] = "";
        int status = UI_ScreenCheck(&defs[i], why, sizeof why);
        if (status == MOTECH_OK)
            status = UI_ScreenRegister(&defs[i]);
        if (status != MOTECH_OK) {
            (void)fprintf(stderr, "players screen %d refused: %s (%s)\n", owners[i], motech_status_name(status), why);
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
 * Starts a visit of a page under Controls.
 * @param in_match True when a paused match stands behind the menu.
 */
void Players_PageEnter(bool in_match)
{
    category = IN_BIND_MOVEMENT;
    pad_tab = 0;
    pad_seat = 0;
    roster_fixed = in_match;
}

/**
 * Follows the controllers that are plugged in and pulled while the hub or the Gamepad page stands open.
 * @return MOTECH_OK, or the refusal of the refresh or of the close.
 */
int Players_Step(void)
{
    const int top = UI_ScreenTop(UI_LAYER_MENU);
    const bool page = top == PLAYERS_SCREEN_GAMEPAD;
    const bool follows = page || top == PLAYERS_SCREEN_HUB;
    if (!follows || !UI_SceneSettled(UI_LAYER_MENU))
        return MOTECH_OK; /* a page that still moves is looked at once it stands */
    const unsigned pads = connected_pads();
    if (page && pads == 0u)
        return UI_ScreenClose(top);
    return pads == shown_pads ? MOTECH_OK : UI_ScreenRefresh(top);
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
 * Turns the player a page shows to the next one the page offers, around the ends.
 * @param owner The screen that is up.
 * @param delta Minus one or one.
 */
void Players_PlayerTurn(int owner, int delta)
{
    const int step = delta < 0 ? IN_PLAYERS - 1 : 1;
    do {
        player = (player + step) % IN_PLAYERS;
    } while (!offered(owner, player));
}

/**
 * Plugs the player in on a free pad, or out.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for the first player or inside a match, or the refusal of the pad.
 */
int Players_PlugTurn(void)
{
    return roster_fixed ? MOTECH_ERR_INVALID : IN_SdlSeatPlug(player, !IN_SdlPadConnected(player));
}

/**
 * Turns the input of the player to the next connected one.
 * @param delta Minus one or one.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND when there is no other input, MOTECH_ERR_INVALID inside a match, or the refusal
 * of the pad.
 */
int Players_InputTurn(int delta)
{
    return roster_fixed ? MOTECH_ERR_INVALID : IN_SdlSeatTurn(player, delta);
}

/**
 * Opens every connected pad no player holds.
 */
void Players_InputsRefresh(void)
{
    (void)IN_SdlScan();
}

/**
 * Gives the device whose settings show.
 * @return The device.
 */
PlayersDevice Players_Device(void)
{
    return shown_device;
}

/**
 * Gives the seat whose settings show.
 * @return The zero based seat of the controller on show, or the first one, which has the keyboard and the mouse.
 */
int Players_DeviceSeat(void)
{
    return shown_device == PLAYERS_DEVICE_PAD ? pad_seat : 0;
}

/**
 * Turns the Gamepad page to the next connected controller, around the ends.
 * @param delta Minus one or one.
 */
void Players_PadTurn(int delta)
{
    const unsigned pads = connected_pads();
    const int step = delta < 0 ? IN_PLAYERS - 1 : 1;
    if (pads == 0u)
        return;
    do {
        pad_seat = (pad_seat + step) % IN_PLAYERS;
    } while ((pads >> (unsigned)pad_seat & 1u) == 0u);
}

/**
 * Gives every other connected controller the settings of the one on show.
 * @return True when every setting was taken, false and the reason in UI_BindingError otherwise.
 */
bool Players_PadApply(void)
{
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        if (seat == pad_seat || !has_pad(seat))
            continue;
        for (int row = 0; row < PAD_ROWS; ++row) {
            int minimum = 0;
            int maximum = 0;
            if (!device_set(seat, &pad_rows[row], device_value(&pad_rows[row], &minimum, &maximum)))
                return false;
        }
    }
    return true;
}

/**
 * Rumbles the controller on show once.
 * @return MOTECH_OK, or the refusal of the pad.
 */
int Players_VibrationTest(void)
{
    return IN_SdlRumble(pad_seat, 1.0f, VIBRATION_TEST_MS);
}

/**
 * Counts the setting rows of the device on show.
 * @return The number of rows.
 */
int Players_DeviceRows(void)
{
    int count = 0;
    (void)device_rows(&count);
    return count;
}

/**
 * Names the tuning row a setting row of the device on show edits.
 * @param row Zero based row.
 * @return An IN_Tune value, PLAYERS_TUNE_LAYOUT for the confirm button, or -1 for a row out of range.
 */
int Players_DeviceTune(int row)
{
    const DeviceRow *found = device_row(row);
    return found ? found->tune : -1;
}

/**
 * Changes one setting row of the device on show by its step. A choice goes around its ends, a number or a bar stops there.
 * @param row Zero based row.
 * @param delta Minus one or one.
 * @return True when the setting took the value, false and the reason in UI_BindingError otherwise.
 */
bool Players_DeviceAdjust(int row, int delta)
{
    const DeviceRow *found = device_row(row);
    if (!found)
        return false;
    int minimum = 0;
    int maximum = 0;
    const int now = device_value(found, &minimum, &maximum);
    int next = now + (delta < 0 ? -found->step : found->step);
    if (next > maximum)
        next = found->format == FORMAT_CHOICE ? minimum : maximum;
    else if (next < minimum)
        next = found->format == FORMAT_CHOICE ? maximum : minimum;
    return device_set(Players_DeviceSeat(), found, next);
}

/**
 * Gives the bindings tab on show.
 * @return An IN_BindCategory value.
 */
int Players_Category(void)
{
    return category;
}

/**
 * Turns the bindings tab by one, around the ends.
 * @param delta Minus one or one.
 */
void Players_CategoryTurn(int delta)
{
    category = (category + (delta < 0 ? IN_BIND_CATEGORY_COUNT - 1 : 1)) % IN_BIND_CATEGORY_COUNT;
}

/**
 * Turns the Gamepad page to its other tab.
 */
void Players_PadTabTurn(void)
{
    pad_tab = !pad_tab;
}

/**
 * Names the key a cell of the bindings tab on show holds, for the kind of device the player last used.
 * @param row Zero based row.
 * @param slot 0 for the primary key, 1 for the secondary one.
 * @return A MoTech key name, or nullptr for a cell with no key.
 */
const char *Players_CellKey(int row, int slot)
{
    IN_BindRow bound;
    if (slot < 0 || slot >= PLAYERS_SLOTS || !bind_row(row, &bound))
        return nullptr;
    const char *keys[PLAYERS_SLOTS];
    return slot < row_keys(bound, keys) ? keys[slot] : nullptr;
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
 * Starts the capture for a cell of the bindings tab on show. The caught key takes the place of the key of the cell.
 * @param row Zero based row.
 * @param slot 0 for the primary key, 1 for the secondary one.
 * @return True when the capture started, false for a cell the tab does not have or while another capture runs.
 */
bool Players_CaptureCell(int row, int slot)
{
    IN_BindRow bound;
    if (slot < 0 || slot >= PLAYERS_SLOTS)
        return false;
    if (capture_row >= 0 || !bind_row(row, &bound))
        return false;
    const char *replaced = Players_CellKey(row, slot);
    if (!capture_for(bound, replaced))
        return false;
    capture_row = row;
    capture_slot = slot;
    return true;
}

/**
 * Applies the key a running capture caught.
 */
void Players_CapturePoll(void)
{
    if (capture_row < 0)
        return;
    const int result = UI_BindingPoll();
    if (result == 0)
        return;
    capture_row = -1;
    if (result < 0 && UI_BindingError()[0])
        (void)fprintf(stderr, "players menu bind refused: %s\n", UI_BindingError());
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
