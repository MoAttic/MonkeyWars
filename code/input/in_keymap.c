/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The bridge between config.cfg binds and the MoTech input maps.
 */
#include "in_keymap.h"

#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include "in_log.h"
#include "motech/engine.h"
#include "qcommon/com_format.h"
#include "qcommon/com_hash.h"

enum { SCANCODE_LIMIT = SDL_SCANCODE_COUNT, MOUSE_BUTTONS = 8, PAD_KEYS = 32, KEY_NAME_MAX = 16 };

static const struct {
    int scancode;
    const char *name;
} keyboard_keys[] = {
    {SDL_SCANCODE_A, "a"}, {SDL_SCANCODE_B, "b"}, {SDL_SCANCODE_C, "c"}, {SDL_SCANCODE_D, "d"},
    {SDL_SCANCODE_E, "e"}, {SDL_SCANCODE_F, "f"}, {SDL_SCANCODE_G, "g"}, {SDL_SCANCODE_H, "h"},
    {SDL_SCANCODE_I, "i"}, {SDL_SCANCODE_J, "j"}, {SDL_SCANCODE_K, "k"}, {SDL_SCANCODE_L, "l"},
    {SDL_SCANCODE_M, "m"}, {SDL_SCANCODE_N, "n"}, {SDL_SCANCODE_O, "o"}, {SDL_SCANCODE_P, "p"},
    {SDL_SCANCODE_Q, "q"}, {SDL_SCANCODE_R, "r"}, {SDL_SCANCODE_S, "s"}, {SDL_SCANCODE_T, "t"},
    {SDL_SCANCODE_U, "u"}, {SDL_SCANCODE_V, "v"}, {SDL_SCANCODE_W, "w"}, {SDL_SCANCODE_X, "x"},
    {SDL_SCANCODE_Y, "y"}, {SDL_SCANCODE_Z, "z"}, {SDL_SCANCODE_1, "1"}, {SDL_SCANCODE_2, "2"},
    {SDL_SCANCODE_3, "3"}, {SDL_SCANCODE_4, "4"}, {SDL_SCANCODE_5, "5"}, {SDL_SCANCODE_6, "6"},
    {SDL_SCANCODE_7, "7"}, {SDL_SCANCODE_8, "8"}, {SDL_SCANCODE_9, "9"}, {SDL_SCANCODE_0, "0"},
    {SDL_SCANCODE_MINUS, "-"}, {SDL_SCANCODE_EQUALS, "="}, {SDL_SCANCODE_LEFTBRACKET, "["},
    {SDL_SCANCODE_RIGHTBRACKET, "]"}, {SDL_SCANCODE_BACKSLASH, "\\"}, {SDL_SCANCODE_SEMICOLON, "semicolon"},
    {SDL_SCANCODE_APOSTROPHE, "quote"}, {SDL_SCANCODE_GRAVE, "`"}, {SDL_SCANCODE_COMMA, ","},
    {SDL_SCANCODE_PERIOD, "."}, {SDL_SCANCODE_SLASH, "/"}, {SDL_SCANCODE_SPACE, "space"},
    {SDL_SCANCODE_RETURN, "enter"}, {SDL_SCANCODE_TAB, "tab"}, {SDL_SCANCODE_ESCAPE, "escape"},
    {SDL_SCANCODE_BACKSPACE, "backspace"}, {SDL_SCANCODE_DELETE, "delete"}, {SDL_SCANCODE_UP, "up"},
    {SDL_SCANCODE_DOWN, "down"}, {SDL_SCANCODE_LEFT, "left"}, {SDL_SCANCODE_RIGHT, "right"},
    {SDL_SCANCODE_F1, "f1"}, {SDL_SCANCODE_F2, "f2"}, {SDL_SCANCODE_F3, "f3"}, {SDL_SCANCODE_F4, "f4"},
    {SDL_SCANCODE_F5, "f5"}, {SDL_SCANCODE_F6, "f6"}, {SDL_SCANCODE_F7, "f7"}, {SDL_SCANCODE_F8, "f8"},
    {SDL_SCANCODE_F9, "f9"}, {SDL_SCANCODE_F10, "f10"}, {SDL_SCANCODE_F11, "f11"}, {SDL_SCANCODE_F12, "f12"},
    {SDL_SCANCODE_LSHIFT, "lshift"}, {SDL_SCANCODE_LCTRL, "lctrl"}, {SDL_SCANCODE_LALT, "lalt"},
    {SDL_SCANCODE_RSHIFT, "rshift"}, {SDL_SCANCODE_RCTRL, "rctrl"}, {SDL_SCANCODE_RALT, "ralt"}};

#define KEYBOARD_KEY_COUNT (sizeof keyboard_keys / sizeof keyboard_keys[0])
#define NAME_COUNT (KEYBOARD_KEY_COUNT + MOUSE_BUTTONS + PAD_KEYS)

static uint32_t scancode_code[SCANCODE_LIMIT];
static uint32_t mouse_code[MOUSE_BUTTONS + 1];
static char names[NAME_COUNT][KEY_NAME_MAX];
static bool ready;

/**
 * Gives the SDL number of the mouse button a key name counts. SDL numbers the buttons from left to right, so its right button
 * is 3. The key names count the right button as mouse2 and the middle one as mouse3.
 * @param number The number in the key name, 1 for mouse1.
 * @return The SDL mouse button number.
 */
static unsigned named_button(unsigned number)
{
    switch (number) {
    case 2: return SDL_BUTTON_RIGHT;
    case 3: return SDL_BUTTON_MIDDLE;
    default: return number;
    }
}

/**
 * Builds the scancode and mouse button tables from the MoTech key names.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when MoTech refuses a key name the plugin needs.
 */
int IN_KeymapInit(void)
{
    size_t next = 0;
    for (size_t i = 0; i < KEYBOARD_KEY_COUNT; ++i) {
        MoTechInputSource source;
        if (motech_config_key_parse(keyboard_keys[i].name, &source) != MOTECH_OK || source.device != MOTECH_DEVICE_KEYBOARD) {
            IN_Log(MOTECH_LOG_ERROR, "MoTech refuses the key name %s", keyboard_keys[i].name);
            return MOTECH_ERR_CONTRACT;
        }
        scancode_code[keyboard_keys[i].scancode] = source.code;
        if (!Com_Format(names[next++], KEY_NAME_MAX, "%s", keyboard_keys[i].name))
            return MOTECH_ERR_CONTRACT;
    }
    for (unsigned button = 1; button <= MOUSE_BUTTONS; ++button) {
        char name[KEY_NAME_MAX] = "";
        MoTechInputSource source;
        if (!Com_Format(name, sizeof name, "mouse%u", button) ||
            motech_config_key_parse(name, &source) != MOTECH_OK || source.device != MOTECH_DEVICE_MOUSE) {
            IN_Log(MOTECH_LOG_ERROR, "MoTech refuses the key name %s", name);
            return MOTECH_ERR_CONTRACT;
        }
        mouse_code[named_button(button)] = source.code;
        memcpy(names[next++], name, sizeof name);
    }
    for (unsigned pad = 0; pad < PAD_KEYS; ++pad) {
        char name[KEY_NAME_MAX] = "";
        MoTechInputSource source;
        const bool parsed = Com_Format(name, sizeof name, "pad%u", pad) && motech_config_key_parse(name, &source) == MOTECH_OK;
        if (!parsed || source.device != MOTECH_DEVICE_GAMEPAD || source.code != pad) {
            IN_Log(MOTECH_LOG_ERROR, "MoTech refuses the key name %s", name);
            return MOTECH_ERR_CONTRACT;
        }
        memcpy(names[next++], name, sizeof name);
    }
    ready = true;
    return MOTECH_OK;
}

/**
 * Looks up the MoTech key code of an SDL scancode.
 * @param scancode An SDL_Scancode value.
 * @return The MoTech keyboard code, or 0 for a key the config cannot name.
 */
uint32_t IN_KeymapKeyCode(int scancode)
{
    return ready && scancode > 0 && scancode < SCANCODE_LIMIT ? scancode_code[scancode] : 0;
}

/**
 * Looks up the MoTech key code of an SDL mouse button.
 * @param button SDL mouse button number: 1 left, 2 middle, 3 right.
 * @return The MoTech mouse code, or 0 for a button the config cannot name.
 */
uint32_t IN_KeymapMouseCode(int button)
{
    return ready && button >= 1 && button <= MOUSE_BUTTONS ? mouse_code[button] : 0;
}

/**
 * Counts the key names the config can bind.
 * @return The number of names IN_KeymapName returns.
 */
size_t IN_KeymapNameCount(void)
{
    return ready ? NAME_COUNT : 0;
}

/**
 * Names one bindable key.
 * @param index Index below IN_KeymapNameCount.
 * @return The lowercase key name, or nullptr for an index out of range.
 */
const char *IN_KeymapName(size_t index)
{
    return ready && index < NAME_COUNT ? names[index] : nullptr;
}

/** The pad keys bound to each menu action, one bit for each pad key number. Every pad reads them for its own seat. */
static uint32_t menu_pad_keys[IN_MENU_COUNT];

/**
 * Gives the pad keys bound to a menu action.
 * @param target An IN_MenuTarget value.
 * @return One bit for each pad key number, 0 for a target out of range.
 */
uint32_t IN_KeymapMenuPadKeys(int target)
{
    return target >= 0 && target < IN_MENU_COUNT ? menu_pad_keys[target] : 0u;
}

/**
 * Binds the source of one key to a menu target. The keys of the pads are kept apart, since each counts for the seat of its pad.
 * @param maps The maps to bind on.
 * @param ids The ids of the maps.
 * @param source The key source.
 * @param target The IN_MenuTarget value.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a pad key that is none, or another negative status.
 */
static int bind_menu(const IN_Maps *maps, const IN_MapIds *ids, MoTechInputSource source, int target)
{
    if (source.device == MOTECH_DEVICE_GAMEPAD) {
        if (source.code >= IN_PAD_BUTTONS + IN_PAD_HALF_AXES)
            return MOTECH_ERR_INVALID;
        menu_pad_keys[target] |= 1u << source.code;
        return MOTECH_OK;
    }
    const int status = motech_input_bind_action(maps->shared, ids->menu[target], source);
    return status < 0 && status != MOTECH_ERR_EXISTS ? status : MOTECH_OK;
}

/** The axis a key moves for a statement, and its direction. */
typedef struct KeyAxis {
    int axis;
    float scale;
} KeyAxis;

/**
 * Gives the axis of a stick or look statement.
 * @param target The IN_Target value.
 * @param pad True for a gamepad key.
 * @return The axis and the direction.
 */
static KeyAxis key_axis(int target, bool pad)
{
    /* A key has no travel, so it moves on axes of its own that no dead zone or sensitivity of a pad shapes. */
    const int across = pad ? IN_AXIS_MOVE_X : IN_AXIS_KEY_X;
    const int along = pad ? IN_AXIS_MOVE_Y : IN_AXIS_KEY_Y;
    switch (target) {
    case IN_ACT_STICK_UP: return (KeyAxis){along, 1.0f};
    case IN_ACT_STICK_DOWN: return (KeyAxis){along, -1.0f};
    case IN_ACT_STICK_LEFT: return (KeyAxis){across, -1.0f};
    case IN_ACT_STICK_RIGHT: return (KeyAxis){across, 1.0f};
    case IN_ACT_LOOK_UP: return (KeyAxis){IN_AXIS_LOOK_Y, 1.0f};
    case IN_ACT_LOOK_DOWN: return (KeyAxis){IN_AXIS_LOOK_Y, -1.0f};
    case IN_ACT_LOOK_LEFT: return (KeyAxis){IN_AXIS_LOOK_X, -1.0f};
    case IN_ACT_LOOK_RIGHT: return (KeyAxis){IN_AXIS_LOOK_X, 1.0f};
    default: return (KeyAxis){IN_AXIS_WALK, 1.0f};
    }
}

/**
 * Binds the source of one key to one parsed statement on the map of its player or on the shared one.
 * @param maps The maps to bind on.
 * @param ids The ids of the maps.
 * @param source The key source, with the pad code still the plain pad key number for a gamepad key.
 * @param player Zero based player, IN_PLAYER_ANY or IN_PLAYER_MENU.
 * @param target The IN_Target or IN_MenuTarget value.
 * @return MOTECH_OK, MOTECH_ERR_EXISTS counts as success, or another negative status.
 */
static int bind_statement(const IN_Maps *maps, const IN_MapIds *ids, MoTechInputSource source, int player, int target)
{
    const bool pad = source.device == MOTECH_DEVICE_GAMEPAD;
    if (player == IN_PLAYER_MENU)
        return bind_menu(maps, ids, source, target);
    if (player == IN_PLAYER_ANY && !pad)
        return MOTECH_ERR_INVALID;
    for (int owner = 0; owner < IN_PLAYERS; ++owner) {
        if (player != IN_PLAYER_ANY && player != owner)
            continue;
        MoTechInputSource each = source;
        if (pad)
            each.code = IN_CODE_PAD(owner, source.code);
        int status;
        if (target < IN_ACT_BUTTON_COUNT) {
            status = motech_input_bind_action(maps->seat[owner], ids->action[target], each);
        } else {
            const KeyAxis bound = key_axis(target, pad);
            status = motech_input_bind_axis(maps->seat[owner], ids->axis[bound.axis], each, bound.scale, 0.0f);
        }
        if (status < 0 && status != MOTECH_ERR_EXISTS)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Binds the sources the plugin itself owns: analog sticks, mouse motion and scripted presses.
 * @param maps The maps to bind on.
 * @param ids The ids of the maps.
 * @return MOTECH_OK or the first negative status.
 */
static int bind_internal(const IN_Maps *maps, const IN_MapIds *ids)
{
    static const struct {
        int axis;
        int sdl_axis;
        float scale;
    } sticks[] = {{IN_AXIS_MOVE_X, 0, 1.0f}, {IN_AXIS_MOVE_Y, 1, -1.0f}, {IN_AXIS_LOOK_X, 2, 1.0f}, {IN_AXIS_LOOK_Y, 3, -1.0f}};
    static const struct {
        int target;
        int axis;
        float scale;
    } scripted[] = {{IN_ACT_STICK_RIGHT, IN_AXIS_MOVE_X, 1.0f}, {IN_ACT_STICK_UP, IN_AXIS_MOVE_Y, 1.0f}};
    for (int player = 0; player < IN_PLAYERS; ++player) {
        MoTechInputMap *map = maps->seat[player];
        for (size_t i = 0; i < sizeof sticks / sizeof sticks[0]; ++i) {
            const MoTechInputSource source = {MOTECH_DEVICE_GAMEPAD, MOTECH_INPUT_AXIS, IN_CODE_PAD(player, IN_PAD_ANALOG_BASE + sticks[i].sdl_axis)};
            const int status = motech_input_bind_axis(map, ids->axis[sticks[i].axis], source, sticks[i].scale, 0.0f);
            if (status < 0)
                return status;
        }
        for (int target = 0; target < IN_ACT_BUTTON_COUNT; ++target) {
            const MoTechInputSource source = {MOTECH_DEVICE_GAMEPAD, MOTECH_INPUT_BUTTON, IN_CODE_PAD(player, IN_PAD_SCRIPT_BASE + target)};
            const int status = motech_input_bind_action(map, ids->action[target], source);
            if (status < 0)
                return status;
        }
        for (size_t i = 0; i < sizeof scripted / sizeof scripted[0]; ++i) {
            const MoTechInputSource source = {MOTECH_DEVICE_GAMEPAD, MOTECH_INPUT_AXIS, IN_CODE_PAD(player, IN_PAD_SCRIPT_BASE + scripted[i].target)};
            const int status = motech_input_bind_axis(map, ids->axis[scripted[i].axis], source, scripted[i].scale, 0.0f);
            if (status < 0)
                return status;
        }
    }
    const MoTechInputSource motion_x = {MOTECH_DEVICE_MOUSE, MOTECH_INPUT_MOTION, MOTECH_MOTION_X};
    const MoTechInputSource motion_y = {MOTECH_DEVICE_MOUSE, MOTECH_INPUT_MOTION, MOTECH_MOTION_Y};
    int status = motech_input_bind_axis(maps->shared, ids->mouse_x, motion_x, 1.0f, 0.0f);
    if (status < 0)
        return status;
    return motech_input_bind_axis(maps->shared, ids->mouse_y, motion_y, 1.0f, 0.0f);
}

/**
 * Clears every action and axis of the maps.
 * @param maps The maps to clear.
 * @param ids The ids of the maps.
 */
static void clear_all(const IN_Maps *maps, const IN_MapIds *ids)
{
    for (int player = 0; player < IN_PLAYERS; ++player) {
        for (int target = 0; target < IN_ACT_BUTTON_COUNT; ++target)
            motech_input_clear_action(maps->seat[player], ids->action[target]);
        for (int axis = 0; axis < IN_AXIS_KIND_COUNT; ++axis)
            motech_input_clear_axis(maps->seat[player], ids->axis[axis]);
    }
    for (int menu = 0; menu < IN_MENU_COUNT; ++menu) {
        motech_input_clear_action(maps->shared, ids->menu[menu]);
        menu_pad_keys[menu] = 0;
    }
    motech_input_clear_axis(maps->shared, ids->mouse_x);
    motech_input_clear_axis(maps->shared, ids->mouse_y);
}

/**
 * Splits a bind command at semicolons and calls fn for every statement.
 * @param command The command text of one key.
 * @param fn Callback taking the trimmed statement.
 * @param user Opaque pointer passed to fn.
 * @return The first nonzero value fn returned, else 0, or MOTECH_ERR_FULL for a command too long to split whole.
 */
static int each_statement(const char *command, int (*fn)(void *user, const char *statement), void *user)
{
    char text[256];
    const int copied = snprintf(text, sizeof text, "%s", command);
    if (copied < 0 || (size_t)copied >= sizeof text)
        return MOTECH_ERR_FULL;
    char *cursor = text;
    while (cursor) {
        char *end = strchr(cursor, ';');
        if (end)
            *end = '\0';
        while (*cursor == ' ' || *cursor == '\t')
            ++cursor;
        size_t length = strlen(cursor);
        while (length && strchr(" \t", cursor[length - 1]))
            cursor[--length] = '\0';
        if (length) {
            const int result = fn(user, cursor);
            if (result)
                return result;
        }
        cursor = end ? end + 1 : nullptr;
    }
    return 0;
}

typedef struct ApplyState {
    const IN_Maps *maps;
    const IN_MapIds *ids;
    MoTechInputSource source;
    const char *key;
} ApplyState;

/**
 * Binds one statement of one key on the map.
 * @param user The ApplyState.
 * @param statement One trimmed statement.
 * @return 0 to go on, or a negative status to stop.
 */
static int apply_statement(void *user, const char *statement)
{
    ApplyState *state = user;
    int player = 0;
    int target = 0;
    if (!IN_CommandParse(statement, &player, &target))
        return 0;
    const int status = bind_statement(state->maps, state->ids, state->source, player, target);
    if (status < 0)
        IN_Log(MOTECH_LOG_ERROR, "bind %s %s refused: %s", state->key, statement, motech_status_name(status));
    return status;
}

/**
 * Rebuilds every binding of the maps from the binds of the config.
 * @param config The config that holds the binds.
 * @param maps The maps to rebuild.
 * @param ids The ids of the maps.
 * @return MOTECH_OK, or the first negative status of a bind a map refused.
 */
int IN_KeymapApply(const MoTechConfig *config, const IN_Maps *maps, const IN_MapIds *ids)
{
    if (!ready)
        return MOTECH_ERR_CONTRACT;
    clear_all(maps, ids);
    int status = bind_internal(maps, ids);
    if (status < 0)
        return status;
    for (size_t i = 0; i < NAME_COUNT; ++i) {
        const char *command = motech_config_binding(config, names[i]);
        if (!command)
            continue;
        ApplyState state = {.maps = maps, .ids = ids, .key = names[i]};
        if (motech_config_key_parse(names[i], &state.source) != MOTECH_OK)
            return MOTECH_ERR_CONTRACT;
        status = each_statement(command, apply_statement, &state);
        if (status < 0)
            return status;
    }
    return MOTECH_OK;
}

/**
 * Computes a signature of the binds of the config.
 * @param config The config that holds the binds.
 * @return A hash that changes whenever a key name changes its command.
 */
uint64_t IN_KeymapSignature(const MoTechConfig *config)
{
    uint64_t hash = COM_FNV64_OFFSET;
    for (size_t i = 0; i < NAME_COUNT; ++i) {
        const char *command = motech_config_binding(config, names[i]);
        if (!command)
            continue;
        hash = Com_Fnv64(Com_Fnv64Bytes(hash, names[i], strlen(names[i])), '=');
        hash = Com_Fnv64Bytes(hash, command, strlen(command));
    }
    return hash;
}

static const struct {
    const char *key;
    const char *command;
} factory[] = {
    {"w", "+p1_stick_up; +menu_up"}, {"s", "+p1_stick_down; +menu_down"}, {"a", "+p1_stick_left; +menu_left"},
    {"d", "+p1_stick_right; +menu_right"}, {"space", "+p1_r"}, {"tab", "+p1_a; +menu_options"}, {"q", "+p1_dright; +menu_prev_page"},
    {"e", "+p1_ddown; +menu_next_page"}, {"f", "+p1_dleft"}, {"lshift", "+p1_walk"}, {"lctrl", "+p1_z"}, {"escape", "+p1_start; +menu_back"},
    {"enter", "+menu_confirm"}, {"backspace", "+menu_back"}, {"up", "+menu_up"}, {"down", "+menu_down"},
    {"left", "+menu_left"}, {"right", "+menu_right"}, {"mouse1", "+p1_z; +menu_confirm"},
    {"mouse2", "+p1_b; +menu_back"}, {"pad0", "+r; +menu_confirm"}, {"pad1", "+dright; +menu_back"},
    {"pad2", "+dleft"}, {"pad3", "+dup; +menu_options"}, {"pad5", "+start"}, {"pad8", "+r; +menu_prev_page"}, {"pad9", "+z; +menu_next_page"},
    {"pad10", "+dup; +menu_up"}, {"pad11", "+ddown; +menu_down"}, {"pad12", "+dleft; +menu_left"},
    {"pad13", "+dright; +menu_right"}, {"pad16", "+menu_left"}, {"pad17", "+menu_right"},
    {"pad18", "+menu_up"}, {"pad19", "+menu_down"}, {"pad24", "+a"}, {"pad25", "+b"}};

/**
 * Binds the factory keys on the config. Run before config.cfg so a saved bind wins.
 * @param config The config to bind on.
 * @return MOTECH_OK, or the first negative status motech_config_bind returned.
 */
int IN_KeymapFactory(MoTechConfig *config)
{
    for (size_t i = 0; i < sizeof factory / sizeof factory[0]; ++i) {
        const int status = motech_config_bind(config, factory[i].key, factory[i].command);
        if (status < 0) {
            IN_Log(MOTECH_LOG_ERROR, "factory bind %s refused: %s", factory[i].key, motech_status_name(status));
            return status;
        }
    }
    return MOTECH_OK;
}

/**
 * Finds a menu target in a statement.
 * @param user The IN_MenuTarget value, or IN_MENU_COUNT for any of them.
 * @param statement One trimmed statement.
 * @return 1 for a statement with that target, else 0.
 */
static int names_menu(void *user, const char *statement)
{
    const int *wanted = user;
    int player = 0;
    int target = 0;
    const bool menu = IN_CommandParse(statement, &player, &target) && player == IN_PLAYER_MENU;
    const bool named = *wanted == IN_MENU_COUNT || *wanted == target;
    return menu && named ? 1 : 0;
}

/**
 * Tells whether a key is bound to a menu target.
 * @param config The config that holds the binds.
 * @param key A MoTech key name.
 * @param target An IN_MenuTarget value, or IN_MENU_COUNT for any of them.
 * @return True when it is.
 */
static bool key_has_menu(const MoTechConfig *config, const char *key, int target)
{
    const char *command = motech_config_binding(config, key);
    return command && each_statement(command, names_menu, &target) == 1;
}

int IN_KeymapAddPages(MoTechConfig *config)
{
    static const struct {
        const char *key;
        int target;
    } pages[] = {{"q", IN_MENU_PREV_PAGE}, {"pad8", IN_MENU_PREV_PAGE}, {"e", IN_MENU_NEXT_PAGE}, {"pad9", IN_MENU_NEXT_PAGE}};
    for (size_t i = 0; i < NAME_COUNT; ++i)
        if (key_has_menu(config, names[i], IN_MENU_PREV_PAGE) || key_has_menu(config, names[i], IN_MENU_NEXT_PAGE))
            return MOTECH_OK;
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; ++i) {
        if (key_has_menu(config, pages[i].key, IN_MENU_COUNT))
            continue;
        const int status = IN_KeymapAssignMenu(config, pages[i].key, pages[i].target);
        if (status != MOTECH_OK)
            return status;
    }
    return MOTECH_OK;
}

typedef struct Rebuild {
    char text[256];
    size_t length;
    bool menu_class;
} Rebuild;

/**
 * Appends one statement to the rebuilt command.
 * @param rebuild The command being rebuilt.
 * @param statement One trimmed statement.
 * @return 0, or MOTECH_ERR_FULL when the rebuilt command does not fit.
 */
static int append_statement(Rebuild *rebuild, const char *statement)
{
    const int written = snprintf(rebuild->text + rebuild->length, sizeof rebuild->text - rebuild->length, "%s%s",
                                 rebuild->length ? "; " : "", statement);
    if (written < 0 || rebuild->length + (size_t)written >= sizeof rebuild->text)
        return MOTECH_ERR_FULL;
    rebuild->length += (size_t)written;
    return 0;
}

/**
 * Appends one statement to the rebuilt command unless it is of the class being replaced: the menu target, or everything the
 * key does in the game, which is its game target and its console commands.
 * @param user The Rebuild.
 * @param statement One trimmed statement.
 * @return 0, or MOTECH_ERR_FULL when the rebuilt command does not fit.
 */
static int keep_statement(void *user, const char *statement)
{
    Rebuild *rebuild = user;
    int player = 0;
    int target = 0;
    const bool menu = IN_CommandParse(statement, &player, &target) && player == IN_PLAYER_MENU;
    return menu == rebuild->menu_class ? 0 : append_statement(rebuild, statement);
}

/**
 * Replaces the statement of one class on a key and keeps the others.
 * @param config The config that holds the binds.
 * @param key A MoTech key name.
 * @param statement The new statement.
 * @param menu_class True when the statement is a menu target.
 * @return MOTECH_OK, MOTECH_ERR_FULL when the command does not fit, or a negative status from the config.
 */
static int replace_statement(MoTechConfig *config, const char *key, const char *statement, bool menu_class)
{
    Rebuild rebuild = {.menu_class = menu_class};
    const char *current = motech_config_binding(config, key);
    int status = current ? each_statement(current, keep_statement, &rebuild) : 0;
    if (status == 0)
        status = append_statement(&rebuild, statement);
    return status < 0 ? status : motech_config_bind(config, key, rebuild.text);
}

/**
 * Binds one key to one game target. Everything the key does in the game becomes this target, its menu statement stays.
 * @param config The config that holds the binds.
 * @param key A MoTech key name.
 * @param player Zero based player, IN_PLAYER_ANY for the pad of every player.
 * @param target An IN_Target value.
 * @return MOTECH_OK, or a negative status.
 */
int IN_KeymapAssign(MoTechConfig *config, const char *key, int player, int target)
{
    MoTechInputSource source;
    const int parsed = motech_config_key_parse(key, &source);
    if (parsed != MOTECH_OK)
        return parsed;
    char command[40];
    const bool global_pad = source.device == MOTECH_DEVICE_GAMEPAD && player == IN_PLAYER_ANY;
    const bool valid = global_pad ? IN_PadTargetCommand(target, command, sizeof command)
                                  : IN_TargetCommand(player, target, command, sizeof command);
    if (!valid)
        return MOTECH_ERR_INVALID;
    return replace_statement(config, key, command, false);
}

/**
 * Binds one key to one menu target. The menu statement of the key becomes this one, its game statement stays.
 * @param config The config that holds the binds.
 * @param key A MoTech key name.
 * @param target An IN_MenuTarget value.
 * @return MOTECH_OK, or a negative status.
 */
int IN_KeymapAssignMenu(MoTechConfig *config, const char *key, int target)
{
    MoTechInputSource source;
    const int parsed = motech_config_key_parse(key, &source);
    if (parsed != MOTECH_OK)
        return parsed;
    char command[40];
    if (!IN_MenuCommand(target, command, sizeof command))
        return MOTECH_ERR_INVALID;
    return replace_statement(config, key, command, true);
}

/** Tells whether a text of this length is written as one command, with no press sign, separator or comment. */
static bool one_command(const char *command, size_t length)
{
    const bool spaced = isspace((unsigned char)command[0]) || isspace((unsigned char)command[length - 1]);
    if (spaced || command[0] == '+' || command[0] == '-')
        return false;
    return !strpbrk(command, ";\"\r\n") && !strstr(command, "//");
}

/**
 * Checks that a text is one console command a key can run.
 * @param console The console that runs the command.
 * @param cvars The cvars the command may name.
 * @param command The command text, with no space around it.
 * @return MOTECH_OK, MOTECH_ERR_INVALID for a text that is no single command, or MOTECH_ERR_NOT_FOUND for a command or a
 * cvar nobody registered.
 */
int IN_KeymapCommandCheck(const MoTechConsole *console, const MoTechCvarRegistry *cvars, const char *command)
{
    if (!console || !cvars || !command)
        return MOTECH_ERR_INVALID;
    const size_t length = strlen(command);
    if (!length || length >= IN_KEYMAP_COMMAND_MAX)
        return MOTECH_ERR_INVALID;
    if (!one_command(command, length))
        return MOTECH_ERR_INVALID;
    char name[IN_KEYMAP_COMMAND_MAX];
    char argument[IN_KEYMAP_COMMAND_MAX];
    char rest[2];
    const int words = sscanf(command, "%200s %200s %1s", name, argument, rest);
    if (words < 1)
        return MOTECH_ERR_INVALID;
    if (!strcmp(name, "toggle")) {
        if (words != 2)
            return MOTECH_ERR_INVALID;
        return motech_cvar_find(cvars, argument) ? MOTECH_OK : MOTECH_ERR_NOT_FOUND;
    }
    if (motech_console_has_command(console, name))
        return MOTECH_OK;
    if (!motech_cvar_find(cvars, name))
        return MOTECH_ERR_NOT_FOUND;
    return words == 2 ? MOTECH_OK : MOTECH_ERR_INVALID;
}

/**
 * Binds one key to one console command. Everything the key does in the game becomes this command, its menu statement
 * stays.
 * @param config The config that holds the binds.
 * @param key A MoTech key name.
 * @param command The command text.
 * @return MOTECH_OK, or a negative status.
 */
int IN_KeymapAssignCommand(MoTechConfig *config, const char *key, const char *command)
{
    int player = 0;
    int target = 0;
    if (!command || !command[0])
        return MOTECH_ERR_INVALID;
    if (strchr(command, ';') || IN_CommandParse(command, &player, &target))
        return MOTECH_ERR_INVALID;
    return replace_statement(config, key, command, false);
}

/**
 * Counts a statement, and stops at the first one that names a target.
 * @param user The count, an int.
 * @param statement One trimmed statement.
 * @return 1 for a target, else 0.
 */
static int count_command(void *user, const char *statement)
{
    int player = 0;
    int target = 0;
    ++*(int *)user;
    return IN_CommandParse(statement, &player, &target) ? 1 : 0;
}

/**
 * Tells whether a key runs console commands and does nothing else, in the game or in a menu.
 * @param config The config that holds the binds.
 * @param source The key as the config names it. A pad button carries no player.
 * @return True for a key with a command and no target.
 */
bool IN_KeymapCommandOnly(const MoTechConfig *config, MoTechInputSource source)
{
    for (size_t i = 0; i < IN_KeymapNameCount(); ++i) {
        MoTechInputSource named;
        if (motech_config_key_parse(names[i], &named) != MOTECH_OK || named.device != source.device || named.code != source.code)
            continue;
        const char *command = motech_config_binding(config, names[i]);
        int commands = 0;
        return command && each_statement(command, count_command, &commands) == 0 && commands > 0;
    }
    return false;
}

/** What find_statement looks for: a console command, or a target of a player. */
typedef struct FindState {
    const char *command; /* the command text, or nullptr to look for the target */
    int player;
    int target;
    bool pad;
    bool found;
} FindState;

/**
 * Tests one statement against the wanted command or target.
 * @param user The FindState.
 * @param statement One trimmed statement.
 * @return 1 when the statement is the wanted one, else 0.
 */
static int find_statement(void *user, const char *statement)
{
    FindState *state = user;
    if (state->command) {
        state->found = !strcmp(statement, state->command);
        return state->found ? 1 : 0;
    }
    int player = 0;
    int target = 0;
    if (!IN_CommandParse(statement, &player, &target) || target != state->target)
        return 0;
    const bool any_pad = state->pad && player == IN_PLAYER_ANY;
    if (any_pad || player == state->player)
        state->found = true;
    return state->found ? 1 : 0;
}

typedef struct ReleaseState {
    FindState find;
    Rebuild rebuild;
    bool dropped;
} ReleaseState;

/**
 * Appends one statement to the rebuilt command unless it is the one being released.
 * @param user The ReleaseState.
 * @param statement One trimmed statement.
 * @return 0, or MOTECH_ERR_FULL when the rebuilt command does not fit.
 */
static int release_statement(void *user, const char *statement)
{
    ReleaseState *state = user;
    state->find.found = false;
    if (find_statement(&state->find, statement)) {
        state->dropped = true;
        return 0;
    }
    return append_statement(&state->rebuild, statement);
}

/**
 * Drops the wanted statement from one key and keeps the others. A key left with no statement is unbound.
 * @param config The config that holds the binds.
 * @param key A MoTech key name.
 * @param wanted What to drop.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND when the key does not hold it, or a negative status from the config.
 */
static int release(MoTechConfig *config, const char *key, FindState wanted)
{
    const char *command = motech_config_binding(config, key);
    if (!command)
        return MOTECH_ERR_NOT_FOUND;
    ReleaseState state = {.find = wanted};
    state.find.pad = wanted.player != IN_PLAYER_MENU && !strncmp(key, "pad", 3); /* a pad key also holds the bind of every player */
    const int status = each_statement(command, release_statement, &state);
    if (status < 0)
        return status;
    if (!state.dropped)
        return MOTECH_ERR_NOT_FOUND;
    return state.rebuild.length ? motech_config_bind(config, key, state.rebuild.text) : motech_config_unbind(config, key);
}

/**
 * Drops one target from one key and keeps the other statements of the key. A key left with no statement is unbound.
 * @param config The config that holds the binds.
 * @param key A MoTech key name.
 * @param player Zero based player, or IN_PLAYER_MENU for a menu target. A pad key also drops the statement for the pad of
 * every player.
 * @param target An IN_Target value, or an IN_MenuTarget value for IN_PLAYER_MENU.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND when the key does not name the target, or a negative status from the config.
 */
int IN_KeymapRelease(MoTechConfig *config, const char *key, int player, int target)
{
    return release(config, key, (FindState){.player = player, .target = target});
}

/**
 * Drops one console command from one key and keeps the other statements of the key.
 * @param config The config that holds the binds.
 * @param key A MoTech key name.
 * @param command The command text.
 * @return MOTECH_OK, MOTECH_ERR_NOT_FOUND when the key does not run the command, or a negative status from the config.
 */
int IN_KeymapReleaseCommand(MoTechConfig *config, const char *key, const char *command)
{
    return command ? release(config, key, (FindState){.command = command}) : MOTECH_ERR_INVALID;
}

/**
 * Finds the keys that hold the wanted statement.
 * @param config The config that holds the binds.
 * @param wanted What to look for. A pad key also counts for the pad of every player.
 * @param out Receives up to capacity key names.
 * @param capacity Size of out.
 * @return The number of keys written.
 */
static size_t keys_for(const MoTechConfig *config, FindState wanted, const char *out[], size_t capacity)
{
    size_t count = 0;
    for (size_t i = 0; i < NAME_COUNT && count < capacity; ++i) {
        const char *command = motech_config_binding(config, names[i]);
        if (!command)
            continue;
        FindState state = wanted;
        state.pad = !strncmp(names[i], "pad", 3);
        each_statement(command, find_statement, &state);
        if (state.found)
            out[count++] = names[i];
    }
    return count;
}

/**
 * Finds the keys bound to a target of a player.
 * @param config The config that holds the binds.
 * @param player Zero based player.
 * @param target An IN_Target value.
 * @param out Receives up to capacity key names.
 * @param capacity Size of out.
 * @return The number of keys written.
 */
size_t IN_KeymapKeysFor(const MoTechConfig *config, int player, int target, const char *out[], size_t capacity)
{
    return keys_for(config, (FindState){.player = player, .target = target}, out, capacity);
}

/**
 * Finds the keys that run a console command.
 * @param config The config that holds the binds.
 * @param command The command text.
 * @param out Receives up to capacity key names.
 * @param capacity Size of out.
 * @return The number of keys written, 0 for no command.
 */
size_t IN_KeymapCommandKeysFor(const MoTechConfig *config, const char *command, const char *out[], size_t capacity)
{
    return command ? keys_for(config, (FindState){.command = command}, out, capacity) : 0;
}

/**
 * Finds the keys bound to a menu target.
 * @param config The config that holds the binds.
 * @param target An IN_MenuTarget value.
 * @param out Receives up to capacity key names.
 * @param capacity Size of out.
 * @return The number of keys written.
 */
size_t IN_KeymapMenuKeysFor(const MoTechConfig *config, int target, const char *out[], size_t capacity)
{
    return IN_KeymapKeysFor(config, IN_PLAYER_MENU, target, out, capacity);
}
