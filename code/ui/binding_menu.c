/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "binding_menu.h"
#include "input/native_input.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core/n64c_ranges.h"
#include "input/native_control_labels.h"
#include "ui/menu.h"
#include "input/native_look_host.h"
#include "sys/n64/native_controls.h"
#include "sys/n64/native_settings.h"
#include <pthread.h>
#include <stdatomic.h>

static In_BindingMenu *native_menu; /* owned by game_entry for the window run */
static void native_register(In_BindingMenu *menu);
static void native_unwatch(In_BindingMenu *menu);
static bool assign_load(void *context, NativeAssignStore *store);
static bool assign_request(void *context, const NativeAssignStore *store, char *error, size_t capacity);
static bool native_commit(const NativeBinds *candidate, char *error, size_t capacity)
{
    *native_input_binds() = *candidate;
    return native_input_binds_commit(error, capacity);
}

static In_BindingMenuNotifyFn change_hook_fn;
static void *change_hook_context;

void In_BindingMenuSetChangeHook(In_BindingMenuNotifyFn fn, void *context) {
    change_hook_fn = fn;
    change_hook_context = context;
}

static void notify_change_hook(void) {
    if (change_hook_fn)
        change_hook_fn(change_hook_context);
}

static bool refuse(char *error, size_t capacity, const char *reason) {
    if (error && capacity)
        snprintf(error, capacity, "%s", reason);
    return false;
}
static bool active(const In_BindingMenu *menu) {
    return menu && menu->bindings && menu->bindings->common && menu->bindings->live &&
           menu->bindings->common->running;
}
static bool target(int player, int action, int slot) {
    return player >= 0 && player < NATIVE_PLAYERS && action >= 0 && action < NATIVE_ALL_ACT_COUNT &&
           slot >= 0 && slot < NATIVE_SLOT_COUNT;
}
enum {
    MENU_BIND_DIGITS = 3,
    MENU_BIND_TEXT = (NATIVE_ALL_ACT_COUNT - NATIVE_ACT_MENU_UP) * NATIVE_SLOT_COUNT * MENU_BIND_DIGITS,
    MENU_AXIS_CODE = 0x100, MENU_MOTION_CODE = 0x200
};
_Static_assert((int)MENU_BIND_TEXT < (int)COM_VALUE, "menu bindings fit the config field");
static const char menu_digits[] = "0123456789abcdef";

static void menu_field(int player, char name[COM_NAME])
{
    snprintf(name, COM_NAME, "in_menuBind%d", player + 1);
}

static bool pack_menu_bind(int slot, NativeBind bind, unsigned *value)
{
    const int device = native_bind_slot_device(slot);
    if (!native_bind_fits(device, &bind)) return false;
    switch (bind.kind) {
    case NATIVE_BIND_NONE:
        *value = 0;
        return !bind.code && !bind.dir;
    case NATIVE_BIND_KEY:
        if (bind.code >= SDL_SCANCODE_COUNT || bind.code == SDL_SCANCODE_F10 || bind.dir ||
            !*SDL_GetScancodeName((SDL_Scancode)bind.code)) return false;
        break;
    case NATIVE_BIND_PAD_BUTTON:
        if (bind.code < 0 || bind.code >= SDL_GAMEPAD_BUTTON_COUNT || bind.dir) return false;
        break;
    case NATIVE_BIND_PAD_AXIS:
        *value = MENU_AXIS_CODE + (unsigned)bind.code * 2u + (bind.dir > 0);
        return bind.code < SDL_GAMEPAD_AXIS_COUNT;
    case NATIVE_BIND_MOUSE_LOOK:
        *value = MENU_MOTION_CODE + (unsigned)bind.code * 2u + (bind.dir > 0);
        return true;
    case NATIVE_BIND_MOUSE_BUTTON:
        if (!native_mouse_bind_supported(&bind)) return false;
        break;
    }
    *value = (unsigned)bind.code + 1u;
    return true;
}

static NativeBind unpack_menu_bind(int slot, unsigned value)
{
    const int device = native_bind_slot_device(slot);
    static const unsigned char button_kinds[] = {NATIVE_BIND_KEY, NATIVE_BIND_PAD_BUTTON, NATIVE_BIND_MOUSE_BUTTON};
    if (!value) return (NativeBind){0};
    if (device == NATIVE_DEV_GAMEPAD && value >= MENU_AXIS_CODE)
        return (NativeBind){NATIVE_BIND_PAD_AXIS, (value & 1) ? 1 : -1, (short)((value - MENU_AXIS_CODE) / 2)};
    if (device == NATIVE_DEV_MOUSE && value >= MENU_MOTION_CODE)
        return (NativeBind){NATIVE_BIND_MOUSE_LOOK, (value & 1) ? 1 : -1, (short)((value - MENU_MOTION_CODE) / 2)};
    return (NativeBind){button_kinds[device], 0, (short)(value - 1)};
}

static bool format_menu(const NativePlayerBinds *player, char out[COM_VALUE])
{
    for (int action = NATIVE_ACT_MENU_UP; action < NATIVE_ALL_ACT_COUNT; ++action)
        for (int slot = 0; slot < NATIVE_SLOT_COUNT; ++slot) {
            unsigned value;
            if (!pack_menu_bind(slot, player->slot[action][slot], &value)) return false;
            *out++ = menu_digits[value >> 8];
            *out++ = menu_digits[(value >> 4) & 15];
            *out++ = menu_digits[value & 15];
        }
    *out = 0;
    return true;
}

static bool parse_menu(NativePlayerBinds *player, const char *text)
{
    if (strlen(text) != MENU_BIND_TEXT) return false;
    for (int action = NATIVE_ACT_MENU_UP; action < NATIVE_ALL_ACT_COUNT; ++action)
        for (int slot = 0; slot < NATIVE_SLOT_COUNT; ++slot) {
            unsigned value = 0, checked;
            for (int i = 0; i < MENU_BIND_DIGITS; ++i) {
                const char *digit = strchr(menu_digits, *text++);
                if (!digit) return false;
                value = (value << 4) | (unsigned)(digit - menu_digits);
            }
            const NativeBind bind = unpack_menu_bind(slot, value);
            if (!pack_menu_bind(slot, bind, &checked) || value != checked) return false;
            if (player) player->slot[action][slot] = bind;
        }
    return true;
}

static bool validate_menu(void *context, const char *text)
{
    (void)context;
    return parse_menu(NULL, text);
}

static bool register_menu_archive(In_Bindings *bindings)
{
    Com_Cvars vars = bindings->common->cvars;
    for (int player = 0; player < NATIVE_PLAYERS; ++player) {
        char name[COM_NAME], text[COM_VALUE];
        menu_field(player, name);
        if (!format_menu(&bindings->accepted.player[player], text)) return false;
        Com_Cvar *var = Com_CvarRegister(&vars, name, text, COM_CVAR_ARCHIVE);
        if (!var || (var->flags & COM_CVAR_READONLY) || !parse_menu(NULL, var->value) ||
            !Com_CvarSetValidator(&vars, name, validate_menu, NULL)) return false;
        var->flags |= COM_CVAR_ARCHIVE;
    }
    bindings->common->cvars = vars;
    return true;
}

_Static_assert((int)NATIVE_BIND_ID_MAX == (int)N64C_CTL_ID_MAX, "the shim pad schemes and the store agree on the ids");
_Static_assert((int)NATIVE_BIND_PADS == (int)N64C_CTL_PADS_MAX, "the shim pad schemes and the store agree on the pads");
/* Keyboard and mouse is the keyboard and mouse slots of the first player. Each pad scheme is the binding field of its pad.
 * A pad with no scheme left has its field emptied, which means the position defaults. */
static bool schemes_to_store(const NativeBinds *binds, char *error, size_t capacity)
{
    N64cControlSettings store;
    NativeControls_Get(&store);
    for (int i = 0; i < store.pad_count; ++i)
        if (!native_binds_pad_find(binds, store.pads[i].id)) store.pads[i].bindings[0] = 0;
    for (int i = 0; i < binds->pad_count; ++i) {
        const NativePadScheme *scheme = &binds->pad[i];
        char text[N64C_CTL_BIND_MAX];
        if (!In_BindingsPadText(&scheme->map, text, sizeof text)) return refuse(error, capacity, "bindings: invalid pad control");
        N64cStoredPad *pad = N64cControls_FindPad(&store, scheme->id);
        if (pad && !strcmp(pad->bindings, text)) continue;
        pad = N64cControls_TouchPad(&store, scheme->id);
        if (!pad) return refuse(error, capacity, "bindings: the store cannot hold this pad");
        snprintf(pad->bindings, sizeof pad->bindings, "%s", text);
    }
    char field[COM_VALUE];
    In_BindingsFieldText(binds, 0, NATIVE_DEV_KEYBOARD, field);
    if (strlen(field) >= sizeof store.kbm_keyboard) return refuse(error, capacity, "bindings: the keyboard field does not fit the store");
    snprintf(store.kbm_keyboard, sizeof store.kbm_keyboard, "%s", field);
    In_BindingsFieldText(binds, 0, NATIVE_DEV_MOUSE, field);
    if (strlen(field) >= sizeof store.kbm_mouse) return refuse(error, capacity, "bindings: the mouse field does not fit the store");
    snprintf(store.kbm_mouse, sizeof store.kbm_mouse, "%s", field);
    return NativeControls_Set(&store, error, capacity);
}

/* The pad schemes the store keeps, onto a table loaded from the archive. A field that does not parse is a pad on the
 * defaults. */
static void schemes_from_store(NativeBinds *binds)
{
    N64cControlSettings store;
    NativeControls_Get(&store);
    binds->pad_count = 0;
    memset(binds->pad, 0, sizeof binds->pad);
    /* A template an older build kept is what a pad with no field of its own starts from, when it was edited. */
    binds->has_template = 0;
    memset(&binds->pad_template, 0, sizeof binds->pad_template);
    if (store.pad_template[0]) {
        NativeBinds *work = malloc(sizeof *work);
        if (work) {
            memset(work, 0, sizeof *work);
            native_binds_defaults(work);
            NativePadMap map;
            if (In_BindingsLegacyPadParse(work, store.pad_template)) {
                /* The template has no version either: its edit is told once, by the migration of the store. */
                native_binds_migrate_unversioned(work);
                if (native_binds_legacy_pad(work, 0, &map)) {
                    binds->pad_template = map;
                    binds->has_template = 1;
                }
            }
            free(work);
        }
    }
    for (int i = 0; i < store.pad_count && binds->pad_count < NATIVE_BIND_PADS; ++i) {
        NativePadScheme *scheme = &binds->pad[binds->pad_count];
        if (!store.pads[i].bindings[0] || !In_BindingsPadParse(&scheme->map, store.pads[i].bindings)) continue;
        if (native_binds_pad_is_previous_defaults(&scheme->map)) continue;
        snprintf(scheme->id, sizeof scheme->id, "%s", store.pads[i].id);
        ++binds->pad_count;
    }
}

static bool archive_menu(In_BindingMenu *menu, const NativeBinds *requested)
{
    In_Bindings *bindings = menu->bindings;
    Com_Context staged = *bindings->common;
    for (int player = 0; player < NATIVE_PLAYERS; ++player) {
        char name[COM_NAME], text[COM_VALUE];
        menu_field(player, name);
        const Com_Cvar *field = Com_CvarFind(&staged.cvars, name);
        if (!field || !(field->flags & COM_CVAR_ARCHIVE) ||
            !format_menu(&requested->player[player], text) || !Com_CvarSet(&staged.cvars, name, text))
            return refuse(menu->error, sizeof(menu->error), "bindings: invalid menu control");
    }
    /* The pad schemes and the keyboard and mouse text go to the controls store the config write captures. A refused
     * write puts the store back. */
    N64cControlSettings before;
    NativeControls_Get(&before);
    if (!schemes_to_store(requested, menu->error, sizeof(menu->error))) return false;
    NativeBinds live;
    In_Bindings host = *bindings;
    host.common = &staged;
    host.live = &live;
    if (!In_BindingsRequest(&host, requested, menu->error, sizeof(menu->error))) {
        (void)NativeControls_Set(&before, NULL, 0);
        return false;
    }
    bindings->common->cvars = staged.cvars;
    *bindings->live = bindings->accepted = live;
    bindings->unsaved = bindings->unsaved || host.unsaved;
    return true;
}

bool In_BindingMenuInit(In_BindingMenu *menu, In_Bindings *bindings) {
    if (!menu || !bindings || !bindings->common || !bindings->live || !bindings->common->running)
        return false;
    if (!register_menu_archive(bindings)) return false;
    *menu = (In_BindingMenu){.bindings = bindings};
    native_register(menu);
    return true;
}
bool In_BindingMenuLoad(void *context, NativeBinds *binds) {
    In_BindingMenu *menu = context;
    if (!active(menu) || !binds) return false;
    In_Bindings host = *menu->bindings;
    NativeBinds loaded;
    if (!In_BindingsLoad(&host, &loaded)) return false;
    for (int player = 0; player < NATIVE_PLAYERS; ++player) {
        char name[COM_NAME];
        menu_field(player, name);
        const Com_Cvar *field = Com_CvarFind(&host.common->cvars, name);
        if (!field || !parse_menu(&loaded.player[player], field->value)) return false;
    }
    schemes_from_store(&loaded);
    *binds = menu->bindings->accepted = loaded;
    return true;
}
bool In_BindingMenuRequest(void *context, const NativeBinds *requested, char *error, size_t capacity) {
    In_BindingMenu *menu = context;
    if (!active(menu) || !requested)
        return refuse(error, capacity, "bindings: no active menu host");
    /* Keep the menu diagnostic even when the registered host supplies its own
     * error buffer. The binding owner publishes neither cvars nor its live map
     * until its atomic archive write succeeds. */
    bool accepted = archive_menu(menu, requested);
    if (error && capacity && error != menu->error)
        snprintf(error, capacity, "%s", menu->error);
    if (accepted)
        notify_change_hook();
    return accepted;
}
/* Execute the existing bind/unbind command in an isolated common context. Its
 * guarded cvars and parser remain the sole edit rules. Only the resulting map
 * goes to the real atomic request; pending startup/quit commands never run here. */
static bool edit(In_BindingMenu *menu, int player, int action, int slot, NativeBind bind) {
    if (!active(menu))
        return false;
    if (!target(player, action, slot))
        return refuse(menu->error, sizeof(menu->error), "bindings: unsupported target");
    if (native_action_is_menu(action)) {
        NativeBinds candidate;
        if (!In_BindingMenuLoad(menu, &candidate) || !native_binds_set(&candidate, player, action, slot, bind))
            return refuse(menu->error, sizeof(menu->error), "bindings: invalid menu control");
        if (menu == native_menu) return native_commit(&candidate, menu->error, sizeof(menu->error));
        return In_BindingMenuRequest(menu, &candidate, menu->error, sizeof(menu->error));
    }
    static const char *const devices[] = {"keyboard", "gamepad", "mouse"};
    const char *device = devices[native_bind_slot_device(slot)];
    char control[32] = "";
    if (bind.kind == NATIVE_BIND_KEY && bind.dir == 0)
        snprintf(control, sizeof(control), "key:%d", bind.code);
    else if (bind.kind == NATIVE_BIND_PAD_BUTTON && bind.dir == 0)
        snprintf(control, sizeof(control), "button:%d", bind.code);
    else if (bind.kind == NATIVE_BIND_PAD_AXIS && (bind.dir == -1 || bind.dir == 1))
        snprintf(control, sizeof(control), "axis:%d%c", bind.code, bind.dir > 0 ? '+' : '-');
    else if (bind.kind == NATIVE_BIND_MOUSE_BUTTON && bind.dir == 0)
        snprintf(control, sizeof(control), "mouse:%d", bind.code);
    else if (bind.kind == NATIVE_BIND_MOUSE_LOOK && native_bind_fits(NATIVE_DEV_MOUSE, &bind))
        snprintf(control, sizeof(control), "look:%c%c", bind.code ? 'y' : 'x', bind.dir > 0 ? '+' : '-');
    else if (bind.kind != NATIVE_BIND_NONE || bind.code != 0 || bind.dir != 0)
        return refuse(menu->error, sizeof(menu->error), "bindings: unsupported replacement");
    Com_Context staged = *menu->bindings->common;
    staged.commands = (Com_CommandBuffer){0};
    NativeBinds candidate = menu->bindings->accepted;
    In_Bindings host = *menu->bindings;
    host.common = &staged;
    host.live = &candidate;
    const char *verb = control[0] ? "bind" : "unbind";
    const Com_CommandEntry *entry = Com_CommandFind(&menu->bindings->common->commands, verb);
    if (entry && entry->context == menu->bindings &&
        !Com_CommandRegister(&staged.commands, verb, entry->function, &host)) {
        Com_CommandBufferFree(&staged.commands);
        return refuse(menu->error, sizeof(menu->error), "bindings: cannot stage command");
    }
    if (staged.commands.count != 1) {
        Com_CommandBufferFree(&staged.commands);
        return refuse(menu->error, sizeof(menu->error), "bindings: command is not registered");
    }
    char command[COM_COMMAND_TEXT];
    snprintf(command, sizeof(command), "%s %d %s %s %d %s", control[0] ? "bind" : "unbind",
             player + 1, device, native_action_name(action), slot % NATIVE_SLOTS_PER_DEVICE + 1, control);
    bool accepted = Com_CommandAppend(&staged.commands, command) &&
                    Com_CommandExecute(&staged.commands, 1) == 1 &&
                    native_bind_equal(&candidate.player[player].slot[action][slot], &bind);
    Com_CommandBufferFree(&staged.commands);
    if (!accepted)
        return refuse(menu->error, sizeof(menu->error), "bindings: command refused replacement");
    if (menu == native_menu) return native_commit(&candidate, menu->error, sizeof(menu->error));
    return In_BindingMenuRequest(menu, &candidate, menu->error, sizeof(menu->error));
}
bool In_BindingMenuCapture(In_BindingMenu *menu, int player, int action, int slot) {
    if (!active(menu))
        return false;
    if (!target(player, action, slot) || menu->capturing || menu->pending)
        return refuse(menu->error, sizeof(menu->error), "bindings: invalid or busy capture");
    if (!native_input_capture_begin(native_bind_slot_device(slot)))
        return refuse(menu->error, sizeof(menu->error), "bindings: capture unavailable");
    menu->player = player;
    menu->action = action;
    menu->slot = slot;
    menu->capturing = true;
    menu->error[0] = '\0';
    return true;
}
int In_BindingMenuPoll(In_BindingMenu *menu) {
    if (!active(menu) || !menu->capturing)
        return -1;
    int result = native_input_capture_poll(&menu->replacement);
    if (result == 0)
        return 0;
    menu->capturing = false;
    menu->pending = result == 1;
    if (!menu->pending)
        refuse(menu->error, sizeof(menu->error), "bindings: capture cancelled");
    return menu->pending ? 1 : -1;
}
void In_BindingMenuCancel(In_BindingMenu *menu) {
    if (!menu)
        return;
    if (menu == native_menu) native_unwatch(menu);
    if (menu->capturing)
        native_input_capture_cancel();
    menu->capturing = menu->pending = false;
    menu->error[0] = '\0';
}
bool In_BindingMenuApply(In_BindingMenu *menu) {
    if (!active(menu))
        return false;
    if (!menu->pending)
        return refuse(menu->error, sizeof(menu->error), "bindings: no captured replacement");
    if (!edit(menu, menu->player, menu->action, menu->slot, menu->replacement))
        return false;
    menu->pending = false;
    return true;
}
bool In_BindingMenuUnbind(In_BindingMenu *menu, int player, int action, int slot) {
    if (!active(menu))
        return false;
    if (menu->capturing || menu->pending)
        return refuse(menu->error, sizeof(menu->error), "bindings: cancel replacement before unbinding");
    return edit(menu, player, action, slot, (NativeBind){0});
}

enum { CAP_IDLE, CAP_START, CAP_WAITING, CAP_READY, CAP_CANCELLED, CAP_FAILED, CAP_STOP };
static pthread_mutex_t native_lock = PTHREAD_MUTEX_INITIALIZER;
static struct {
    NativeBinds binds;
    unsigned devices;
    int capture, answer;
    ControlEdit target, edit;
    NativeBind captured;
    Uint64 started; /* SDL_GetTicks when the page asked for the capture */
    char capture_error[96], request_error[96];
} native;
static bool watching;
static int back_down; /* 1 pressed, 2 released before the window service */
static NativeBind back_input;
static atomic_bool editor_open, editor_clear;
static bool editor_filter_installed, editor_cancel;
static SDL_EventFilter previous_filter;
static void *previous_filter_context;

void In_NativeBindingMenuView(bool open)
{
    atomic_store(&editor_clear, false);
    atomic_store(&editor_open, open);
}

bool In_NativeBindingMenuTakeClear(void)
{
    return atomic_exchange(&editor_clear, false);
}

static bool SDLCALL editor_filter(void *context, SDL_Event *event)
{
    const In_BindingMenu *menu = context;
    if (previous_filter && !previous_filter(previous_filter_context, event)) return false;
    if (!SDL_IsMainThread() || !atomic_load(&editor_open)) return true;
    if (menu_presentation().owner != NATIVE_EDIT_BINDINGS_PAGE) return true;
    if ((event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_KEY_UP) &&
        (event->key.scancode == SDL_SCANCODE_DELETE || event->key.scancode == SDL_SCANCODE_BACKSPACE) &&
        !menu->capturing) {
        if (event->type == SDL_EVENT_KEY_DOWN && !event->key.repeat)
            atomic_store(&editor_clear, true);
        return false;
    }
    /* Pad X clears the focused cell as Delete does, for a player with only a gamepad. A capture takes it as input. */
    if ((event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || event->type == SDL_EVENT_GAMEPAD_BUTTON_UP) &&
        event->gbutton.button == SDL_GAMEPAD_BUTTON_WEST && !menu->capturing) {
        if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) atomic_store(&editor_clear, true);
        return false;
    }
    /* A right click is input for a keyboard and mouse cell. It ends only a gamepad cell's capture, which a mouse
     * button can never bind. */
    if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.button == SDL_BUTTON_RIGHT && menu->capturing &&
        native_bind_slot_device(menu->slot) == NATIVE_DEV_GAMEPAD) {
        editor_cancel = true;
        return false;
    }
    return true;
}

static void editor_filter_update(In_BindingMenu *menu)
{
    bool open = atomic_load(&editor_open);
    if (open == editor_filter_installed) return;
    if (open) {
        SDL_GetEventFilter(&previous_filter, &previous_filter_context);
        SDL_SetEventFilter(editor_filter, menu);
    } else {
        SDL_SetEventFilter(previous_filter, previous_filter_context);
        editor_cancel = false;
    }
    editor_filter_installed = open;
    /* Edits stay in memory while Game Bindings is open and reach the disk once, as Go Back leaves it. */
    In_BindingsStage(menu->bindings, open);
}

static struct {
    N64cControlSettings requested;
    int answer;
    int pulse_player;
    char error[96];
} controls_menu;

static void native_register(In_BindingMenu *menu)
{
    native_menu = menu;
    memset(&native, 0, sizeof native);
    native.binds = menu->bindings->accepted;
    native.devices = (1u << NATIVE_DEV_COUNT) - 1;
    memset(&controls_menu, 0, sizeof controls_menu);
    In_NativeBindingMenuView(false);
    /* The assignment is kept in the controls store, so the callbacks hold no context. */
    (void)native_input_assign_bind(NULL, assign_load, assign_request);
}

unsigned In_NativeBindingMenuNow(NativeBinds *binds)
{
    pthread_mutex_lock(&native_lock);
    *binds = native.binds;
    unsigned devices = native.devices;
    pthread_mutex_unlock(&native_lock);
    /* The guest can change the scheme before the next window tick. */
    for (int player = 0; player < NATIVE_PLAYERS; ++player) {
        native_binds_player_effective(binds, player, native_look_current_scheme(player), &binds->player[player]);
        /* The page shows the scheme of the pad that plays this player, and the defaults when none does. */
        const char *pad_id = native_input_port_pad_id(player);
        NativePadMap map;
        native_binds_pad_map(binds, pad_id, player, &map);
        for (int action = 0; action < NATIVE_ALL_ACT_COUNT; ++action)
            for (int slot = 0; slot < NATIVE_SLOTS_PER_DEVICE; ++slot)
                binds->player[player].slot[action][NATIVE_DEV_GAMEPAD * NATIVE_SLOTS_PER_DEVICE + slot] = map.slot[action][slot];
    }
    return devices;
}

bool In_NativeBindingMenuCapture(int player, int action, int slot)
{
    pthread_mutex_lock(&native_lock);
    bool ok = target(player, action, slot) && native.capture == CAP_IDLE &&
              (native.devices & (1u << native_bind_slot_device(slot)));
    if (ok) {
        native.target = (ControlEdit){.player = player, .action = action, .slot = slot};
        native.capture = CAP_START;
        native.started = SDL_GetTicks();
    }
    pthread_mutex_unlock(&native_lock);
    return ok;
}

static bool native_capture_running(void) { return native.capture == CAP_START || native.capture == CAP_WAITING; }

int In_NativeBindingMenuPoll(NativeBind *bind, char *error, size_t capacity)
{
    pthread_mutex_lock(&native_lock);
    int result = 0;
    if (native.capture == CAP_READY) {
        *bind = native.captured;
        result = 1;
    } else if (native.capture == CAP_CANCELLED || native.capture == CAP_FAILED) {
        result = -1;
    }
    if (error && capacity)
        snprintf(error, capacity, "%s", native.capture == CAP_FAILED ? native.capture_error : "");
    if (result) {
        native.capture = CAP_IDLE;
    } else if (native_capture_running() && SDL_GetTicks() - native.started >= BINDING_CAPTURE_MS) {
        /* The time ran out with no input: the window thread ends the capture, and the page clears the slot. */
        native.capture = CAP_STOP;
        result = BINDING_CAPTURE_EXPIRED;
    }
    pthread_mutex_unlock(&native_lock);
    return result;
}

int In_NativeBindingMenuCountdown(void)
{
    pthread_mutex_lock(&native_lock);
    int left = 0;
    if (native_capture_running()) {
        const Uint64 spent = SDL_GetTicks() - native.started;
        if (spent < BINDING_CAPTURE_MS) left = (int)((BINDING_CAPTURE_MS - spent + 999) / 1000);
    }
    pthread_mutex_unlock(&native_lock);
    return left;
}

void In_NativeBindingMenuCancel(void)
{
    pthread_mutex_lock(&native_lock);
    if (native.capture != CAP_IDLE) native.capture = CAP_STOP;
    pthread_mutex_unlock(&native_lock);
}

void native_controls_ask(const ControlEdit *edit, unsigned what)
{
    pthread_mutex_lock(&native_lock);
    native.edit = *edit;
    native.answer = what == DO_CONTROLS ? N64C_ASK_PENDING : N64C_ASK_REFUSED;
    snprintf(native.request_error, sizeof native.request_error, "%s",
             what == DO_CONTROLS ? "" : "bindings: invalid request");
    pthread_mutex_unlock(&native_lock);
}

int In_NativeBindingMenuAnswer(char *error, size_t capacity)
{
    pthread_mutex_lock(&native_lock);
    int answer = native.answer;
    if (error && capacity)
        snprintf(error, capacity, "%s", answer == N64C_ASK_REFUSED ? native.request_error : "");
    pthread_mutex_unlock(&native_lock);
    return answer;
}

void In_NativeBindingMenuLabel(const NativeBind *bind, char *label, size_t capacity)
{
    native_bind_label(bind, label, capacity);
}

/* While raw capture is active the shim neutralizes the guest pad. Observe B
 * on either input device so the selected capture device does not limit cancel. */
static bool SDLCALL native_capture_back(void *context, SDL_Event *event)
{
    if (!SDL_IsMainThread()) return true;
    const In_BindingMenu *menu = context;
    const NativeBinds *binds = native_input_binds();
    NativeBind input;
    int pressed;
    switch (event->type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        if (event->key.repeat) return true;
        input = (NativeBind){NATIVE_BIND_KEY, 0, (short)event->key.scancode};
        pressed = event->type == SDL_EVENT_KEY_DOWN;
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        input = (NativeBind){NATIVE_BIND_PAD_BUTTON, 0, (short)event->gbutton.button};
        pressed = event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (back_down && back_input.kind == NATIVE_BIND_PAD_AXIS && back_input.code == event->gaxis.axis &&
            event->gaxis.value * back_input.dir < binds->button_threshold)
            back_down = 2;
        if (event->gaxis.value > -binds->button_threshold && event->gaxis.value < binds->button_threshold)
            return true;
        input = (NativeBind){NATIVE_BIND_PAD_AXIS, event->gaxis.value > 0 ? 1 : -1, (short)event->gaxis.axis};
        pressed = 1;
        break;
    default:
        return true;
    }
    if (!pressed) {
        if (back_down && native_bind_equal(&input, &back_input)) back_down = 2;
        return true;
    }
    NativePlayerBinds composed = binds->player[menu->player];
    native_binds_compose_pad(binds, native_input_port_pad_id(menu->player), menu->player, 0, &composed);
    for (int slot = 0; slot < NATIVE_SLOT_COUNT; slot++) {
        if (native_bind_slot_device(slot) != native_bind_slot_device(menu->slot) &&
            native_bind_equal(&input, &composed.slot[NATIVE_ACT_MENU_BACK][slot])) {
            back_input = input;
            back_down = 1;
            break;
        }
    }
    return true;
}

static void native_unwatch(In_BindingMenu *menu)
{
    if (watching) SDL_RemoveEventWatch(native_capture_back, menu);
    watching = false;
    back_down = 0;
}

static bool native_capture_start(In_BindingMenu *menu, const ControlEdit *edit)
{
    if (!active(menu)) return false;
    if (!target(edit->player, edit->action, edit->slot) || menu->capturing || menu->pending)
        return refuse(menu->error, sizeof(menu->error), "bindings: invalid or busy capture");
    const int dev = native_bind_slot_device(edit->slot);
    const int allow_motion = edit->action >= NATIVE_ACT_LOOK_UP && edit->action <= NATIVE_ACT_LOOK_RIGHT;
    const int started = dev == NATIVE_DEV_GAMEPAD
                            ? native_input_capture_begin(NATIVE_DEV_GAMEPAD)
                            : native_input_capture_begin_kbm(allow_motion);
    if (!started)
        return refuse(menu->error, sizeof(menu->error), "bindings: capture unavailable");
    menu->player = edit->player;
    menu->action = edit->action;
    menu->slot = edit->slot;
    menu->capturing = true;
    menu->error[0] = '\0';
    return true;
}

static void native_capture_take(In_BindingMenu *menu)
{
    if (native.capture == CAP_STOP) {
        In_BindingMenuCancel(menu);
        native.capture = CAP_IDLE;
    } else if (native.capture == CAP_START) {
        const ControlEdit *edit = &native.target;
        if (native_capture_start(menu, edit)) {
            watching = SDL_AddEventWatch(native_capture_back, menu);
            if (watching) {
                native.capture = CAP_WAITING;
            } else {
                In_BindingMenuCancel(menu);
                snprintf(native.capture_error, sizeof native.capture_error, "bindings: capture monitor unavailable");
                native.capture = CAP_FAILED;
            }
        } else {
            snprintf(native.capture_error, sizeof native.capture_error, "%.*s", (int)sizeof native.capture_error - 1,
                     menu->error[0] ? menu->error : "bindings: capture unavailable");
            native.capture = CAP_FAILED;
        }
    } else if (native.capture == CAP_WAITING) {
        int result = In_BindingMenuPoll(menu);
        if (result || back_down == 2 || editor_cancel) {
            if (result == 1 && !back_down && !editor_cancel) {
                native.captured = menu->replacement;
                native.capture = CAP_READY;
            } else {
                native.capture = CAP_CANCELLED;
            }
            In_BindingMenuCancel(menu);
        }
        editor_cancel = false;
    }
}

static bool native_apply_scheme(NativeBinds *candidate, const ControlEdit *edit, char *error, size_t capacity)
{
    const bool is_kbm = !strcmp(edit->scheme, "kbm");
    if (edit->kind == CONTROL_RESET) {
        if (is_kbm) {
            native_binds_kbm_reset(candidate);
            return native_commit(candidate, error, capacity);
        }
        if (!native_binds_pad_reset(candidate, edit->scheme))
            return refuse(error, capacity, "bindings: unsupported scheme");
        return native_commit(candidate, error, capacity);
    }
    if (edit->action < 0 || edit->action >= NATIVE_ALL_ACT_COUNT || edit->slot < 0 || edit->slot >= NATIVE_SLOT_COUNT)
        return refuse(error, capacity, "bindings: unsupported target");
    if (edit->kind != CONTROL_BIND && edit->kind != N64C_CONTROL_CLEAR)
        return refuse(error, capacity, "bindings: invalid request");

    const int device = native_bind_slot_device(edit->slot);
    const int first = device * NATIVE_SLOTS_PER_DEVICE;
    const NativeBind bind = edit->kind == CONTROL_BIND ? edit->bind : (NativeBind){0};

    if (is_kbm) {
        if (device == NATIVE_DEV_GAMEPAD)
            return refuse(error, capacity, "bindings: invalid control");
        const int layout_port = edit->player >= 0 && edit->player < NATIVE_PLAYERS ? edit->player : 0;
        const int layout = native_look_current_scheme(layout_port);
        if (!native_action_is_menu(edit->action)) {
            NativePlayerBinds chosen;
            native_binds_player_effective(candidate, 0, layout, &chosen);
            candidate->device_override[0] |= 1u << device;
            for (int action = 0; action < NATIVE_ACT_MENU_UP; ++action)
                memcpy(&candidate->player[0].slot[action][first], &chosen.slot[action][first],
                       sizeof(NativeBind) * NATIVE_SLOTS_PER_DEVICE);
            if (edit->kind == CONTROL_BIND && edit->has_replace && edit->replace_slot >= 0 &&
                edit->replace_slot < NATIVE_SLOT_COUNT && edit->replace_slot != edit->slot) {
                const int old_dev = native_bind_slot_device(edit->replace_slot);
                if (old_dev == NATIVE_DEV_GAMEPAD)
                    return refuse(error, capacity, "bindings: invalid control");
                if (old_dev != device) {
                    const int old_first = old_dev * NATIVE_SLOTS_PER_DEVICE;
                    candidate->device_override[0] |= 1u << old_dev;
                    for (int action = 0; action < NATIVE_ACT_MENU_UP; ++action)
                        memcpy(&candidate->player[0].slot[action][old_first], &chosen.slot[action][old_first],
                               sizeof(NativeBind) * NATIVE_SLOTS_PER_DEVICE);
                }
            }
        }
        if (edit->kind == CONTROL_BIND && edit->has_replace && edit->replace_slot >= 0 &&
            edit->replace_slot < NATIVE_SLOT_COUNT && edit->replace_slot != edit->slot) {
            if (native_bind_slot_device(edit->replace_slot) == NATIVE_DEV_GAMEPAD ||
                !native_binds_set(candidate, 0, edit->action, edit->replace_slot, (NativeBind){0}))
                return refuse(error, capacity, "bindings: invalid control");
        }
        if (!native_binds_set(candidate, 0, edit->action, edit->slot, bind))
            return refuse(error, capacity, "bindings: invalid control");
        NativePlayerBinds effective;
        native_binds_player_effective(candidate, 0, layout, &effective);
        binding_hide_inactive(&effective, layout);
        if (edit->kind == CONTROL_BIND)
            effective.slot[edit->action][edit->slot] = bind;
        int other_action = 0;
        for (int guard = 0; guard < NATIVE_ALL_ACT_COUNT &&
                            native_binds_kbm_conflict(&effective, edit->action, edit->slot, &other_action);
             ++guard) {
            for (int s = first; s < first + NATIVE_SLOTS_PER_DEVICE; ++s) {
                if (native_bind_equal(&effective.slot[other_action][s], &bind)) {
                    (void)native_binds_set(candidate, 0, other_action, s, (NativeBind){0});
                    effective.slot[other_action][s] = (NativeBind){0};
                }
            }
        }
        return native_commit(candidate, error, capacity);
    }

    if (device != NATIVE_DEV_GAMEPAD)
        return refuse(error, capacity, "bindings: invalid control");
    int port = -1;
    for (int p = 0; p < NATIVE_PLAYERS; ++p)
        if (!strcmp(native_input_port_pad_id(p), edit->scheme)) {
            port = p;
            break;
        }
    const int layout = native_look_current_scheme(port >= 0 ? port : 0);
    if (!native_binds_pad_set(candidate, edit->scheme, port, edit->action, edit->slot - first, bind))
        return refuse(error, capacity, "bindings: invalid control");
    NativePlayerBinds composed;
    memset(&composed, 0, sizeof composed);
    native_binds_compose_pad(candidate, edit->scheme, port, layout, &composed);
    binding_hide_inactive(&composed, layout);
    if (edit->kind == CONTROL_BIND)
        composed.slot[edit->action][edit->slot] = bind;
    NativePadMap effective_pad;
    for (int a = 0; a < NATIVE_ALL_ACT_COUNT; ++a)
        for (int s = 0; s < NATIVE_SLOTS_PER_DEVICE; ++s)
            effective_pad.slot[a][s] = composed.slot[a][first + s];
    int other_action = 0;
    for (int guard = 0; guard < NATIVE_ALL_ACT_COUNT &&
                        native_binds_pad_conflict(&effective_pad, edit->action, edit->slot - first, &other_action);
         ++guard) {
        for (int s = 0; s < NATIVE_SLOTS_PER_DEVICE; ++s) {
            if (native_bind_equal(&effective_pad.slot[other_action][s], &bind)) {
                (void)native_binds_pad_set(candidate, edit->scheme, port, other_action, s, (NativeBind){0});
                effective_pad.slot[other_action][s] = (NativeBind){0};
            }
        }
    }
    return native_commit(candidate, error, capacity);
}

static bool native_apply(In_BindingMenu *menu, const ControlEdit *edit, char *error, size_t capacity)
{
    if (!active(menu))
        return refuse(error, capacity, "bindings: no active menu host");
    NativeBinds candidate = *native_input_binds();
    if (edit->kind == N64C_CONTROL_TUNE) {
        if (!native_binds_tuning_set(&candidate, edit->action, edit->slot))
            return refuse(error, capacity, "bindings: invalid tuning value");
        return native_commit(&candidate, error, capacity);
    }
    if (edit->scheme[0])
        return native_apply_scheme(&candidate, edit, error, capacity);
    if (edit->kind == CONTROL_RESET) {
        if (edit->player < 0 || edit->player >= NATIVE_PLAYERS)
            return refuse(error, capacity, "bindings: unsupported player");
        native_binds_player_defaults(&candidate, edit->player);
        (void)native_binds_pad_reset(&candidate, native_input_port_pad_id(edit->player));
        return native_commit(&candidate, error, capacity);
    }
    if (!target(edit->player, edit->action, edit->slot))
        return refuse(error, capacity, "bindings: unsupported target");

    int device = native_bind_slot_device(edit->slot);
    int first = device * NATIVE_SLOTS_PER_DEVICE;
    const bool menu_action = native_action_is_menu(edit->action);
    const bool pad_slot = device == NATIVE_DEV_GAMEPAD;
    /* A gamepad slot belongs to the scheme of the pad that plays this player. Nothing else changes. */
    const char *pad_id = native_input_port_pad_id(edit->player);
    if (pad_slot && !*pad_id) return refuse(error, capacity, "bindings: no pad plays this player");
    if (!menu_action && !pad_slot) {
        NativePlayerBinds chosen;
        native_binds_player_effective(&candidate, edit->player, native_look_current_scheme(edit->player), &chosen);
        candidate.device_override[edit->player] |= 1u << device;
        for (int action = 0; action < NATIVE_ACT_MENU_UP; ++action)
            memcpy(&candidate.player[edit->player].slot[action][first], &chosen.slot[action][first],
                   sizeof(NativeBind) * NATIVE_SLOTS_PER_DEVICE);
    }

    if (edit->kind == CONTROL_BIND || edit->kind == N64C_CONTROL_CLEAR) {
        NativeBind bind = edit->kind == CONTROL_BIND ? edit->bind : (NativeBind){0};
        if (pad_slot ? !native_binds_pad_set(&candidate, pad_id, edit->player, edit->action, edit->slot - first, bind)
                     : !native_binds_set(&candidate, edit->player, edit->action, edit->slot, bind))
            return refuse(error, capacity, "bindings: invalid control");
        NativeBinds effective = candidate;
        for (int p = 0; p < NATIVE_PLAYERS; ++p) {
            const int layout = native_look_current_scheme(p);
            native_binds_player_effective(&candidate, p, layout, effective.player + p);
            native_binds_compose_pad(&candidate, native_input_port_pad_id(p), p, 0,effective.player + p);
            binding_hide_inactive(effective.player + p, layout);
        }
        if (edit->kind == CONTROL_BIND)
            effective.player[edit->player].slot[edit->action][edit->slot] = bind;
        int player, action;
        for (int guard = 0; guard < NATIVE_PLAYERS * NATIVE_ALL_ACT_COUNT &&
                            native_binds_conflict(&effective, edit->player, edit->action, edit->slot, &player, &action);
             ++guard) {
            if (!pad_slot && !native_action_is_menu(action) && !(candidate.device_override[player] & (1u << device))) {
                NativePlayerBinds other_eff;
                native_binds_player_effective(&candidate, player, native_look_current_scheme(player), &other_eff);
                candidate.device_override[player] |= 1u << device;
                for (int a = 0; a < NATIVE_ACT_MENU_UP; ++a)
                    memcpy(&candidate.player[player].slot[a][first], &other_eff.slot[a][first],
                           sizeof(NativeBind) * NATIVE_SLOTS_PER_DEVICE);
            }
            for (int s = first; s < first + NATIVE_SLOTS_PER_DEVICE; ++s) {
                if (native_bind_equal(&effective.player[player].slot[action][s], &bind)) {
                    if (pad_slot)
                        (void)native_binds_pad_set(&candidate, native_input_port_pad_id(player), player, action, s - first,
                                                 (NativeBind){0});
                    else
                        (void)native_binds_set(&candidate, player, action, s, (NativeBind){0});
                    effective.player[player].slot[action][s] = (NativeBind){0};
                }
            }
        }
    } else {
        return refuse(error, capacity, "bindings: invalid request");
    }
    return native_commit(&candidate, error, capacity);
}

/* The assignment and the controls store. The shim keeps the live table, the store keeps what the next save writes. */
_Static_assert((int)NATIVE_ASSIGN_ID_MAX == (int)N64C_CTL_ID_MAX, "the shim table and the store agree on the ids");
_Static_assert((int)NATIVE_ASSIGN_PADS == (int)N64C_CTL_PADS_MAX, "the shim table and the store agree on the pads");
_Static_assert((int)NATIVE_ASSIGN_ID_MAX == (int)ASSIGNVIEW_ID, "the shim table and the view agree on the ids");
_Static_assert((int)NATIVE_ASSIGN_UNSET == (int)N64C_CTL_UNSET, "the shim table and the store agree on unset");
static bool assign_load(void *context, NativeAssignStore *store)
{
    (void)context;
    N64cControlSettings settings;
    NativeControls_Get(&settings);
    store->auto_assign = settings.auto_assign;
    store->kbm_player = settings.kbm_player;
    store->pad_count = settings.pad_count;
    for (int i = 0; i < settings.pad_count; ++i) {
        snprintf(store->pad[i].id, sizeof store->pad[i].id, "%s", settings.pads[i].id);
        store->pad[i].player = settings.pads[i].player;
    }
    return true;
}

static bool assign_request(void *context, const NativeAssignStore *store, char *error, size_t capacity)
{
    (void)context;
    N64cControlSettings settings;
    NativeControls_Get(&settings);
    settings.auto_assign = store->auto_assign;
    settings.kbm_player = store->kbm_player;
    for (int i = 0; i < settings.pad_count; ++i) settings.pads[i].player = N64C_CTL_UNSET;
    for (int i = 0; i < store->pad_count; ++i) {
        N64cStoredPad *pad = N64cControls_TouchPad(&settings, store->pad[i].id);
        if (pad) pad->player = store->pad[i].player;
    }
    const bool ok = NativeControls_Set(&settings, error, capacity);
    if (ok) notify_change_hook();
    return ok;
}

void In_NativeControlSettingsNow(N64cControlSettings *out)
{
    if (out) NativeControls_Get(out);
}

void In_NativeControlSettingsAsk(const N64cControlSettings *requested)
{
    if (!requested) return;
    pthread_mutex_lock(&native_lock);
    controls_menu.requested = *requested;
    controls_menu.error[0] = 0;
    controls_menu.answer = N64C_ASK_PENDING;
    pthread_mutex_unlock(&native_lock);
}

int In_NativeControlSettingsAnswer(char *error, size_t capacity)
{
    pthread_mutex_lock(&native_lock);
    const int answer = controls_menu.answer;
    if (error && capacity) snprintf(error, capacity, "%s", answer == N64C_ASK_REFUSED ? controls_menu.error : "");
    pthread_mutex_unlock(&native_lock);
    return answer;
}

void In_NativeControlPulse(int player)
{
    pthread_mutex_lock(&native_lock);
    controls_menu.pulse_player = (player >= 1 && player <= NATIVE_PLAYERS) ? player : 0;
    pthread_mutex_unlock(&native_lock);
}

/* The tuning the archive keeps beside the bindings is the store's: the mouse and keyboard settings and the default pad's.
 * A value the archive refuses refuses the save, naming the setting. Every pad's own settings are read from the store by
 * pad id where they play, so they are not copied. */
bool In_BindingsTuningFromStore(NativeBinds *binds, const N64cControlSettings *store, char *error, size_t capacity)
{
    if (store->mouse.sensitivity < N64C_RANGE_MOUSE_SENSITIVITY_MIN ||
        store->mouse.sensitivity > N64C_RANGE_MOUSE_SENSITIVITY_MAX) {
        if (error && capacity)
            snprintf(error, capacity, "settings: %s %d is outside the archive range",
                     native_tuning_ranges[NATIVE_TUNE_MOUSE_SENSITIVITY].cvar, store->mouse.sensitivity);
        return false;
    }
    int legacy_mouse = (store->mouse.sensitivity + N64C_RANGE_MOUSE_SENSITIVITY_SCALE / 2) /
                       N64C_RANGE_MOUSE_SENSITIVITY_SCALE;
    if (legacy_mouse < N64C_RANGE_SENSITIVITY_MIN) legacy_mouse = N64C_RANGE_SENSITIVITY_MIN;
    const int values[NATIVE_TUNE_COUNT] = {
        [NATIVE_TUNE_MOUSE_SENSITIVITY] = legacy_mouse,
        [NATIVE_TUNE_MOUSE_INVERT] = store->mouse.invert_y,
        [NATIVE_TUNE_DEADZONE] = store->gamepad_default.move_dead_zone,
        [NATIVE_TUNE_LOOK_SENSITIVITY] = store->gamepad_default.look_sensitivity,
        [NATIVE_TUNE_WALK_TOGGLE] = store->keyboard.walk_mode,
        [NATIVE_TUNE_RUMBLE] = store->gamepad_default.vibration,
    };
    for (int i = 0; i < NATIVE_TUNE_COUNT; ++i)
        if (!native_binds_tuning_set(binds, i, values[i])) {
            if (error && capacity)
                snprintf(error, capacity, "settings: %s %d is outside the archive range", native_tuning_ranges[i].cvar, values[i]);
            return false;
        }
    return true;
}

static bool controls_settings_apply(In_BindingMenu *menu, const N64cControlSettings *requested, char *error,
                                    size_t capacity)
{
    NativeBinds *live = native_input_binds();
    if (live) {
        /* Every tuning is checked on a copy first, so a refused one changes neither the store nor the live bindings. */
        NativeBinds *tuned = malloc(sizeof *tuned);
        if (!tuned) return refuse(error, capacity, "settings: out of memory");
        *tuned = *live;
        const bool fits = In_BindingsTuningFromStore(tuned, requested, error, capacity);
        free(tuned);
        if (!fits) return false;
    }
    N64cControlSettings before;
    NativeControls_Get(&before);
    if (!NativeControls_Set(requested, error, capacity)) return false;
    if (active(menu) && !Com_WriteConfig(menu->bindings->common, COM_CONFIG)) {
        (void)NativeControls_Set(&before, NULL, 0);
        return refuse(error, capacity, "settings: cannot save settings.json");
    }
    const bool ok = !live || In_BindingsTuningFromStore(live, requested, error, capacity);
    if (ok) notify_change_hook();
    return ok;
}

static struct {
    AssignView view;
    int ask, kind, player, answer;
    char id[ASSIGNVIEW_ID], pulse_id[ASSIGNVIEW_ID], error[96];
    int pulse_player;
    int in_match;
} assign_menu;

void In_NativeAssignNow(AssignView *view)
{
    pthread_mutex_lock(&native_lock);
    *view = assign_menu.view;
    pthread_mutex_unlock(&native_lock);
}

void In_NativeAssignAsk(int kind, const char *id, int player)
{
    pthread_mutex_lock(&native_lock);
    assign_menu.kind = kind;
    assign_menu.player = player;
    snprintf(assign_menu.id, sizeof assign_menu.id, "%s", id ? id : "");
    assign_menu.error[0] = 0;
    assign_menu.answer = N64C_ASK_PENDING;
    pthread_mutex_unlock(&native_lock);
}

int In_NativeAssignAnswer(char *error, size_t capacity)
{
    pthread_mutex_lock(&native_lock);
    const int answer = assign_menu.answer;
    if (error && capacity) snprintf(error, capacity, "%s", answer == N64C_ASK_REFUSED ? assign_menu.error : "");
    pthread_mutex_unlock(&native_lock);
    return answer;
}

void In_NativeAssignPulse(const char *id, int player)
{
    pthread_mutex_lock(&native_lock);
    snprintf(assign_menu.pulse_id, sizeof assign_menu.pulse_id, "%s", id ? id : "");
    assign_menu.pulse_player = player;
    pthread_mutex_unlock(&native_lock);
}

/* Window thread, under native_lock. The game says whether a match is on (menu_match_running: its session is in play,
 * the pause menu included). The roster is fixed from the start to the end of it (native_input_match_lock). */
static void assign_service(In_BindingMenu *menu)
{
    const int in_match = menu_match_running();
    if (in_match != assign_menu.in_match) native_input_match_lock(in_match);
    assign_menu.in_match = in_match;

    if (assign_menu.answer == N64C_ASK_PENDING) {
        bool ok;
        assign_menu.error[0] = 0;
        if (assign_menu.kind == ASSIGN_ASK_SET)
            ok = native_input_assign_set(assign_menu.id, assign_menu.player, assign_menu.error, sizeof assign_menu.error);
        else if (assign_menu.kind == ASSIGN_ASK_AUTO)
            ok = native_input_assign_auto(assign_menu.error, sizeof assign_menu.error);
        else if (assign_menu.kind == ASSIGN_ASK_PLUG)
            ok = native_input_assign_plug(assign_menu.id, assign_menu.player != 0, assign_menu.error,
                                        sizeof assign_menu.error);
        else if (assign_menu.kind == N64C_ASSIGN_ASK_DEFAULTS)
            ok = native_input_assign_defaults(assign_menu.id, assign_menu.error, sizeof assign_menu.error);
        else if (assign_menu.kind == N64C_ASSIGN_ASK_IDENTIFY)
            ok = native_input_identify(assign_menu.id) != 0;
        else if (assign_menu.kind == ASSIGN_ASK_REFRESH)
            ok = native_input_refresh_devices();
        else if (assign_menu.kind == N64C_ASSIGN_ASK_PLAYER_ON || assign_menu.kind == ASSIGN_ASK_PLAYER_OFF) {
            ok = native_input_assign_player_plug(assign_menu.player, assign_menu.kind == N64C_ASSIGN_ASK_PLAYER_ON,
                                               assign_menu.error, sizeof assign_menu.error);
        } else if (assign_menu.kind == N64C_ASSIGN_ASK_GIVE) {
            ok = native_input_assign_player_give(assign_menu.player, assign_menu.id, assign_menu.error,
                                               sizeof assign_menu.error);
        } else
            ok = false;
        /* An edit of the assignment changed the controls store (assign_request): it is staged as every other Options
         * change is, and the Options session keeps it on YES or puts it back on NO. Identify and refresh change nothing
         * kept. */
        const bool kept = assign_menu.kind == ASSIGN_ASK_SET || assign_menu.kind == ASSIGN_ASK_AUTO ||
                          assign_menu.kind == ASSIGN_ASK_PLUG || assign_menu.kind == N64C_ASSIGN_ASK_DEFAULTS ||
                          assign_menu.kind == N64C_ASSIGN_ASK_PLAYER_ON || assign_menu.kind == ASSIGN_ASK_PLAYER_OFF ||
                          assign_menu.kind == N64C_ASSIGN_ASK_GIVE;
        if (ok && kept && active(menu) && !Com_WriteConfig(menu->bindings->common, COM_CONFIG))
            ok = refuse(assign_menu.error, sizeof assign_menu.error, "settings: cannot save settings.json");
        if (!ok && !assign_menu.error[0])
            snprintf(assign_menu.error, sizeof assign_menu.error, "%s",
                     assign_menu.kind == N64C_ASSIGN_ASK_IDENTIFY ? "NO VIBRATION OR LIGHT" : "REFUSED");
        assign_menu.answer = ok ? ASK_APPLIED : N64C_ASK_REFUSED;
    }

    native_input_focus_heartbeat(assign_menu.pulse_id, assign_menu.pulse_player);

    NativeInputDevice devices[ASSIGNVIEW_ROWS];
    AssignView *view = &assign_menu.view;
    view->count = native_input_devices(devices, ASSIGNVIEW_ROWS);
    for (int i = 0; i < view->count; ++i) {
        snprintf(view->row[i].id, sizeof view->row[i].id, "%.*s", (int)sizeof view->row[i].id - 1, devices[i].id);
        snprintf(view->row[i].name, sizeof view->row[i].name, "%s", devices[i].name);
        view->row[i].player = devices[i].player;
        view->row[i].choices = devices[i].choices;
    }
    view->automatic = native_input_assign_is_auto();
    view->in_match = in_match;
    view->press = native_input_last_pad_serial();
    snprintf(view->focus, sizeof view->focus, "%s", native_input_last_pad());
}

/* The Options session (NativeSettings_Stage): the end the page posted (YES or a clean Go Back commits, NO discards) is
 * served at the end of the window thread's take. Each take says whether the settings differ from the saved ones. */
static struct {
    int end, answer;
    bool dirty;
    unsigned serial;
} settings_session;

void In_NativeSettingsStage(void) { NativeSettings_Stage(); }

static void settings_end(int end)
{
    pthread_mutex_lock(&native_lock);
    settings_session.end = end;
    settings_session.answer = N64C_ASK_PENDING;
    pthread_mutex_unlock(&native_lock);
}

void In_NativeSettingsCommit(void) { settings_end(SETTINGS_COMMIT); }

void In_NativeSettingsDiscard(void) { settings_end(SETTINGS_DISCARD); }

int In_NativeSettingsAnswer(void)
{
    pthread_mutex_lock(&native_lock);
    const int answer = settings_session.answer;
    pthread_mutex_unlock(&native_lock);
    return answer;
}

int In_NativeSettingsDirty(unsigned *serial)
{
    pthread_mutex_lock(&native_lock);
    const int dirty = settings_session.dirty;
    if (serial) *serial = settings_session.serial;
    pthread_mutex_unlock(&native_lock);
    return dirty;
}

/* The assignment the store keeps, laid onto the inputs connected now: each one plays for the player the store names. */
static void assign_follow(const N64cControlSettings *store)
{
    char error[96];
    if (store->auto_assign) {
        if (!native_input_assign_is_auto()) (void)native_input_assign_auto(error, sizeof error);
        return;
    }
    NativeInputDevice devices[ASSIGNVIEW_ROWS];
    const int count = native_input_devices(devices, ASSIGNVIEW_ROWS);
    for (int i = 0; i < count; ++i) {
        int player = !strcmp(devices[i].id, "kbm") ? store->kbm_player : N64C_CTL_UNSET;
        for (int p = 0; p < store->pad_count; ++p)
            if (!strcmp(store->pads[p].id, devices[i].id)) player = store->pads[p].player;
        if (player != N64C_CTL_UNSET && player != devices[i].player)
            (void)native_input_assign_set(devices[i].id, player, error, sizeof error);
    }
}

/* NO: the settings go back to the saved ones, and what the running game holds of them follows. The options host loads
 * and applies the options the cvars give (with the Pak and mod choices read from them), the bindings table and its
 * tuning are read again and the assignment is laid again. Each of these saves as it always does, staged. The session
 * then ends with the settings as saved and nothing written. */
static bool settings_discard(In_BindingMenu *menu)
{
    Com_Context *common = menu->bindings->common;
    if (!NativeSettings_Restore(common)) {
        NativeSettings_Discard(common);
        return true;
    }
    N64cControlSettings store;
    NativeControls_Get(&store);
    bool ok = options_reload();
    NativeBinds *loaded = malloc(sizeof *loaded);
    char error[96];
    if (loaded && In_BindingMenuLoad(menu, loaded)) {
        ok = native_commit(loaded, error, sizeof error) && ok;
        ok = In_BindingsTuningFromStore(native_input_binds(), &store, error, sizeof error) && ok;
    } else {
        ok = false;
    }
    free(loaded);
    assign_follow(&store);
    /* The bindings Game Bindings staged are the saved ones again: nothing is left for In_BindingsFlush to write. */
    menu->bindings->unsaved = false;
    NativeSettings_Discard(common);
    notify_change_hook();
    return ok;
}

unsigned native_menu_take(MwuiOptions *now)
{
    In_BindingMenu *menu = native_menu;
    /* A session that has just started keeps the saved settings before any change of this take is served. */
    if (active(menu)) NativeSettings_Keep(menu->bindings->common);
    unsigned effective = (menu_take)(now);
    /* The original frame runs the guest to idle before this window callback.
     * Keep the mailbox coherent even if a reader checks it concurrently. */
    pthread_mutex_lock(&native_lock);
    if (menu) {
        editor_filter_update(menu);
        native_capture_take(menu);
    }
    if (native.answer == N64C_ASK_PENDING) {
        bool kept = native_apply(menu, &native.edit, native.request_error, sizeof native.request_error);
        native.answer = kept ? ASK_APPLIED : N64C_ASK_REFUSED;
    }
    if (controls_menu.answer == N64C_ASK_PENDING) {
        bool kept = controls_settings_apply(menu, &controls_menu.requested, controls_menu.error,
                                            sizeof controls_menu.error);
        controls_menu.answer = kept ? ASK_APPLIED : N64C_ASK_REFUSED;
    }
    native_input_configure_pulse_player(controls_menu.pulse_player);
    native.binds = *native_input_binds();
    assign_service(menu);
    /* Last: the end comes after every request the page posted before it, so their changes are in the one save. A
     * commit first hands the session the bindings Game Bindings staged (In_BindingsFlush), so they are in that save. */
    if (settings_session.answer == N64C_ASK_PENDING) {
        bool ok = true;
        if (active(menu) && settings_session.end == SETTINGS_DISCARD)
            ok = settings_discard(menu);
        else if (active(menu))
            ok = In_BindingsFlush(menu->bindings, NULL, 0) && NativeSettings_Commit(menu->bindings->common);
        settings_session.answer = ok ? ASK_APPLIED : N64C_ASK_REFUSED;
    }
    settings_session.dirty = active(menu) && NativeSettings_Dirty(menu->bindings->common);
    settings_session.serial++;
    pthread_mutex_unlock(&native_lock);
    return effective;
}
