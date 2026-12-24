/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The Player Options pages as UI_Scene trees over the config binds, the seats and the tuning cvars.
 *
 * Screens 5, 20003, 20013, 20022, 20023 and 20031. Every tree is built from nodes alone: the design size comes from the
 * scene and the placement from the solved boxes. The words and values of the rows are read live through the text callback,
 * so a bind or a setting edited by the game side shows on the next emit without a rebuild.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "input/in_actions.h"
#include "input/in_control_labels.h"
#include "input/in_keyboard.h"
#include "input/in_pad.h"
#include "input/in_sdl.h"
#include "input/in_seat.h"
#include "input/in_tune.h"
#include "motech/cvar.h"
#include "motech/engine.h"
#include "motech/status.h"
#include "sys/sys_engine.h"
#include "ui/binding_menu.h"
#include "ui/hud.h"
#include "ui/mwui_theme.h"
#include "ui/screens/console_frame.h"
#include "ui/screens/players_state.h"
#include "ui/screens/rom_text.h"
#include "ui/steel_caps.h"

enum {
    TEXT_SLOTS = 16,
    TEXT_BYTES = 64,
    NAME_CHARS = 24, /* the longest device name a row shows */
    KEYS_READ = 8,
    BIND_CELLS = 1 + PLAYERS_SLOTS, /* the caption and the keys of a bindings row */
    BIND_NODES = IN_BINDING_PAGE_ROWS + 6,
    DEVICE_ROWS_MAX = 11,
    DEVICE_NODES = DEVICE_ROWS_MAX + 4,
    SELECT_NODES = 7,
    SETTINGS_NODES = 5,
    VIBRATION_TEST_MS = 400,
    SCREEN_COUNT = 6
};

/* The columns of a bindings row. The two outer ones are as wide as each other, so the primary keys stand in the middle of the
 * page and left from them leads nowhere. */
#define BIND_SIDE_W 112.0f
#define BIND_MIDDLE_W 78.0f

/* The room above and under the rows of the short pages, so the hub, Select Players and Player Settings stand equally tall. */
#define HUB_TOP_H 18.0f
#define HUB_FOOT_H 20.0f
#define SELECT_GAP_H 23.0f
#define SETTINGS_GAP_H 39.0f

/** Display words of the fixed keys. A row with rom_id 0 is a port word: the cartridge has no such string. */
static const struct {
    const char *key;
    int rom_id;
    const char *text;
} words[] = {
    {"hub.select", 0, "SELECT PLAYERS"},
    {"hub.settings", 0, "PLAYER SETTINGS"},
    {"hub.bindings", 0, "GAME BINDINGS"},
    {"hub.devices", 0, "INPUT DEVICES"},
    {"select.plugged", 0, "PLUGGED IN"},
    {"select.input", 0, "INPUT"},
    {"select.refresh", 0, "REFRESH INPUTS"},
    {"settings.hud", 0, "HUD LAYOUT:"},
    {"device.vibrate", 0, "TEST VIBRATION"},
    {"bind.primary", 0, "PRIMARY"},
    {"bind.secondary", 0, "SECONDARY"},
    {"bind.reset", 0, "RESET DEFAULTS"},
    {"reset.title", 0, "RESET BINDINGS?"},
    {"reset.yes", ROM_TEXT_YES, nullptr},
    {"reset.no", ROM_TEXT_NO, nullptr},
    {"players.back", ROM_TEXT_GO_BACK, nullptr},
};

/** The cartridge's PLAYER 1 to PLAYER 4 strings, one per seat. */
static const int player_words[IN_PLAYERS] = {ROM_TEXT_PLAYER_1, ROM_TEXT_PLAYER_2, ROM_TEXT_PLAYER_3, ROM_TEXT_PLAYER_4};

/** How a device row shows its value. */
typedef enum DeviceFormat { FORMAT_NUMBER, FORMAT_TENTHS, FORMAT_PERCENT, FORMAT_BAR, FORMAT_CHOICE } DeviceFormat;

/** One setting row of the Input Devices page. */
typedef struct DeviceRow {
    const char *name;
    int tune;
    DeviceFormat format;
    int step;
    const char *choices[4]; /* the words of a choice from its smallest value up */
} DeviceRow;

#define SWITCH_WORDS {"OFF", "ON"}

/** The rows of the keyboard and mouse. The look is the raw mouse count, so there is no raw input, acceleration or smoothing. */
static const DeviceRow keyboard_rows[] = {
    {"MOUSE SENSITIVITY", IN_TUNE_MOUSE_SENSITIVITY, FORMAT_TENTHS, 1, {nullptr}},
    {"INVERT Y", IN_TUNE_MOUSE_INVERT, FORMAT_CHOICE, 1, SWITCH_WORDS},
    {"WALK MODE", IN_TUNE_WALK_MODE, FORMAT_CHOICE, 1, {"HOLD", "TOGGLE"}},
    {"WEAPON WHEEL", IN_TUNE_WHEEL_KEY, FORMAT_CHOICE, 1, {"HOLD", "TOGGLE", "OFF"}},
    {"NUMBER KEYS", IN_TUNE_NUMBER_KEYS, FORMAT_CHOICE, 1, SWITCH_WORDS},
};

/** The rows of a gamepad. Each edits the table of the seat the page shows. */
static const DeviceRow pad_rows[] = {
    {"LOOK SENSITIVITY", IN_TUNE_LOOK_SENSITIVITY, FORMAT_NUMBER, 1, {nullptr}},
    {"INVERT LOOK", IN_TUNE_LOOK_INVERT_Y, FORMAT_CHOICE, 1, SWITCH_WORDS},
    {"INVERT LOOK X", IN_TUNE_LOOK_INVERT_X, FORMAT_CHOICE, 1, SWITCH_WORDS},
    {"LOOK CURVE", IN_TUNE_LOOK_CURVE, FORMAT_CHOICE, 1, {"LINEAR", "PRECISE", "DYNAMIC"}},
    {"MOVE DEAD ZONE", IN_TUNE_MOVE_DEAD_ZONE, FORMAT_PERCENT, 1, {nullptr}},
    {"LOOK DEAD ZONE", IN_TUNE_LOOK_DEAD_ZONE, FORMAT_PERCENT, 1, {nullptr}},
    {"STICK LAYOUT", IN_TUNE_STICK_LAYOUT, FORMAT_CHOICE, 1, {"DEFAULT", "SOUTHPAW"}},
    {"TRIGGER THRESHOLD", IN_TUNE_TRIGGER_THRESHOLD, FORMAT_PERCENT, 5, {nullptr}},
    {"RUMBLE", IN_TUNE_VIBRATION, FORMAT_CHOICE, 1, SWITCH_WORDS},
    {"RUMBLE POWER", IN_TUNE_VIBRATION_STRENGTH, FORMAT_BAR, 10, {nullptr}},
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
static bool second_device; /* the first player asked for the pad beside the keyboard and mouse */
static PlayersDevice shown_device = PLAYERS_DEVICE_KEYBOARD;
static bool roster_fixed;
static int capture_row = -1;
static int capture_slot;
static char text_pool[TEXT_SLOTS][TEXT_BYTES];
static unsigned text_next;

static int owners[SCREEN_COUNT] = {PLAYERS_SCREEN_HUB,      PLAYERS_SCREEN_BINDINGS, PLAYERS_SCREEN_RESET,
                                   PLAYERS_SCREEN_SELECT,   PLAYERS_SCREEN_DEVICES,  PLAYERS_SCREEN_SETTINGS};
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
    return end != key + length && !*end && row >= 0 ? (int)row : -1;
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
 * Tells whether the player plays on a gamepad.
 * @return True for a player with a pad, the scripted one included.
 */
static bool has_pad(void)
{
    return IN_SdlPadConnected(player) || (player > 0 && plugged(player));
}

/**
 * Picks the device the Input Devices page shows from the ones the player has now.
 */
static void settle_device(void)
{
    if (player == 0 && !(second_device && has_pad()))
        shown_device = PLAYERS_DEVICE_KEYBOARD;
    else
        shown_device = has_pad() ? PLAYERS_DEVICE_PAD : PLAYERS_DEVICE_NONE;
}

/**
 * Gives the rows of the device on show.
 * @param count Receives the number of rows.
 * @return The rows, or nullptr for no device.
 */
static const DeviceRow *device_rows(int *count)
{
    switch (shown_device) {
    case PLAYERS_DEVICE_KEYBOARD: *count = KEYBOARD_ROWS; return keyboard_rows;
    case PLAYERS_DEVICE_PAD: *count = PAD_ROWS; return pad_rows;
    case PLAYERS_DEVICE_NONE: break;
    }
    *count = 0;
    return nullptr;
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
 * Reads the value and the limits of a setting row for the player.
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
        return IN_SeatLayout(player) == MOTECH_SEAT_EAST_CONFIRM ? 1 : 0;
    }
    (void)IN_TuneRange(row->tune, minimum, maximum);
    return UI_BindingTuneGet(player, row->tune);
}

/**
 * Gives the value text of a setting row.
 * @param row The row.
 * @return The words.
 */
static const char *device_value_text(const DeviceRow *row)
{
    int minimum = 0;
    int maximum = 0;
    const int value = device_value(row, &minimum, &maximum);
    char *text = slot_text();
    switch (row->format) {
    case FORMAT_CHOICE: return row->choices[value - minimum];
    case FORMAT_TENTHS: (void)snprintf(text, TEXT_BYTES, "%d.%d", value / 10, value % 10); break;
    case FORMAT_PERCENT:
    case FORMAT_BAR: (void)snprintf(text, TEXT_BYTES, "%d%%", value); break;
    case FORMAT_NUMBER: (void)snprintf(text, TEXT_BYTES, "%d", value); break;
    }
    return text;
}

/**
 * Gives the name of the pad of the player in capitals, cut at a word end when it is longer than a row shows.
 * @return The words.
 */
static const char *pad_name(void)
{
    const char *name = IN_SdlPadName(player);
    if (!name || !*name)
        return "GAMEPAD";
    char *text = slot_text();
    size_t length = 0;
    for (; name[length] && length < NAME_CHARS; ++length) {
        const unsigned char c = (unsigned char)name[length];
        text[length] = c >= 32 && c < 127 ? (char)toupper(c) : '-';
    }
    if (name[length] && name[length] != ' ') {
        size_t word = length;
        while (word > 0 && text[word - 1] != ' ')
            --word;
        length = word > 0 ? word : length;
    }
    while (length > 0 && text[length - 1] == ' ')
        --length;
    text[length] = '\0';
    return text;
}

/**
 * Gives the name of a device.
 * @param device The device.
 * @param none The words for no device.
 * @return The words.
 */
static const char *device_name(PlayersDevice device, const char *none)
{
    return device == PLAYERS_DEVICE_PAD ? pad_name() : device == PLAYERS_DEVICE_KEYBOARD ? "KEYBOARD AND MOUSE" : none;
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
 * Lists the keys of a bindings row that belong to the kind of device the player last used.
 * @param row The row.
 * @param keys Receives up to PLAYERS_SLOTS key names.
 * @return The number of keys written.
 */
static int row_keys(IN_BindRow row, const char *keys[PLAYERS_SLOTS])
{
    const char *all[KEYS_READ];
    const size_t count = row.menu ? UI_BindingMenuKeys(row.target, all, KEYS_READ)
                                  : UI_BindingKeys(player, row.target, all, KEYS_READ);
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
    if (row.menu || player != 0 || IN_SeatFamily(player) != MOTECH_PROMPT_KEYBOARD)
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
    (void)snprintf(text, TEXT_BYTES, MWUI_CAP_MARK "%s" MWUI_CAP_MARK, image);
    return text;
}

/**
 * Reads the HUD layout cvar of the player.
 * @return The cvar, or nullptr before the engine registered it.
 */
static const MoTechCvar *hud_cvar(void)
{
    MoTechEngine *engine = Sys_Engine();
    return engine ? motech_cvar_find(motech_engine_cvars(engine), hud_corners_cvar(player)) : nullptr;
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
    Players_CapturePoll();
    for (size_t i = 0; i < sizeof words / sizeof words[0]; ++i)
        if (!strcmp(words[i].key, key))
            return words[i].rom_id ? RomText(words[i].rom_id) : words[i].text;
    if (!strcmp(key, "players.player"))
        return RomText(player_words[player]);
    if (!strcmp(key, "select.plugged.value"))
        return plugged(player) ? "ON" : "OFF";
    if (!strcmp(key, "select.input.value"))
        return device_name(has_pad() ? PLAYERS_DEVICE_PAD : player == 0 ? PLAYERS_DEVICE_KEYBOARD : PLAYERS_DEVICE_NONE, "NONE");
    if (!strcmp(key, "settings.hud.value")) {
        const MoTechCvar *corners = hud_cvar();
        return !corners ? nullptr : corners->integer ? "CORNERS" : "CENTRE";
    }
    if (!strcmp(key, "device.name"))
        return device_name(shown_device, "NO DEVICE ASSIGNED");
    if (!strcmp(key, "bind.page"))
        return IN_CategoryLabel(category);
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
 * Gives the level of a bar row of the Input Devices page.
 * @param state The owner of the screen, unused.
 * @param id The node id of the row.
 * @return The value of the row between its range ends as a fraction from zero to one, zero for an id that is no bar.
 */
static float level_of(void *state, int id)
{
    (void)state;
    const DeviceRow *row = device_row(id - PLAYERS_ID_ROW_FIRST);
    if (!row || row->format != FORMAT_BAR)
        return 0.0f;
    int minimum = 0;
    int maximum = 0;
    const int value = device_value(row, &minimum, &maximum);
    return maximum > minimum ? (float)(value - minimum) / (float)(maximum - minimum) : 0.0f;
}

/* The trees. A constant tree never holds a position, an inset or a color. */
static const MwuiNode hub_rows[] = {
    {.kind = MWUI_SPACER, .min_h = HUB_TOP_H},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_SELECT, .text_key = "hub.select"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_SETTINGS, .text_key = "hub.settings"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_BINDINGS, .text_key = "hub.bindings"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_DEVICES, .text_key = "hub.devices"},
    {.kind = MWUI_SPACER, .min_h = HUB_FOOT_H},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_BACK, .text_key = "players.back"},
};
static const MwuiNode hub_root = {.kind = MWUI_PANEL, .min_w = PLAYERS_HUB_PANEL_W, MWUI_CHILDREN(hub_rows)};

static const MwuiNode reset_rows[] = {
    {.kind = MWUI_LABEL, .text_key = "reset.title"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_YES, .text_key = "reset.yes"},
    {.kind = MWUI_BUTTON, .id = PLAYERS_ID_NO, .text_key = "reset.no"},
};
static const MwuiNode reset_root = {.kind = MWUI_PANEL, MWUI_CHILDREN(reset_rows)};

static const MwuiNode bind_header[BIND_CELLS] = {
    {.kind = MWUI_SPACER, .min_w = BIND_SIDE_W},
    {.kind = MWUI_LABEL, .text_key = "bind.primary", .min_w = BIND_MIDDLE_W},
    {.kind = MWUI_LABEL, .text_key = "bind.secondary", .min_w = BIND_SIDE_W},
};

static const MwuiNode back_row = {.kind = MWUI_BUTTON, .id = PLAYERS_ID_BACK, .text_key = "players.back"};

/* The other pages are built per open and per refresh, because their rows follow the players, the devices and the tab. */
static MwuiNode select_nodes[SELECT_NODES];
static MwuiNode settings_nodes[SETTINGS_NODES];
static MwuiNode device_nodes[DEVICE_NODES];
static char device_keys[DEVICE_ROWS_MAX][2][20];
static MwuiNode bind_nodes[BIND_NODES];
static MwuiNode bind_cells[IN_BINDING_PAGE_ROWS][BIND_CELLS];
static char bind_keys[IN_BINDING_PAGE_ROWS][BIND_CELLS][20];
static MwuiNode select_root, settings_root, device_root, bind_root;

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
 * Builds the Select Players page.
 * @return The root of the tree.
 */
static const MwuiNode *build_select(void)
{
    const MwuiNode gap = {.kind = MWUI_SPACER, .min_h = SELECT_GAP_H};
    int count = 0;
    select_nodes[count++] = player_row(PLAYERS_SCREEN_SELECT);
    select_nodes[count++] = gap;
    select_nodes[count++] = (MwuiNode){.kind = MWUI_CHOICE, .id = PLAYERS_ID_PLUGGED, .text_key = "select.plugged",
                                       .value_key = "select.plugged.value", .disabled = roster_fixed || player == 0};
    select_nodes[count++] = (MwuiNode){.kind = MWUI_CHOICE, .id = PLAYERS_ID_INPUT, .text_key = "select.input",
                                       .value_key = "select.input.value", .disabled = roster_fixed || !plugged(player)};
    select_nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = PLAYERS_ID_REFRESH, .text_key = "select.refresh"};
    select_nodes[count++] = gap;
    select_nodes[count++] = back_row;
    select_root = (MwuiNode){.kind = MWUI_PANEL, .min_w = PLAYERS_SELECT_PANEL_W, .children = select_nodes, .child_count = count};
    return &select_root;
}

/**
 * Builds the Player Settings page.
 * @return The root of the tree.
 */
static const MwuiNode *build_settings(void)
{
    const MwuiNode gap = {.kind = MWUI_SPACER, .min_h = SETTINGS_GAP_H};
    int count = 0;
    settings_nodes[count++] = player_row(PLAYERS_SCREEN_SETTINGS);
    settings_nodes[count++] = gap;
    settings_nodes[count++] = (MwuiNode){.kind = MWUI_CHOICE, .id = PLAYERS_ID_HUD, .text_key = "settings.hud",
                                         .value_key = "settings.hud.value"};
    settings_nodes[count++] = gap;
    settings_nodes[count++] = back_row;
    settings_root = (MwuiNode){.kind = MWUI_PANEL, .min_w = PLAYERS_HUB_PANEL_W, .children = settings_nodes, .child_count = count};
    return &settings_root;
}

/**
 * Builds the Input Devices page for the device on show.
 * @return The root of the tree.
 */
static const MwuiNode *build_devices(void)
{
    settle_device();
    const bool pad = shown_device == PLAYERS_DEVICE_PAD;
    const bool both = player == 0 && has_pad();
    int rows = 0;
    const DeviceRow *row = device_rows(&rows);
    int count = 0;
    device_nodes[count++] = player_row(PLAYERS_SCREEN_DEVICES);
    device_nodes[count++] = (MwuiNode){.kind = both ? MWUI_TABS : MWUI_BUTTON, .id = PLAYERS_ID_DEVICE, .text_key = "device.name"};
    if (pad)
        device_nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = PLAYERS_ID_VIBRATE, .text_key = "device.vibrate"};
    for (int i = 0; i < rows; ++i) {
        (void)snprintf(device_keys[i][0], sizeof device_keys[i][0], "device.row.%d", i);
        (void)snprintf(device_keys[i][1], sizeof device_keys[i][1], "device.value.%d", i);
        device_nodes[count++] = (MwuiNode){.kind = row[i].format == FORMAT_BAR ? MWUI_SLIDER : MWUI_CHOICE,
                                           .id = PLAYERS_ID_ROW_FIRST + i, .text_key = device_keys[i][0],
                                           .value_key = device_keys[i][1]};
    }
    device_nodes[count++] = back_row;
    device_root = (MwuiNode){.kind = MWUI_PANEL, .min_w = pad ? PLAYERS_PAD_PANEL_W : PLAYERS_HUB_PANEL_W,
                             .children = device_nodes, .child_count = count};
    return &device_root;
}

/**
 * Builds the Game Bindings page for the tab on show. Every tab is as tall as the longest one, so Go Back stays in place.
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
    bind_nodes[count++] = (MwuiNode){.kind = MWUI_HBOX, MWUI_CHILDREN(bind_header)};
    for (int row = 0; row < listed; ++row) {
        MwuiNode *cells = bind_cells[row];
        (void)snprintf(bind_keys[row][0], sizeof bind_keys[row][0], "bind.row.%d", row);
        cells[0] = (MwuiNode){.kind = MWUI_LABEL, .text_key = bind_keys[row][0], .min_w = BIND_SIDE_W, .caption = 1, .lead = 1};
        for (int slot = 0; slot < PLAYERS_SLOTS; ++slot) {
            const int cell = row * PLAYERS_SLOTS + slot;
            (void)snprintf(bind_keys[row][1 + slot], sizeof bind_keys[row][1 + slot], "bind.cell.%d", cell);
            cells[1 + slot] = (MwuiNode){.kind = MWUI_BUTTON, .id = PLAYERS_ID_ROW_FIRST + cell,
                                         .text_key = bind_keys[row][1 + slot], .min_w = slot ? BIND_SIDE_W : BIND_MIDDLE_W};
        }
        bind_nodes[count++] = (MwuiNode){.kind = MWUI_HBOX, .children = cells, .child_count = BIND_CELLS};
    }
    bind_nodes[count++] = (MwuiNode){.kind = MWUI_BUTTON, .id = PLAYERS_ID_RESET, .text_key = "bind.reset"};
    const int missing = IN_BINDING_PAGE_ROWS - listed;
    if (missing > 0)
        bind_nodes[count++] = (MwuiNode){.kind = MWUI_SPACER,
                                         .min_h = (float)missing * (spacing->row_h + spacing->gap) - spacing->gap};
    bind_nodes[count++] = back_row;
    bind_root = (MwuiNode){.kind = MWUI_PANEL, .children = bind_nodes, .child_count = count};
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
        root = &hub_root;
        break;
    case PLAYERS_SCREEN_RESET:
        first = PLAYERS_ID_NO;
        root = &reset_root;
        break;
    case PLAYERS_SCREEN_SELECT: root = build_select(); break;
    case PLAYERS_SCREEN_SETTINGS: root = build_settings(); break;
    case PLAYERS_SCREEN_DEVICES: root = build_devices(); break;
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
    case PLAYERS_SCREEN_HUB: return "Player options";
    case PLAYERS_SCREEN_BINDINGS: return "Bindings";
    case PLAYERS_SCREEN_RESET: return "Reset bindings confirmation";
    case PLAYERS_SCREEN_SELECT: return "Select players";
    case PLAYERS_SCREEN_DEVICES: return "Input devices";
    case PLAYERS_SCREEN_SETTINGS: return "Player settings";
    default: return nullptr;
    }
}

/**
 * Registers the Player Options pages.
 * A definition the registry refuses is a defect of this table, so the call reports it and aborts.
 */
void UI_ScreensPlayers(void)
{
    for (int i = 0; i < SCREEN_COUNT; ++i) {
        defs[i] = (UI_ScreenDef){.owner = owners[i], .backdrop = UI_BACKDROP_LIVE, .layer = UI_LAYER_MENU,
                                 .name = name_of(owners[i]), .build = build_of, .text = text_of, .level = level_of,
                                 .state = &owners[i]};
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
 * Starts a visit of a page under Player Options.
 * @param in_match True when a paused match stands behind the menu.
 */
void Players_PageEnter(bool in_match)
{
    category = IN_BIND_MOVEMENT;
    second_device = false;
    roster_fixed = in_match;
    settle_device();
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
    second_device = false;
    settle_device();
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
 * Turns the HUD layout of the player between the corners and the centre.
 * @return MOTECH_OK, or the refusal of the cvar.
 */
int Players_HudTurn(void)
{
    const MoTechCvar *corners = hud_cvar();
    if (!corners)
        return MOTECH_ERR_NOT_FOUND;
    return motech_cvar_set(motech_engine_cvars(Sys_Engine()), corners->name, corners->integer ? "0" : "1");
}

/**
 * Gives the device the Input Devices page shows for the player.
 * @return The device, PLAYERS_DEVICE_NONE for a player with none.
 */
PlayersDevice Players_Device(void)
{
    return shown_device;
}

/**
 * Turns the Input Devices page to the other device of a player with two.
 */
void Players_DeviceTurn(void)
{
    second_device = player == 0 && has_pad() && !second_device;
    settle_device();
}

/**
 * Rumbles the pad of the player once.
 * @return MOTECH_OK, or the refusal of the pad.
 */
int Players_VibrationTest(void)
{
    return IN_SdlRumble(player, 1.0f, VIBRATION_TEST_MS);
}

/**
 * Counts the setting rows of the device on show.
 * @return The number of rows, 0 for no device.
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
 * Turns one setting row of the device on show by its step.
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
        next = minimum;
    else if (next < minimum)
        next = found->format == FORMAT_CHOICE ? maximum : minimum;
    if (found->tune == PLAYERS_TUNE_LAYOUT)
        return IN_SeatLayoutSet(player, next ? MOTECH_SEAT_EAST_CONFIRM : MOTECH_SEAT_SOUTH_CONFIRM) == MOTECH_OK;
    return UI_BindingTuneSet(player, found->tune, next);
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
    if (capture_row >= 0 || slot < 0 || slot >= PLAYERS_SLOTS || !bind_row(row, &bound))
        return false;
    const char *replaced = Players_CellKey(row, slot);
    if (!(bound.menu ? UI_BindingCaptureMenu(bound.target, replaced) : UI_BindingCapture(player, bound.target, replaced)))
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
