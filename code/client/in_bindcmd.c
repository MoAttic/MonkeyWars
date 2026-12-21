/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "in_bindcmd.h"
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static const char *const device_names[NATIVE_DEV_COUNT] = {"keyboard", "gamepad", "mouse"};
static const char *device_name(int device) {
    return device >= 0 && device < NATIVE_DEV_COUNT ? device_names[device] : "?";
}
static const char *action_name(int action) { return native_action_name(action); }

/* A whole number from 1 to 255 in digits alone. */
static bool mouse_number(const char *text, int *out) {
    char *end;
    const long value = strtol(text, &end, 10);
    if (end == text || *end || value < 1 || value > 255)
        return false;
    *out = (int)value;
    return true;
}

bool In_BindParseControl(int device, const char *text, Com_BindControl *out) {
    *out = (Com_BindControl){0};
    if (!text || !*text)
        return false;
    if (device == NATIVE_DEV_KEYBOARD) {
        const SDL_Scancode code = SDL_GetScancodeFromName(text);
        if (code == SDL_SCANCODE_UNKNOWN)
            return false;
        *out = (Com_BindControl){NATIVE_BIND_KEY, 0, (int)code};
        return true;
    }
    if (device == NATIVE_DEV_GAMEPAD) {
        const size_t length = strlen(text);
        if (length > 1 && (text[length - 1] == '+' || text[length - 1] == '-')) {
            char axis[32];
            if (length >= sizeof axis)
                return false;
            memcpy(axis, text, length - 1);
            axis[length - 1] = '\0';
            const SDL_GamepadAxis found = SDL_GetGamepadAxisFromString(axis);
            if (found == SDL_GAMEPAD_AXIS_INVALID)
                return false;
            *out = (Com_BindControl){NATIVE_BIND_PAD_AXIS, text[length - 1] == '+' ? 1 : -1, (int)found};
            return true;
        }
        const SDL_GamepadButton button = SDL_GetGamepadButtonFromString(text);
        if (button == SDL_GAMEPAD_BUTTON_INVALID)
            return false;
        *out = (Com_BindControl){NATIVE_BIND_PAD_BUTTON, 0, (int)button};
        return true;
    }
    if (device == NATIVE_DEV_MOUSE) {
        int number;
        if (!strcasecmp(text, "wheelup") || !strcasecmp(text, "wheeldown")) {
            *out = (Com_BindControl){NATIVE_BIND_MOUSE_BUTTON, 0,
                                     !strcasecmp(text, "wheelup") ? NATIVE_MOUSE_WHEEL_UP : NATIVE_MOUSE_WHEEL_DOWN};
            return true;
        }
        if (!strncasecmp(text, "look", 4) && (text[4] == 'x' || text[4] == 'y') && (text[5] == '+' || text[5] == '-') &&
            !text[6]) {
            *out = (Com_BindControl){NATIVE_BIND_MOUSE_LOOK, text[5] == '+' ? 1 : -1, text[4] == 'y'};
            return true;
        }
        if (!strncasecmp(text, "mouse", 5) && mouse_number(text + 5, &number)) {
            *out = (Com_BindControl){NATIVE_BIND_MOUSE_BUTTON, 0, number};
            return true;
        }
    }
    return false;
}

void In_BindFormatControl(int device, const Com_BindControl *control, char *out, size_t capacity) {
    const char *name = NULL;
    if (!capacity)
        return;
    out[0] = '\0';
    switch (control->kind) {
    case NATIVE_BIND_KEY:
        name = SDL_GetScancodeName((SDL_Scancode)control->code);
        snprintf(out, capacity, "%s", name ? name : "?");
        break;
    case NATIVE_BIND_PAD_BUTTON:
        name = SDL_GetGamepadStringForButton((SDL_GamepadButton)control->code);
        snprintf(out, capacity, "%s", name ? name : "?");
        break;
    case NATIVE_BIND_PAD_AXIS:
        name = SDL_GetGamepadStringForAxis((SDL_GamepadAxis)control->code);
        snprintf(out, capacity, "%s%c", name ? name : "?", control->dir > 0 ? '+' : '-');
        break;
    case NATIVE_BIND_MOUSE_BUTTON:
        if (control->code == NATIVE_MOUSE_WHEEL_UP)
            snprintf(out, capacity, "wheelup");
        else if (control->code == NATIVE_MOUSE_WHEEL_DOWN)
            snprintf(out, capacity, "wheeldown");
        else
            snprintf(out, capacity, "mouse%d", control->code);
        break;
    case NATIVE_BIND_MOUSE_LOOK:
        snprintf(out, capacity, "look%c%c", control->code ? 'y' : 'x', control->dir > 0 ? '+' : '-');
        break;
    default:
        break;
    }
    (void)device;
}

static bool get(void *context, int player, int device, int slot, int action, Com_BindControl *out) {
    const In_BindCommands *commands = context;
    if (player < 0 || player >= NATIVE_PLAYERS || action < 0 || action >= NATIVE_ACT_COUNT || slot < 0 ||
        slot >= NATIVE_SLOTS_PER_DEVICE || device < 0 || device >= NATIVE_DEV_COUNT)
        return false;
    const NativeBind bind = commands->bindings->live->player[player].slot[action][device * NATIVE_SLOTS_PER_DEVICE + slot];
    *out = (Com_BindControl){bind.kind, bind.dir, bind.code};
    return true;
}

/* Edits a copy of the live bindings and asks the controls host to take it, which writes the config. */
static bool request(In_BindCommands *commands, const NativeBinds *candidate, char *err, size_t err_size) {
    char reason[COM_COMMAND_TEXT - 32];
    if (!In_BindingsRequest(commands->bindings, candidate, reason, sizeof reason)) {
        snprintf(err, err_size, "%s", reason[0] ? reason : "the controls host refused it");
        return false;
    }
    return true;
}

static bool set(void *context, int player, int device, int slot, int action, const Com_BindControl *control, char *err,
                size_t err_size) {
    In_BindCommands *commands = context;
    NativeBinds candidate = *commands->bindings->live;
    const NativeBind bind = {(unsigned char)control->kind, (signed char)control->dir, (short)control->code};
    const int index = device * NATIVE_SLOTS_PER_DEVICE + slot;
    int other_player, other_action;
    if (!native_binds_set(&candidate, player, action, index, bind)) {
        snprintf(err, err_size, "that control does not fit a %s slot", device_name(device));
        return false;
    }
    if (bind.kind && native_binds_conflict(&candidate, player, action, index, &other_player, &other_action)) {
        snprintf(err, err_size, "player %d %s already holds it, unbind that first", other_player + 1,
                 native_action_name(other_action));
        return false;
    }
    candidate.device_override[player] |= 1u << device;
    return request(commands, &candidate, err, err_size);
}

static bool clear_device(void *context, int player, int device, char *err, size_t err_size) {
    In_BindCommands *commands = context;
    NativeBinds candidate = *commands->bindings->live;
    for (int action = 0; action < NATIVE_ACT_COUNT; ++action)
        for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot)
            (void)native_binds_set(&candidate, player, action, device * NATIVE_SLOTS_PER_DEVICE + slot, (NativeBind){0});
    candidate.device_override[player] |= 1u << device;
    return request(commands, &candidate, err, err_size);
}

bool In_BindCommandsInit(In_BindCommands *commands, Com_Context *common, In_Bindings *bindings) {
    if (!commands || !bindings)
        return false;
    commands->bindings = bindings;
    const Com_BindOps ops = {.players = NATIVE_PLAYERS,
                             .devices = NATIVE_DEV_COUNT,
                             .slots = NATIVE_SLOTS_PER_DEVICE,
                             .actions = NATIVE_ACT_COUNT,
                             .device_name = device_name,
                             .action_name = action_name,
                             .parse = In_BindParseControl,
                             .format = In_BindFormatControl,
                             .get = get,
                             .set = set,
                             .clear_device = clear_device};
    return Com_BindConsoleInit(&commands->console, common, &ops, commands);
}

void In_BindCommandsShutdown(In_BindCommands *commands) {
    if (commands)
        Com_BindConsoleShutdown(&commands->console);
}
