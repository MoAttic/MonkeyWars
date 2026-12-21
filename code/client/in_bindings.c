/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "in_bindings.h"
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_keyboard.h>
#include <stdio.h>
#include <string.h>

/* The legacy format holds 18 actions in hex. A v- or w-prefixed field uses two
 * base-64 digits per slot. w marks an explicit override of scheme defaults. */
enum {
    LEGACY_ACTIONS = NATIVE_ACT_LOOK_UP,
    LEGACY_TEXT = LEGACY_ACTIONS * NATIVE_SLOTS_PER_DEVICE * 3,
    BIND_TEXT = 1 + NATIVE_ACT_COUNT * NATIVE_SLOTS_PER_DEVICE * 2,
    PAD_AXIS_BASE = 0x100,
    MOUSE_LOOK_BASE = 0x200
};
_Static_assert((int)BIND_TEXT < (int)COM_VALUE, "binding field fits the archive");
static const char hex[] = "0123456789abcdef";
static const char base64[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-_";
static const char *const devices[] = {"keyboard", "gamepad", "mouse"};
static const int device_ids[] = {NATIVE_DEV_KEYBOARD, NATIVE_DEV_GAMEPAD, NATIVE_DEV_MOUSE};
/* The version of the controls store (NATIVE_BINDS_VERSION). 0 is a store written before it existed, which marked no device as
 * edited unless it had the w prefix. */
static const char version_cvar[] = "in_controlsVersion";

static bool number(const char *text, unsigned maximum, int *value);

static void field_name(int player, int device, char name[COM_NAME]) {
    snprintf(name, COM_NAME, "in_bind%d_%s", player + 1, devices[device]);
}
static bool supported(int device, NativeBind bind) {
    if (bind.kind == NATIVE_BIND_NONE)
        return bind.code == 0 && bind.dir == 0;
    if (device == NATIVE_DEV_KEYBOARD)
        return bind.kind == NATIVE_BIND_KEY && bind.dir == 0 && bind.code > 0 &&
               bind.code < SDL_SCANCODE_COUNT && bind.code != SDL_SCANCODE_F10 &&
               *SDL_GetScancodeName((SDL_Scancode)bind.code);
    if (device == NATIVE_DEV_MOUSE)
        return native_mouse_bind_supported(&bind);
    if (device != NATIVE_DEV_GAMEPAD)
        return false;
    if (bind.kind == NATIVE_BIND_PAD_BUTTON)
        return bind.dir == 0 && bind.code >= 0 && bind.code < SDL_GAMEPAD_BUTTON_COUNT;
    return bind.kind == NATIVE_BIND_PAD_AXIS && bind.code >= 0 &&
           bind.code < SDL_GAMEPAD_AXIS_COUNT && (bind.dir == -1 || bind.dir == 1);
}
static unsigned encode(NativeBind bind) {
    if (bind.kind == NATIVE_BIND_NONE)
        return 0;
    if (bind.kind == NATIVE_BIND_PAD_AXIS)
        return PAD_AXIS_BASE + (unsigned)bind.code * 2u + (bind.dir > 0);
    if (bind.kind == NATIVE_BIND_MOUSE_LOOK)
        return MOUSE_LOOK_BASE + (unsigned)bind.code * 2u + (bind.dir > 0);
    return (unsigned)bind.code + 1u;
}
static NativeBind decode(int device, unsigned value) {
    if (!value)
        return (NativeBind){0};
    if (device == NATIVE_DEV_GAMEPAD && value >= PAD_AXIS_BASE)
        return (NativeBind){NATIVE_BIND_PAD_AXIS, (value & 1) ? 1 : -1,
                          (short)((value - PAD_AXIS_BASE) / 2u)};
    if (device == NATIVE_DEV_MOUSE && value >= MOUSE_LOOK_BASE)
        return (NativeBind){NATIVE_BIND_MOUSE_LOOK, (value & 1) ? 1 : -1,
                          (short)((value - MOUSE_LOOK_BASE) / 2u)};
    static const unsigned char kinds[] = {NATIVE_BIND_KEY, NATIVE_BIND_PAD_BUTTON, NATIVE_BIND_MOUSE_BUTTON};
    return (NativeBind){kinds[device], 0, (short)(value - 1u)};
}
static void format_field(const NativeBinds *map, int player, int device, char out[COM_VALUE]) {
    bool override = (map->device_override[player] & (1u << device)) != 0;
    bool legacy = device != NATIVE_DEV_MOUSE && !override;
    int first = device * NATIVE_SLOTS_PER_DEVICE;
    for (int action = LEGACY_ACTIONS; action < NATIVE_ACT_COUNT; ++action)
        for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot)
            if (map->player[player].slot[action][first + slot].kind != NATIVE_BIND_NONE)
                legacy = false;
    size_t used = 0;
    if (!legacy) out[used++] = override ? 'w' : 'v';
    int actions = legacy ? LEGACY_ACTIONS : NATIVE_ACT_COUNT;
    for (int action = 0; action < actions; ++action)
        for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot) {
            unsigned value = encode(map->player[player].slot[action][first + slot]);
            if (legacy) {
                out[used++] = hex[(value >> 8) & 15];
                out[used++] = hex[(value >> 4) & 15];
                out[used++] = hex[value & 15];
            } else {
                out[used++] = base64[(value >> 6) & 63];
                out[used++] = base64[value & 63];
            }
        }
    out[used] = '\0';
}
static bool parse_field(NativeBinds *map, int player, int device, const char *text) {
    if (!text || (unsigned)device >= NATIVE_DEV_COUNT)
        return false;
    size_t len = strlen(text);
    bool legacy = device != NATIVE_DEV_MOUSE && len == LEGACY_TEXT;
    bool override = !legacy && text[0] == 'w';
    if (!legacy && (len != BIND_TEXT || (*text++ != 'v' && !override)))
        return false;
    if (map) {
        map->device_override[player] &= ~(1u << device);
        if (override) map->device_override[player] |= 1u << device;
    }
    const char *digits = legacy ? hex : base64;
    unsigned radix = legacy ? 16 : 64;
    for (int action = 0; action < NATIVE_ACT_COUNT; ++action)
        for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot) {
            unsigned value = 0;
            if (!legacy || action < LEGACY_ACTIONS) {
                for (int digit = 0; digit < (legacy ? 3 : 2); ++digit) {
                    const char *found = strchr(digits, *text++);
                    if (!found) return false;
                    value = value * radix + (unsigned)(found - digits);
                }
            }
            NativeBind bind = decode(device, value);
            if (!supported(device, bind))
                return false;
            if (map && !native_binds_set(map, player, action, device * NATIVE_SLOTS_PER_DEVICE + slot, bind))
                return false;
        }
    return true;
}
/* One gamepad scheme as archive text: a v, then two base-64 digits per slot, every action, two slots each. */
bool In_BindingsPadText(const NativePadMap *map, char *out, size_t capacity) {
    if (!map || !out || capacity < In_BindingsPadTextSize())
        return false;
    size_t used = 0;
    out[used++] = 'v';
    for (int action = 0; action < NATIVE_ALL_ACT_COUNT; ++action)
        for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot) {
            NativeBind bind = map->slot[action][slot];
            if (!supported(NATIVE_DEV_GAMEPAD, bind))
                return false;
            unsigned value = encode(bind);
            out[used++] = base64[(value >> 6) & 63];
            out[used++] = base64[value & 63];
        }
    out[used] = '\0';
    return true;
}
bool In_BindingsPadParse(NativePadMap *map, const char *text) {
    if (!map || !text || strlen(text) != In_BindingsPadTextSize() - 1 || text[0] != 'v')
        return false;
    NativePadMap parsed;
    ++text;
    for (int action = 0; action < NATIVE_ALL_ACT_COUNT; ++action)
        for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot) {
            unsigned value = 0;
            for (int digit = 0; digit < 2; ++digit) {
                const char *found = *text ? strchr(base64, *text) : NULL;
                ++text;
                if (!found)
                    return false;
                value = value * 64u + (unsigned)(found - base64);
            }
            NativeBind bind = decode(NATIVE_DEV_GAMEPAD, value);
            if (!supported(NATIVE_DEV_GAMEPAD, bind))
                return false;
            parsed.slot[action][slot] = bind;
        }
    *map = parsed;
    return true;
}
/* The gamepad field of the per player archive (108 hex digits, or v or w and two base-64 digits per slot) onto the first
 * player of work. Used for the template an older build stored. */
bool In_BindingsLegacyPadParse(NativeBinds *work, const char *text) {
    return work && parse_field(work, 0, NATIVE_DEV_GAMEPAD, text);
}
size_t In_BindingsPadTextSize(void) {
    return 1u + (size_t)NATIVE_ALL_ACT_COUNT * NATIVE_SLOTS_PER_DEVICE * 2u + 1u;
}
/* The archive text of one device of one player's slots, as the cvar holds it. */
void In_BindingsFieldText(const NativeBinds *binds, int player, int device, char out[COM_VALUE]) {
    format_field(binds, player, device, out);
}
bool In_BindingsValidate(int device, const char *value) {
    return parse_field(NULL, 0, device, value);
}
static bool validate_archive(void *context, const char *value) {
    return In_BindingsValidate(*(const int *)context, value);
}
static bool validate_version(void *context, const char *text) {
    int version;
    (void)context;
    return number(text, NATIVE_BINDS_VERSION, &version);
}
static bool validate_tuning(void *context, const char *text) {
    const NativeTuningRange *rule = context;
    int value;
    return number(text, (unsigned)rule->maximum, &value) && value >= rule->minimum;
}

/* Brings a store of an older version to the current one: the devices the player edited get their flag once, and the
 * archive is rewritten with the flags and the version, so the flag is the only record of an edit from here on. */
static bool migrate_archive(In_Bindings *bindings, NativeBinds *next) {
    const Com_Cvar *var = Com_CvarFind(&bindings->common->cvars, version_cvar);
    int version;
    if (!var || !number(var->value, NATIVE_BINDS_VERSION, &version)) {
        Com_Print(bindings->common, "bindings: unknown controls store version; live bindings unchanged");
        return false;
    }
    if (version == NATIVE_BINDS_VERSION)
        return true;
    native_binds_migrate_unversioned(next);
    Com_Cvars staged = bindings->common->cvars;
    char text[COM_VALUE];
    for (int player = 0; player < NATIVE_PLAYERS; ++player)
        for (int device = 0; device < NATIVE_DEV_COUNT; ++device) {
            char name[COM_NAME];
            field_name(player, device, name);
            format_field(next, player, device, text);
            if (!Com_CvarSet(&staged, name, text)) {
                Com_Print(bindings->common, "bindings: could not migrate the controls store; live bindings unchanged");
                return false;
            }
        }
    snprintf(text, sizeof text, "%d", NATIVE_BINDS_VERSION);
    if (!Com_CvarSet(&staged, version_cvar, text)) {
        Com_Print(bindings->common, "bindings: could not migrate the controls store; live bindings unchanged");
        return false;
    }
    bindings->common->cvars = staged;
    return true;
}
static bool read_archive(In_Bindings *bindings, NativeBinds *next) {
    *next = bindings->accepted;
    for (int player = 0; player < NATIVE_PLAYERS; ++player)
        for (int device = 0; device < NATIVE_DEV_COUNT; ++device) {
            char name[COM_NAME];
            field_name(player, device, name);
            const Com_Cvar *var = Com_CvarFind(&bindings->common->cvars, name);
            if (!var || !parse_field(next, player, device, var->value)) {
                Com_Print(bindings->common, "bindings: invalid archive; live bindings unchanged");
                return false;
            }
        }
    for (int i = 0; i < NATIVE_TUNE_COUNT; ++i) {
        const NativeTuningRange *rule = &native_tuning_ranges[i];
        const Com_Cvar *var = Com_CvarFind(&bindings->common->cvars, rule->cvar);
        int value;
        if (!var || !number(var->value, (unsigned)rule->maximum, &value) ||
            !native_binds_tuning_set(next, i, value)) {
            Com_Print(bindings->common, "bindings: invalid tuning; live bindings unchanged");
            return false;
        }
    }
    return true;
}
/* The archive as the host applies it, once every config has been read: of the current version. A command that runs
 * while the configs are still being read (command below) must not stamp the version, the archive is not complete yet. */
static bool read_current_archive(In_Bindings *bindings, NativeBinds *next) {
    return read_archive(bindings, next) && migrate_archive(bindings, next);
}
bool In_BindingsApply(In_Bindings *bindings) {
    NativeBinds next;
    if (!bindings || !bindings->common || !bindings->live || !read_current_archive(bindings, &next))
        return false;
    *bindings->live = bindings->accepted = next;
    return true;
}
bool In_BindingsLoad(void *context, NativeBinds *binds) {
    In_Bindings *bindings = context;
    NativeBinds next;
    if (!bindings || !bindings->common || !bindings->live || !binds ||
        !read_current_archive(bindings, &next))
        return false;
    *binds = bindings->accepted = next;
    return true;
}
static bool refuse_request(char *error, size_t capacity, const char *reason) {
    if (error && capacity)
        snprintf(error, capacity, "%s", reason);
    return false;
}
bool In_BindingsRequest(void *context, const NativeBinds *requested, char *error, size_t capacity) {
    In_Bindings *bindings = context;
    if (error && capacity)
        error[0] = '\0';
    if (!bindings || !bindings->common || !bindings->live || !requested ||
        !bindings->common->running)
        return refuse_request(error, capacity, "bindings: no active controls host");
    if (requested->button_threshold != bindings->accepted.button_threshold)
        return refuse_request(error, capacity, "bindings: button threshold is file-only");
    if (requested->deadzone < 0 || requested->deadzone > 32767 ||
        requested->deadzone != native_deadzone_from_percent(native_deadzone_to_percent(requested->deadzone)))
        return refuse_request(error, capacity, "bindings: invalid stick deadzone");
    /* Stage the existing common archive, keeping every unrelated setting. The
     * window-thread callback publishes nothing until the atomic file write holds. */
    Com_Context staged = *bindings->common;
    for (int player = 0; player < NATIVE_PLAYERS; ++player) {
        for (int action = 0; action < NATIVE_ACT_COUNT; ++action)
            for (int slot = 0; slot < NATIVE_SLOT_COUNT; ++slot) {
                NativeBind bind = requested->player[player].slot[action][slot];
                int device = native_bind_slot_device(slot);
                if (!supported(device, bind))
                    return refuse_request(error, capacity, "bindings: invalid control");
            }
        for (int device = 0; device < NATIVE_DEV_COUNT; ++device) {
            char name[COM_NAME], text[COM_VALUE];
            field_name(player, device, name);
            format_field(requested, player, device, text);
            const Com_Cvar *var = Com_CvarFind(&staged.cvars, name);
            if (!var || !(var->flags & COM_CVAR_ARCHIVE) ||
                !Com_CvarSet(&staged.cvars, name, text))
                return refuse_request(error, capacity, "bindings: archive refused controls");
        }
    }
    {
        char text[COM_VALUE];
        snprintf(text, sizeof text, "%d", NATIVE_BINDS_VERSION);
        if (!Com_CvarSet(&staged.cvars, version_cvar, text))
            return refuse_request(error, capacity, "bindings: archive refused version");
    }
    for (int i = 0; i < NATIVE_TUNE_COUNT; ++i) {
        char text[COM_VALUE];
        const char *name = native_tuning_ranges[i].cvar;
        const Com_Cvar *var = Com_CvarFind(&staged.cvars, name);
        snprintf(text, sizeof text, "%d", native_binds_tuning_get(requested, i));
        if (!var || !(var->flags & COM_CVAR_ARCHIVE) || !Com_CvarSet(&staged.cvars, name, text))
            return refuse_request(error, capacity, "bindings: archive refused tuning");
    }
    if (bindings->staging)
        bindings->unsaved = true; /* a menu is open: the write waits for its Go Back */
    else if (!Com_WriteConfig(&staged, COM_CONFIG))
        return refuse_request(error, capacity, "bindings: failed to write " COM_CONFIG);
    bindings->common->cvars = staged.cvars;
    *bindings->live = bindings->accepted = *requested;
    return true;
}
bool In_BindingsFlush(In_Bindings *bindings, char *error, size_t capacity) {
    if (error && capacity)
        error[0] = '\0';
    if (!bindings || !bindings->unsaved)
        return true;
    if (!bindings->common || !Com_WriteConfig(bindings->common, COM_CONFIG))
        return refuse_request(error, capacity, "bindings: failed to write " COM_CONFIG);
    bindings->unsaved = false;
    return true;
}
void In_BindingsStage(In_Bindings *bindings, bool on) {
    if (!bindings)
        return;
    bindings->staging = on;
    if (!on && !In_BindingsFlush(bindings, NULL, 0))
        fprintf(stderr, "bindings: failed to write " COM_CONFIG " on leaving the menu\n");
}
static bool number(const char *text, unsigned maximum, int *value) {
    unsigned result = 0;
    if (!text || !*text)
        return false;
    for (; *text; ++text) {
        if (*text < '0' || *text > '9' || result > maximum / 10u)
            return false;
        result = result * 10u + (unsigned)(*text - '0');
        if (result > maximum)
            return false;
    }
    *value = (int)result;
    return true;
}
static bool control(int device, const char *text, NativeBind *bind) {
    int code;
    if (device == NATIVE_DEV_KEYBOARD && !strncmp(text, "key:", 4) &&
        number(text + 4, SDL_SCANCODE_COUNT - 1, &code))
        *bind = (NativeBind){NATIVE_BIND_KEY, 0, (short)code};
    else if (device == NATIVE_DEV_GAMEPAD && !strncmp(text, "button:", 7) &&
             number(text + 7, SDL_GAMEPAD_BUTTON_COUNT - 1, &code))
        *bind = (NativeBind){NATIVE_BIND_PAD_BUTTON, 0, (short)code};
    else if (device == NATIVE_DEV_GAMEPAD && !strncmp(text, "axis:", 5)) {
        size_t length = strlen(text);
        if (length < 7 || length >= 32 || (text[length - 1] != '+' && text[length - 1] != '-'))
            return false;
        char digits[32];
        memcpy(digits, text + 5, length - 6);
        digits[length - 6] = '\0';
        if (!number(digits, SDL_GAMEPAD_AXIS_COUNT - 1, &code))
            return false;
        *bind = (NativeBind){NATIVE_BIND_PAD_AXIS, text[length - 1] == '+' ? 1 : -1, (short)code};
    } else if (device == NATIVE_DEV_MOUSE && !strncmp(text, "mouse:", 6) &&
               number(text + 6, NATIVE_MOUSE_WHEEL_DOWN, &code)) {
        *bind = (NativeBind){NATIVE_BIND_MOUSE_BUTTON, 0, (short)code};
    } else if (device == NATIVE_DEV_MOUSE && !strncmp(text, "look:", 5) && strlen(text) == 7 &&
               (text[5] == 'x' || text[5] == 'y') && (text[6] == '+' || text[6] == '-')) {
        *bind = (NativeBind){NATIVE_BIND_MOUSE_LOOK, text[6] == '+' ? 1 : -1, text[5] == 'y'};
    } else
        return false;
    return supported(device, *bind);
}
static void command(void *context, const Com_Command *cmd) {
    In_Bindings *bindings = context;
    bool clearing = !strcmp(cmd->argv[0], "unbind");
    int player, slot, device = -1, action = -1;
    NativeBind bind = {0};
    if (cmd->argc != (clearing ? 5u : 6u) || !number(cmd->argv[1], NATIVE_PLAYERS, &player) ||
        player == 0 || !number(cmd->argv[4], NATIVE_SLOTS_PER_DEVICE, &slot) || slot == 0)
        goto refuse;
    for (int d = 0; d < NATIVE_DEV_COUNT; ++d)
        if (!strcmp(cmd->argv[2], devices[d]))
            device = d;
    for (int a = 0; a < NATIVE_ACT_COUNT; ++a)
        if (!strcmp(cmd->argv[3], native_action_name(a)))
            action = a;
    if (device < 0 || action < 0 || (!clearing && !control(device, cmd->argv[5], &bind)))
        goto refuse;
    NativeBinds next;
    if (!read_archive(bindings, &next))
        return;
    if (!native_binds_set(&next, player - 1, action, device * NATIVE_SLOTS_PER_DEVICE + slot - 1, bind))
        goto refuse;
    next.device_override[player - 1] |= 1u << device; /* a bound or unbound control is an edit of the device */
    char name[COM_NAME], text[COM_VALUE];
    field_name(player - 1, device, name);
    format_field(&next, player - 1, device, text);
    if (!Com_CvarSet(&bindings->common->cvars, name, text))
        goto refuse;
    *bindings->live = bindings->accepted = next;
    Com_Print(bindings->common, clearing ? "unbind: applied" : "bind: applied");
    return;
refuse:
    Com_Print(bindings->common,
              "bindings: refused; expected bind/unbind PLAYER keyboard|gamepad|mouse ACTION SLOT [CONTROL]");
}
bool In_BindingsInit(In_Bindings *bindings, Com_Context *common, NativeBinds *live) {
    if (!bindings || !common || !live)
        return false;
    /* Preflight on a copy of the variables, and the commands last: no partially registered feature on a refusal. */
    Com_Cvars vars = common->cvars;
    NativeBinds defaults;
    native_binds_defaults(&defaults);
    for (int player = 0; player < NATIVE_PLAYERS; ++player)
        for (int device = 0; device < NATIVE_DEV_COUNT; ++device) {
            char name[COM_NAME], text[COM_VALUE];
            field_name(player, device, name);
            format_field(&defaults, player, device, text);
            Com_Cvar *var = Com_CvarRegister(&vars, name, text, COM_CVAR_ARCHIVE);
            if (!var || (var->flags & COM_CVAR_READONLY) ||
                !In_BindingsValidate(device, var->value))
                return false;
            var->flags |= COM_CVAR_ARCHIVE;
            if (!Com_CvarSetValidator(&vars, name, validate_archive,
                                      (void *)&device_ids[device]))
                return false;
        }
    {
        Com_Cvar *var = Com_CvarRegister(&vars, version_cvar, "0", COM_CVAR_ARCHIVE);
        if (!var || (var->flags & COM_CVAR_READONLY) || !validate_version(NULL, var->value))
            return false;
        var->flags |= COM_CVAR_ARCHIVE;
        if (!Com_CvarSetValidator(&vars, version_cvar, validate_version, NULL))
            return false;
    }
    for (int i = 0; i < NATIVE_TUNE_COUNT; ++i) {
        const NativeTuningRange *rule = &native_tuning_ranges[i];
        char text[COM_VALUE];
        snprintf(text, sizeof text, "%d", rule->initial);
        Com_Cvar *var = Com_CvarRegister(&vars, rule->cvar, text, COM_CVAR_ARCHIVE);
        if (!var || (var->flags & COM_CVAR_READONLY) || !validate_tuning((void *)rule, var->value))
            return false;
        var->flags |= COM_CVAR_ARCHIVE;
        if (!Com_CvarSetValidator(&vars, rule->cvar, validate_tuning, (void *)rule))
            return false;
    }
    if (Com_CommandFind(&common->commands, "bind") || Com_CommandFind(&common->commands, "unbind") ||
        !Com_CommandRegister(&common->commands, "bind", command, bindings))
        return false;
    if (!Com_CommandRegister(&common->commands, "unbind", command, bindings)) {
        (void)Com_CommandUnregister(&common->commands, "bind");
        return false;
    }
    common->cvars = vars;
    *bindings = (In_Bindings){.common = common, .live = live, .accepted = *live};
    /* The configs are not read yet: the live map takes the registered fields, and the store is not brought to the current
     * version until In_BindingsApply runs after them. */
    NativeBinds registered;
    if (!read_archive(bindings, &registered))
        return false;
    *bindings->live = bindings->accepted = registered;
    return true;
}
