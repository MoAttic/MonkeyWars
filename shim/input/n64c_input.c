/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Original native SDL3 adapter, using only SDL's public device API. This is the shared core: devices, assignment, the
 * binds host, rebinding, rumble, name entry and the pad table the guest reads. The sampling and the event handling of an
 * edition are n64c_input_native.c and n64c_input_oracle.c, joined to this file by n64c_input_edition.h. */
#ifdef N64C_INPUT_SDL3
#include "n64c_input.h"
#include "n64c_input_edition.h"
#include "n64c_input_rig.h"
#include "ui/n64c_prompt.h"
#include "../debug/n64c_tas.h"
#include "ui/n64c_cursor.h"
#include "ui/n64c_menu.h"
#include "ui/n64c_menu_pointer.h"
#include "ui/n64c_name_entry.h"
#include "n64c_touch.h"
#include <limits.h>
#include <pthread.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { LOOK_CAPTURE_PIXELS = 24 };
N64cInputCore n64c_in = {.snapshot_mutex = PTHREAD_MUTEX_INITIALIZER};
/* TEST VIBRATION (design revision 2, section 5): 300 ms of rumble and 600 ms of light, counted in input frames at 60 a
 * second so no timer thread runs. Periodic configure pulse repeats every 90 frames (1.5 s) with a 150 ms rumble and
 * 300 ms LED blink while a player is being configured. */
enum {
    IDENTIFY_RUMBLE_MS = 300, IDENTIFY_FRAMES = 36, IDENTIFY_HALF = 18,
    PULSE_PERIOD_FRAMES = 90, PULSE_RUMBLE_MS = 150, PULSE_LED_FRAMES = 18, PULSE_LED_HALF = 9
};
static int pulse_player;                       /* 0 = off, 1..4 = player currently selected on a control configuration page */
static int pulse_countdown;                    /* input frames until the next periodic pulse */
static char heartbeat_id[N64C_ASSIGN_ID_MAX];  /* the pad Select Players identifies, or "" when off */
static int heartbeat_player;                   /* the player whose cadence it beats (1..4) */
static int heartbeat_frame;                    /* input frame inside the cadence period */
static bool heartbeat_active;                  /* true once the identified pad has emitted a beat */
static N64cAssignStore assign_kept; /* the choices between a stop and the next start */
static int assign_ready;
static bool keyboard_seen, mouse_seen; /* Event-only devices can leave independently. */
static char last_pad[N64C_ASSIGN_ID_MAX];
static unsigned last_pad_serial; /* counts the pad button presses, so a repeat on the same pad is seen */
static N64cInputEventHook input_event_hook;
static void notify_input_event(const char *step_event)
{
    if (input_event_hook) input_event_hook(step_event);
}
void n64c_input_set_event_hook(N64cInputEventHook hook) { input_event_hook = hook; }
static const char *gamepad_type_label(SDL_GamepadType type)
{
    switch (type) {
    case SDL_GAMEPAD_TYPE_STANDARD: return "Standard";
    case SDL_GAMEPAD_TYPE_XBOX360: return "Xbox 360";
    case SDL_GAMEPAD_TYPE_XBOXONE: return "Xbox One";
    case SDL_GAMEPAD_TYPE_PS3: return "PS3";
    case SDL_GAMEPAD_TYPE_PS4: return "PS4";
    case SDL_GAMEPAD_TYPE_PS5: return "PS5";
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: return "Switch Pro";
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT: return "Joy-Con L";
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT: return "Joy-Con R";
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return "Joy-Con Pair";
    default: return "Gamepad";
    }
}
static const char *input_family_label(N64cInputFamily family)
{
    switch (family) {
    case N64C_INPUT_FAMILY_KBM: return "KBM";
    case N64C_INPUT_FAMILY_XBOX: return "Xbox";
    case N64C_INPUT_FAMILY_PS4: return "PlayStation";
    case N64C_INPUT_FAMILY_SWITCH: return "Nintendo";
    default: return "N64";
    }
}
static SDL_Haptic *haptics[N64C_PLAYERS];
static SDL_Gamepad *rumble_pads[N64C_PLAYERS]; /* SDL3 gamepad rumble fallback when SDL_Haptic is absent */
static pthread_mutex_t haptic_mutex = PTHREAD_MUTEX_INITIALIZER;
static bool haptic_subsystem;
static float rumble_strength[N64C_PLAYERS] = {1.0f, 1.0f, 1.0f, 1.0f}; /* 0 is off, protected by haptic_mutex */
static int rumble_active[N64C_PLAYERS];
static Uint16 rumble_last_mag[N64C_PLAYERS];
static Uint64 rumble_last_ns[N64C_PLAYERS];
enum { RUMBLE_LEVEL_DURATION_MS = 300u, RUMBLE_MOTOR_DURATION_MS = 500u, RUMBLE_DELTA_MIN = 3277 };
static const Uint64 RUMBLE_KEEPALIVE_NS = 100000000ULL; /* 100 ms */
static bool pad_can(SDL_Gamepad *pad, const char *capability);
/* Handles are opened/closed by the window owner; guest motor calls share this lock. */
int n64c_input_rumble_present(int port)
{
    if (port < 0 || port >= N64C_PLAYERS) return 0;
    pthread_mutex_lock(&haptic_mutex);
    int present = haptics[port] != NULL || rumble_pads[port] != NULL;
    pthread_mutex_unlock(&haptic_mutex);
    return present;
}
int n64c_input_rumble(int port, int on)
{
    if (port < 0 || port >= N64C_PLAYERS) return 0;
    pthread_mutex_lock(&haptic_mutex);
    SDL_Haptic *haptic = haptics[port];
    SDL_Gamepad *rpad = rumble_pads[port];
    int ok = 1;
    if (haptic) {
        ok = (on && rumble_strength[port] <= 0.0f) ||
             (on ? SDL_PlayHapticRumble(haptic, rumble_strength[port], RUMBLE_MOTOR_DURATION_MS)
                 : SDL_StopHapticRumble(haptic));
        rumble_active[port] = (on && rumble_strength[port] > 0.0f) ? 1 : 0;
        rumble_last_mag[port] = rumble_active[port] ? (Uint16)(rumble_strength[port] * 65535.0f + 0.5f) : 0;
        rumble_last_ns[port] = rumble_active[port] ? SDL_GetTicksNS() : 0;
    } else if (rpad) {
        if (on && rumble_strength[port] <= 0.0f) {
            ok = 1;
            rumble_active[port] = 0;
            rumble_last_mag[port] = 0;
            rumble_last_ns[port] = 0;
        } else if (on) {
            float scaled = rumble_strength[port] * 65535.0f;
            if (scaled < 0.0f) scaled = 0.0f;
            if (scaled > 65535.0f) scaled = 65535.0f;
            Uint16 mag = (Uint16)(scaled + 0.5f);
            ok = SDL_RumbleGamepad(rpad, mag, mag, RUMBLE_MOTOR_DURATION_MS) ? 1 : 0;
            rumble_active[port] = 1;
            rumble_last_mag[port] = mag;
            rumble_last_ns[port] = SDL_GetTicksNS();
        } else {
            ok = SDL_RumbleGamepad(rpad, 0, 0, 0) ? 1 : 0;
            rumble_active[port] = 0;
            rumble_last_mag[port] = 0;
            rumble_last_ns[port] = 0;
        }
    }
    pthread_mutex_unlock(&haptic_mutex);
    return ok;
}
int n64c_input_rumble_level(int port, float level)
{
    if (port < 0 || port >= N64C_PLAYERS) return 0;
    if (!(level > 0.0f)) level = 0.0f;
    else if (level > 1.0f) level = 1.0f;
    pthread_mutex_lock(&haptic_mutex);
    SDL_Haptic *haptic = haptics[port];
    SDL_Gamepad *rpad = rumble_pads[port];
    int ok = 1;
    if (haptic || rpad) {
        float scaled = level * rumble_strength[port];
        if (scaled <= 0.001f) {
            if (rumble_active[port]) {
                if (haptic) ok = SDL_StopHapticRumble(haptic) ? 1 : 0;
                else ok = SDL_RumbleGamepad(rpad, 0, 0, 0) ? 1 : 0;
                rumble_active[port] = 0;
                rumble_last_mag[port] = 0;
                rumble_last_ns[port] = 0;
            }
        } else {
            if (scaled > 1.0f) scaled = 1.0f;
            Uint16 mag = (Uint16)(scaled * 65535.0f + 0.5f);
            Uint64 now = SDL_GetTicksNS();
            int diff = (int)mag - (int)rumble_last_mag[port];
            if (diff < 0) diff = -diff;
            if (!rumble_active[port] || diff >= RUMBLE_DELTA_MIN ||
                (now - rumble_last_ns[port]) >= RUMBLE_KEEPALIVE_NS) {
                if (haptic) ok = SDL_PlayHapticRumble(haptic, scaled, RUMBLE_LEVEL_DURATION_MS) ? 1 : 0;
                else ok = SDL_RumbleGamepad(rpad, mag, mag, RUMBLE_LEVEL_DURATION_MS) ? 1 : 0;
                rumble_active[port] = 1;
                rumble_last_mag[port] = mag;
                rumble_last_ns[port] = now;
            }
        }
    }
    pthread_mutex_unlock(&haptic_mutex);
    return ok;
}
/* One pad's vibration strength, 0 for off. Turning it off stops a motor that is running. */
void n64c_input_set_rumble_strength(int port, float strength)
{
    pthread_mutex_lock(&haptic_mutex);
    if (rumble_strength[port] > 0.0f && strength <= 0.0f) {
        if (haptics[port]) SDL_StopHapticRumble(haptics[port]);
        else if (rumble_pads[port]) (void)SDL_RumbleGamepad(rumble_pads[port], 0, 0, 0);
        rumble_active[port] = 0;
        rumble_last_mag[port] = 0;
        rumble_last_ns[port] = 0;
    }
    rumble_strength[port] = strength;
    pthread_mutex_unlock(&haptic_mutex);
}
static int binds_ready;
static N64cBinds committed; /* the table the host last accepted (or loaded); a refused edit goes back to it */
typedef struct {
    void *context;
    N64cInputLoadFn load;
    N64cInputRequestFn request;
} ControlsHost;
static ControlsHost host; /* the bound controls host; request == NULL: none */
static pthread_mutex_t host_mutex = PTHREAD_MUTEX_INITIALIZER;
typedef struct {
    void *context;
    N64cInputAssignLoadFn load;
    N64cInputAssignRequestFn request;
} AssignHost;
static AssignHost assign_host; /* request == NULL: none */
static OSContPad snapshot[N64C_PLAYERS];
static u16 pending_buttons[N64C_PLAYERS];
static u16 sampled_buttons[N64C_PLAYERS];
static N64cKeyboardSourceFn keyboard_source;

void n64c_input_keyboard_source(N64cKeyboardSourceFn source) { keyboard_source = source; }

void n64c_input_refresh_keyboard_tuning(void)
{
    n64c_keyboard_defaults(&n64c_in.keyboard_tuning);
    n64c_in.keyboard_tuning.walk_mode = n64c_in.binds.walk_toggle ? N64C_WALK_TOGGLE : N64C_WALK_HOLD;
    N64cKeyboardTuning from_host;
    if (keyboard_source) keyboard_source(&from_host);
    else if (!n64c_input_ed_keyboard_default(&from_host)) return;
    if (n64c_keyboard_valid(&from_host)) n64c_in.keyboard_tuning = from_host;
}

/* Integer rescaling preserves zero and both full-scale endpoints exactly. */
int n64c_input_axis(int raw, int deadzone)
{
    if (deadzone < 0 || deadzone >= 32767) return 0;
    if (raw < -32768) raw = -32768;
    if (raw > 32767) raw = 32767;
    int magnitude = raw < 0 ? -raw : raw;
    if (magnitude <= deadzone) return 0;
    int value = (magnitude - deadzone) * 80 / ((raw < 0 ? 32768 : 32767) - deadzone);
    return raw < 0 ? -value : value;
}
unsigned n64c_action_button(int action)
{
    static const unsigned bits[N64C_ACT_COUNT] = {
        N64C_PAD_A, N64C_PAD_B, N64C_PAD_Z, N64C_PAD_L, N64C_PAD_R, N64C_PAD_START,
        N64C_PAD_CUP, N64C_PAD_CDOWN, N64C_PAD_CLEFT, N64C_PAD_CRIGHT,
        N64C_PAD_UP, N64C_PAD_DOWN, N64C_PAD_LEFT, N64C_PAD_RIGHT, 0, 0, 0, 0,
    };
    if (action < 0) return 0;
    return action < N64C_ACT_COUNT ? bits[action] : n64c_input_ed_menu_button(action);
}
N64cBinds *n64c_input_binds(void)
{
    if (!binds_ready) { n64c_binds_defaults(&n64c_in.binds); committed = n64c_in.binds; binds_ready = 1; }
    return &n64c_in.binds;
}
void n64c_input_touch_edit(int editing)
{
    if (editing == n64c_touch_editing()) return;
    n64c_touch_set_editing(editing);
}
bool n64c_input_host_bind(void *context, N64cInputLoadFn load, N64cInputRequestFn request)
{
    if (!load || !request) return false;
    pthread_mutex_lock(&host_mutex);
    const bool vacant = host.request == NULL;
    if (vacant) host = (ControlsHost){context, load, request};
    pthread_mutex_unlock(&host_mutex);
    return vacant;
}
void n64c_input_host_unbind(void)
{
    pthread_mutex_lock(&host_mutex);
    memset(&host, 0, sizeof host);
    pthread_mutex_unlock(&host_mutex);
}
bool n64c_input_binds_commit(char *error, size_t capacity)
{
    N64cBinds *live = n64c_input_binds();
    pthread_mutex_lock(&host_mutex);
    const ControlsHost h = host;
    pthread_mutex_unlock(&host_mutex);
    const N64cBinds requested = *live;
    if (error && capacity) error[0] = 0;
    char reason[160] = "";
    bool ok = false;
    if (!h.request) snprintf(reason, sizeof reason, "no controls host is registered");
    else ok = h.request(h.context, &requested, reason, sizeof reason);
    if (ok) {
        committed = requested;
        return true;
    }
    *live = committed; /* the host kept nothing: the table is the last one it accepted */
    if (error && capacity) snprintf(error, capacity, "%s", reason[0] ? reason : "the host refused the controls");
    return false;
}
bool n64c_input_binds_reset(int player, char *error, size_t capacity)
{
    N64cBinds *b = n64c_input_binds();
    for (int p = 0; p < N64C_PLAYERS; ++p)
        if (player < 0 || player == p) n64c_binds_player_defaults(b, p);
    return n64c_input_binds_commit(error, capacity);
}
static void load_config(void)
{
    N64cBinds *b = n64c_input_binds();
    pthread_mutex_lock(&host_mutex);
    const ControlsHost h = host;
    pthread_mutex_unlock(&host_mutex);
    if (!h.load) return;
    N64cBinds work = *b;
    if (h.load(h.context, &work)) *b = committed = work;
}
bool n64c_input_assign_bind(void *context, N64cInputAssignLoadFn load, N64cInputAssignRequestFn request)
{
    if (!load || !request) return false;
    pthread_mutex_lock(&host_mutex);
    const bool vacant = assign_host.request == NULL;
    if (vacant) assign_host = (AssignHost){context, load, request};
    pthread_mutex_unlock(&host_mutex);
    return vacant;
}
void n64c_input_assign_unbind(void)
{
    pthread_mutex_lock(&host_mutex);
    memset(&assign_host, 0, sizeof assign_host);
    pthread_mutex_unlock(&host_mutex);
}
/* The one place the adapter says whether a keyboard or a mouse is present. The assignment lists the keyboard and mouse
 * only when it is. On headless Wayland compositors SDL_HasKeyboard and SDL_HasMouse can stay false even while real
 * keyboard or mouse events arrive, so observing a real event also marks them present for the session. On mobile, virtual
 * keyboards and platform stubs can report SDL_HasKeyboard or SDL_HasMouse without physical hardware, so KBM only counts
 * as present once a real physical keyboard or mouse event is observed. */
static void report_kbm_present(void)
{
    const bool present = keyboard_seen || mouse_seen ||
                         (!n64c_menu_is_mobile() && (SDL_HasKeyboard() || SDL_HasMouse()));
    n64c_assign_set_kbm_present(&n64c_in.assign, present);
}
/* The stored choices are in force for the devices that connect after this. */
static void load_assign(void)
{
    if (assign_ready) n64c_assign_import(&n64c_in.assign, &assign_kept);
    else n64c_assign_init(&n64c_in.assign);
    assign_ready = 1;
    report_kbm_present();
    pthread_mutex_lock(&host_mutex);
    const AssignHost h = assign_host;
    pthread_mutex_unlock(&host_mutex);
    if (!h.load) return;
    N64cAssignStore store;
    n64c_assign_export(&n64c_in.assign, &store);
    if (h.load(h.context, &store)) {
        n64c_assign_import(&n64c_in.assign, &store);
        report_kbm_present();
    }
}
void n64c_input_publish(int port, OSContPad pad, int is_present, bool accept_presses)
{
    pthread_mutex_lock(&n64c_in.snapshot_mutex);
    /* Preserve a press until the game commits a sample containing it. */
    if (accept_presses)
        pending_buttons[port] |= pad.button & ~snapshot[port].button;
    else {
        pending_buttons[port] = 0;
        sampled_buttons[port] = 0;
    }
    snapshot[port] = pad;
    n64c_input_ed_stamp_snapshot(port);
    if (is_present >= 0) n64c_in.present[port] = is_present;
    pthread_mutex_unlock(&n64c_in.snapshot_mutex);
}
int n64c_input_port_present(int port)
{
    if (port < 0 || port >= N64C_PLAYERS) return 0;
    pthread_mutex_lock(&n64c_in.snapshot_mutex);
    int value = n64c_in.present[port];
    pthread_mutex_unlock(&n64c_in.snapshot_mutex);
    return value;
}
/* The guest sees a plug or unplug at its next read, not a frame later. */
void n64c_input_refresh_presence(void)
{
    pthread_mutex_lock(&n64c_in.snapshot_mutex);
    for (int p = 0; p < N64C_PLAYERS; ++p) n64c_in.present[p] = n64c_assign_port_present(&n64c_in.assign, p);
    n64c_input_rig_log_ports(n64c_in.present, n64c_in.pads, N64C_PLAYERS);
    pthread_mutex_unlock(&n64c_in.snapshot_mutex);
}
static int port_present(int channel, void *user)
{
    (void)user;
    return n64c_input_port_present(channel);
}
static void read_pad(int channel, OSContPad *pad, void *user)
{
    (void)user;
    *pad = (OSContPad){0};
    if (channel < 0 || channel >= N64C_PLAYERS) { pad->errno_ = CONT_ERR_NO_CONTROLLER; return; }
    pthread_mutex_lock(&n64c_in.snapshot_mutex);
    if (n64c_input_ed_snapshot_stale(channel)) {
        if (!n64c_in.present[channel]) pad->errno_ = CONT_ERR_NO_CONTROLLER;
        pthread_mutex_unlock(&n64c_in.snapshot_mutex);
        return;
    }
    *pad = snapshot[channel];
    sampled_buttons[channel] = pending_buttons[channel];
    pad->button |= sampled_buttons[channel];
    if (!n64c_in.present[channel]) pad->errno_ = CONT_ERR_NO_CONTROLLER;
    pthread_mutex_unlock(&n64c_in.snapshot_mutex);
}

void n64c_input_consume_buttons(int port, u16 buttons)
{
    if (port < 0 || port >= N64C_PLAYERS) return;
    pthread_mutex_lock(&n64c_in.snapshot_mutex);
    const u16 consumed = buttons & sampled_buttons[port];
    pending_buttons[port] &= ~consumed;
    sampled_buttons[port] &= ~consumed;
    pthread_mutex_unlock(&n64c_in.snapshot_mutex);
}
const char *n64c_input_pad_name(int port)
{
    return port >= 0 && port < N64C_PLAYERS && n64c_in.pads[port] ? SDL_GetGamepadName(n64c_in.pads[port]) : NULL;
}
static int sdl_gamepad_type_to_n64c(SDL_GamepadType type)
{
    switch (type) {
    case SDL_GAMEPAD_TYPE_STANDARD: return N64C_GPAD_TYPE_STANDARD;
    case SDL_GAMEPAD_TYPE_XBOX360: return N64C_GPAD_TYPE_XBOX360;
    case SDL_GAMEPAD_TYPE_XBOXONE: return N64C_GPAD_TYPE_XBOXONE;
    case SDL_GAMEPAD_TYPE_PS3: return N64C_GPAD_TYPE_PS3;
    case SDL_GAMEPAD_TYPE_PS4: return N64C_GPAD_TYPE_PS4;
    case SDL_GAMEPAD_TYPE_PS5: return N64C_GPAD_TYPE_PS5;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: return N64C_GPAD_TYPE_NINTENDO_SWITCH_PRO;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT: return N64C_GPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT: return N64C_GPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return N64C_GPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR;
    default: return N64C_GPAD_TYPE_UNKNOWN;
    }
}
/* The port stops reading its pad. The pad itself stays open as a device of the table. */
static void drop_pad(int port)
{
    memset(&n64c_in.walk[port], 0, sizeof n64c_in.walk[port]);
    n64c_input_ed_pad_dropped(port);
    pthread_mutex_lock(&haptic_mutex);
    if (haptics[port]) {
        SDL_StopHapticRumble(haptics[port]);
        haptics[port] = NULL;
    }
    if (rumble_pads[port]) {
        (void)SDL_RumbleGamepad(rumble_pads[port], 0, 0, 0);
        rumble_pads[port] = NULL;
    }
    rumble_active[port] = 0;
    rumble_last_mag[port] = 0;
    rumble_last_ns[port] = 0;
    pthread_mutex_unlock(&haptic_mutex);
    n64c_in.pads[port] = NULL;
    n64c_input_set_player_family(port, N64C_INPUT_FAMILY_N64);
}
/* Each port reads the pad the table says plays it. A port whose pad changed starts clean. */
static void bind_ports(void)
{
    const int kbm_port = n64c_in.assign.dev[0].connected ? n64c_assign_kbm_port(&n64c_in.assign) : -1;
    for (int port = 0; port < N64C_PLAYERS; ++port) {
        const int device = n64c_assign_pad_for_port(&n64c_in.assign, port);
        SDL_Gamepad *wanted = device >= 0 ? n64c_in.pad_devices[device].pad : NULL;
        const N64cInputFamily fam = (device >= 0 && wanted) ? n64c_in.pad_devices[device].family
                                  : (kbm_port == port)      ? N64C_INPUT_FAMILY_KBM
                                                            : N64C_INPUT_FAMILY_N64;
        if (n64c_in.pads[port] != wanted) {
            if (n64c_in.pads[port]) {
                drop_pad(port);
                memset(n64c_in.pad_pressed[port], 0, sizeof n64c_in.pad_pressed[port]);
                n64c_input_publish(port, (OSContPad){0}, -1, false);
            }
            if (wanted) {
                n64c_in.pads[port] = wanted;
                n64c_input_ed_pad_bound(port, n64c_in.pad_devices[device].aliased_triggers,
                                        n64c_in.pad_devices[device].nintendo_confirm);
                pthread_mutex_lock(&haptic_mutex);
                haptics[port] = n64c_in.pad_devices[device].haptic;
                rumble_pads[port] =
                    (!n64c_in.pad_devices[device].haptic && pad_can(wanted, SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN)) ? wanted
                                                                                                          : NULL;
                pthread_mutex_unlock(&haptic_mutex);
            }
        }
        n64c_input_set_player_family(port, fam);
    }
}
/* Keep each port's gamepad slots. Only the keyboard owner's table gets keyboard and mouse slots. */
void n64c_input_route_kbm(N64cPlayerBinds *out, const N64cPlayerBinds *kbm)
{
    for (int action = 0; action < N64C_ALL_ACT_COUNT; ++action)
        for (int slot = 0; slot < N64C_SLOT_COUNT; ++slot) {
            if (n64c_bind_slot_device(slot) == N64C_DEV_GAMEPAD) continue;
            out->slot[action][slot] = kbm ? kbm->slot[action][slot] : (N64cBind){0};
        }
}

static void close_device(int device)
{
    PadDevice *d = &n64c_in.pad_devices[device];
    if (d->haptic) {
        pthread_mutex_lock(&haptic_mutex);
        for (int port = 0; port < N64C_PLAYERS; ++port)
            if (haptics[port] == d->haptic) haptics[port] = NULL;
        SDL_StopHapticRumble(d->haptic);
        pthread_mutex_unlock(&haptic_mutex);
        SDL_CloseHaptic(d->haptic);
    }
    if (d->pad) {
        for (int port = 0; port < N64C_PLAYERS; ++port)
            if (n64c_in.pads[port] == d->pad) {
                drop_pad(port);
                memset(n64c_in.pad_pressed[port], 0, sizeof n64c_in.pad_pressed[port]);
                n64c_input_publish(port, (OSContPad){0}, -1, false);
            }
        SDL_CloseGamepad(d->pad);
    }
    *d = (PadDevice){0};
}
/* A pad that left: its entry stays for the replug, its player's port reads absent. */
static void remove_pad(int device)
{
    if (device <= 0) return;
    const char *id = n64c_in.assign.dev[device].id;
    char pad_name[64] = "Gamepad";
    if (n64c_in.pad_devices[device].pad) {
        const char *n = SDL_GetGamepadName(n64c_in.pad_devices[device].pad);
        if (n && n[0]) snprintf(pad_name, sizeof pad_name, "%s", n);
    }
    if (!strcmp(last_pad, id)) last_pad[0] = 0;
    close_device(device);
    n64c_assign_disconnect(&n64c_in.assign, id);
    char msg[128];
    snprintf(msg, sizeof msg, "Gamepad disconnected: %s", pad_name);
    notify_input_event(msg);
}
int n64c_input_device_of_instance(SDL_JoystickID instance)
{
    for (int i = 1; i < N64C_ASSIGN_DEVICES; ++i)
        if (n64c_in.pad_devices[i].pad && n64c_in.pad_devices[i].instance == instance) return i;
    return -1;
}
static void refresh_standing(void);
static void open_pad(SDL_JoystickID instance)
{
    if (n64c_input_device_of_instance(instance) >= 0) return;
    SDL_Gamepad *pad = SDL_OpenGamepad(instance);
    if (!pad) return;
    char guid[48] = "", id[N64C_ASSIGN_ID_MAX];
    SDL_GUIDToString(SDL_GetJoystickGUIDForID(instance), guid, sizeof guid);
    n64c_assign_pad_id(&n64c_in.assign, guid, id, sizeof id);
    const int device = n64c_assign_connect(&n64c_in.assign, id);
    if (device <= 0) { /* the table is full of pads that are connected */
        SDL_CloseGamepad(pad);
        return;
    }
    PadDevice *d = &n64c_in.pad_devices[device];
    *d = (PadDevice){.instance = instance, .pad = pad, .shown_owner = -1};
    d->nintendo_confirm = SDL_GetGamepadButtonLabel(pad, SDL_GAMEPAD_BUTTON_EAST) == SDL_GAMEPAD_BUTTON_LABEL_A;
    d->family = n64c_input_family_detect(sdl_gamepad_type_to_n64c(SDL_GetGamepadType(pad)),
                                         SDL_GetGamepadVendor(pad), SDL_GetGamepadProduct(pad),
                                         d->nintendo_confirm ? 1 : 0);
    n64c_input_ed_pad_opened(d, id, n64c_in.assign.dev[device].owner);
    if (haptic_subsystem) {
        SDL_Joystick *joystick = SDL_GetGamepadJoystick(pad);
        SDL_Haptic *haptic = SDL_IsJoystickHaptic(joystick) ? SDL_OpenHapticFromJoystick(joystick) : NULL;
        if (haptic && (!SDL_HapticRumbleSupported(haptic) || !SDL_InitHapticRumble(haptic))) {
            SDL_CloseHaptic(haptic);
            haptic = NULL;
        }
        d->haptic = haptic;
    }
    refresh_standing();
    {
        const char *name = SDL_GetGamepadName(pad);
        const Uint16 vid = SDL_GetGamepadVendor(pad);
        const Uint16 pid = SDL_GetGamepadProduct(pad);
        const int owner = n64c_in.assign.dev[device].owner;
        char msg[128];
        if (vid || pid)
            snprintf(msg, sizeof msg, "Gamepad connected: %s (%s%d, %s, %04x:%04x)",
                     (name && name[0]) ? name : "Gamepad", owner > 0 ? "P" : "unassigned ",
                     owner > 0 ? owner : 0, gamepad_type_label(SDL_GetGamepadType(pad)),
                     (unsigned)vid, (unsigned)pid);
        else
            snprintf(msg, sizeof msg, "Gamepad connected: %s (%s%d, %s)",
                     (name && name[0]) ? name : "Gamepad", owner > 0 ? "P" : "unassigned ",
                     owner > 0 ? owner : 0, gamepad_type_label(SDL_GetGamepadType(pad)));
        notify_input_event(msg);
    }
}
/* Every connected pad is a device. The table decides which player it plays for (n64c_assign.h). */
static void discover(void)
{
    int count = 0;
    report_kbm_present();
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    for (int i = 0; ids && i < count; ++i) open_pad(ids[i]);
    SDL_free(ids);
    bind_ports();
    refresh_standing();
    notify_input_event(NULL);
}
/* ---- the pad's light and rumble, one generic route through SDL (design revision 2, section 5) ---- */
static bool pad_can(SDL_Gamepad *pad, const char *capability)
{
    const SDL_PropertiesID properties = SDL_GetGamepadProperties(pad);
    return properties && SDL_GetBooleanProperty(properties, capability, false);
}
/* The one path of a pad that left, whether SDL sent the event or the frame found it gone (a removed event is dropped when
 * the queue is drained on a focus loss): the devices are checked against SDL, and when one went, its port closes up and a
 * spare pad that is plugged in takes the place. */
static void reconcile_pads(void)
{
    int removed = 0;
    for (int i = 1; i < N64C_ASSIGN_DEVICES; ++i)
        if (n64c_in.pad_devices[i].pad && !SDL_GamepadConnected(n64c_in.pad_devices[i].pad)) {
            remove_pad(i);
            ++removed;
        }
    bind_ports();
    if (removed) {
        discover();
        n64c_input_refresh_presence();
    }
}
/* The standing light: a pad that plays shows its player (index and, with a colour light, the PlayStation order blue, red,
 * green, pink). A pad that does not play shows no player and a dim white. */
static void pad_show_player(const PadDevice *d, int owner)
{
    static const Uint8 colour[N64C_PLAYERS][3] = {{0, 0, 255}, {255, 0, 0}, {0, 255, 0}, {255, 64, 160}};
    if (pad_can(d->pad, SDL_PROP_GAMEPAD_CAP_PLAYER_LED_BOOLEAN)) SDL_SetGamepadPlayerIndex(d->pad, owner > 0 ? owner - 1 : -1);
    if (pad_can(d->pad, SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN)) {
        const Uint8 *c = owner > 0 ? colour[owner - 1] : (const Uint8[]){40, 40, 40};
        SDL_SetGamepadLED(d->pad, c[0], c[1], c[2]);
    }
}
/* Sets the standing light of every pad whose player changed since it was last shown. */
static void refresh_standing(void)
{
    for (int i = 1; assign_ready && i < N64C_ASSIGN_DEVICES; ++i) {
        PadDevice *d = &n64c_in.pad_devices[i];
        if (!d->pad || d->identify_frames > 0 || d->shown_owner == n64c_in.assign.dev[i].owner) continue;
        d->shown_owner = n64c_in.assign.dev[i].owner;
        pad_show_player(d, d->shown_owner);
    }
}
/* One input frame of TEST VIBRATION: a colour light shows gold until the count ends, a light of player lamps alone is dark
 * for the first half and lit for the second. The standing state returns at the end. */
static void identify_tick(void)
{
    for (int i = 1; assign_ready && i < N64C_ASSIGN_DEVICES; ++i) {
        PadDevice *d = &n64c_in.pad_devices[i];
        if (!d->pad || d->identify_frames <= 0) continue;
        --d->identify_frames;
        if (d->identify_frames == d->identify_half && !pad_can(d->pad, SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN) &&
            pad_can(d->pad, SDL_PROP_GAMEPAD_CAP_PLAYER_LED_BOOLEAN))
            SDL_SetGamepadPlayerIndex(d->pad, n64c_in.assign.dev[i].owner > 0 ? n64c_in.assign.dev[i].owner - 1 : -1);
        if (d->identify_frames == 0) {
            d->shown_owner = n64c_in.assign.dev[i].owner;
            pad_show_player(d, d->shown_owner);
        }
    }
}
static void pulse_tick(void)
{
    if (!assign_ready || pulse_player < 1 || pulse_player > N64C_PLAYERS) return;
    const int device = n64c_assign_pad_for_port(&n64c_in.assign, pulse_player - 1);
    if (device <= 0 || !n64c_in.assign.dev[device].connected || !n64c_in.pad_devices[device].pad) {
        pulse_countdown = 0;
        return;
    }
    if (pulse_countdown > 0) {
        --pulse_countdown;
        return;
    }
    PadDevice *d = &n64c_in.pad_devices[device];
    if (pad_can(d->pad, SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN))
        (void)SDL_RumbleGamepad(d->pad, 0xA000, 0xA000, PULSE_RUMBLE_MS);
    if (pad_can(d->pad, SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN)) {
        SDL_SetGamepadLED(d->pad, 255, 190, 32); /* menu gold blink */
        d->identify_frames = PULSE_LED_FRAMES;
        d->identify_half = PULSE_LED_HALF;
    } else if (pad_can(d->pad, SDL_PROP_GAMEPAD_CAP_PLAYER_LED_BOOLEAN)) {
        SDL_SetGamepadPlayerIndex(d->pad, -1);
        d->identify_frames = PULSE_LED_FRAMES;
        d->identify_half = PULSE_LED_HALF;
    }
    pulse_countdown = PULSE_PERIOD_FRAMES;
}
static void heartbeat_stop_device(int device)
{
    if (device <= 0 || device >= N64C_ASSIGN_DEVICES) return;
    PadDevice *d = &n64c_in.pad_devices[device];
    if (!d->pad) return;
    if (heartbeat_active && pad_can(d->pad, SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN))
        (void)SDL_RumbleGamepad(d->pad, 0, 0, 0);
    if (d->identify_frames > 0) {
        d->identify_frames = 0;
        d->shown_owner = n64c_in.assign.dev[device].owner;
        pad_show_player(d, d->shown_owner);
    }
}
static void heartbeat_tick(void)
{
    if (!assign_ready || !heartbeat_id[0]) return;
    const int device = n64c_assign_find(&n64c_in.assign, heartbeat_id);
    if (device <= 0 || !n64c_in.assign.dev[device].connected || !n64c_in.pad_devices[device].pad) {
        heartbeat_frame = 0;
        heartbeat_active = false;
        return;
    }
    const int frame = heartbeat_frame;
    heartbeat_frame = (heartbeat_frame + 1) % N64C_CADENCE_PERIOD_FRAMES;
    if (!n64c_input_cadence_beat(frame, heartbeat_player)) return;
    PadDevice *d = &n64c_in.pad_devices[device];
    if (pad_can(d->pad, SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN))
        (void)SDL_RumbleGamepad(d->pad, 0xA000, 0xA000, N64C_CADENCE_RUMBLE_MS);
    if (pad_can(d->pad, SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN)) {
        SDL_SetGamepadLED(d->pad, 255, 190, 32); /* menu gold blink, then the player's own colour */
        d->identify_frames = N64C_CADENCE_LED_FRAMES;
        d->identify_half = N64C_CADENCE_LED_FRAMES / 2;
    } else if (pad_can(d->pad, SDL_PROP_GAMEPAD_CAP_PLAYER_LED_BOOLEAN)) {
        SDL_SetGamepadPlayerIndex(d->pad, -1);
        d->identify_frames = N64C_CADENCE_LED_FRAMES;
        d->identify_half = N64C_CADENCE_LED_FRAMES / 2;
    }
    heartbeat_active = true;
}
int n64c_input_cadence_beat(int frame, int player)
{
    const int beats = player > 1 ? (player < N64C_PLAYERS ? player : N64C_PLAYERS) : 1;
    if (frame < 0 || frame >= N64C_CADENCE_PERIOD_FRAMES || frame % N64C_CADENCE_GAP_FRAMES) return 0;
    return frame / N64C_CADENCE_GAP_FRAMES < beats;
}
void n64c_input_pulse_reset(void)
{
    pulse_player = 0;
    pulse_countdown = 0;
    if (heartbeat_id[0] && assign_ready) {
        const int prev = n64c_assign_find(&n64c_in.assign, heartbeat_id);
        if (prev > 0) heartbeat_stop_device(prev);
    }
    heartbeat_id[0] = 0;
    heartbeat_player = 0;
    heartbeat_frame = 0;
    heartbeat_active = false;
}
void n64c_input_focus_heartbeat(const char *id, int player)
{
    const char *wanted = (id && id[0] && strcmp(id, N64C_ASSIGN_KBM) != 0) ? id : "";
    if (!strcmp(heartbeat_id, wanted) && (!wanted[0] || heartbeat_player == player)) return;
    if (heartbeat_id[0] && assign_ready) {
        const int prev = n64c_assign_find(&n64c_in.assign, heartbeat_id);
        if (prev > 0) heartbeat_stop_device(prev);
    }
    snprintf(heartbeat_id, sizeof heartbeat_id, "%s", wanted);
    heartbeat_player = wanted[0] ? player : 0;
    heartbeat_frame = 0;
    heartbeat_active = false;
}
bool n64c_input_refresh_devices(void)
{
    if (!assign_ready) return false;
    SDL_UpdateGamepads();
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    for (int i = 1; i < N64C_ASSIGN_DEVICES; ++i) {
        if (!n64c_in.pad_devices[i].pad) continue;
        bool found = false;
        for (int j = 0; ids && j < count; ++j) {
            if (ids[j] == n64c_in.pad_devices[i].instance) {
                found = true;
                break;
            }
        }
        if (!found || !SDL_GamepadConnected(n64c_in.pad_devices[i].pad)) remove_pad(i);
    }
    report_kbm_present();
    for (int j = 0; ids && j < count; ++j) open_pad(ids[j]);
    SDL_free(ids);
    bind_ports();
    refresh_standing();
    n64c_input_refresh_presence();
    return true;
}
void n64c_input_configure_pulse_player(int player)
{
    if (player < 1 || player > N64C_PLAYERS) player = 0;
    if (player == pulse_player) return;
    if (pulse_player > 0 && assign_ready) {
        const int prev = n64c_assign_pad_for_port(&n64c_in.assign, pulse_player - 1);
        if (prev > 0 && n64c_in.pad_devices[prev].pad && n64c_in.pad_devices[prev].identify_frames > 0) {
            n64c_in.pad_devices[prev].identify_frames = 0;
            n64c_in.pad_devices[prev].shown_owner = n64c_in.assign.dev[prev].owner;
            pad_show_player(&n64c_in.pad_devices[prev], n64c_in.pad_devices[prev].shown_owner);
        }
    }
    pulse_player = player;
    pulse_countdown = 0;
}
int n64c_input_identify(const char *id)
{
    if (!assign_ready || !id) return 0;
    const int device = n64c_assign_find(&n64c_in.assign, id);
    if (device <= 0 || !n64c_in.assign.dev[device].connected || !n64c_in.pad_devices[device].pad) return 0;
    PadDevice *d = &n64c_in.pad_devices[device];
    int asked = 0;
    if (pad_can(d->pad, SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN) &&
        SDL_RumbleGamepad(d->pad, 0xFFFF, 0xFFFF, IDENTIFY_RUMBLE_MS))
        asked = 1;
    if (pad_can(d->pad, SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN)) {
        SDL_SetGamepadLED(d->pad, 255, 190, 32); /* the menu's gold */
        asked = 1;
    } else if (pad_can(d->pad, SDL_PROP_GAMEPAD_CAP_PLAYER_LED_BOOLEAN)) {
        SDL_SetGamepadPlayerIndex(d->pad, -1);
        asked = 1;
    }
    if (asked) {
        d->identify_frames = IDENTIFY_FRAMES;
        d->identify_half = IDENTIFY_HALF;
    }
    return asked;
}
/* ---- the assign page's seam ---- */
static unsigned device_choices(const char *id)
{
    int offered[N64C_ASSIGN_PLAYERS];
    unsigned mask = 0;
    const int count = n64c_assign_choices(&n64c_in.assign, id, offered);
    for (int i = 0; i < count; ++i) mask |= 1u << (offered[i] - 1);
    return mask;
}
int n64c_input_devices(N64cInputDevice *out, int capacity)
{
    int count = 0;
    char raw[N64C_ASSIGN_DEVICES][64];
    if (!assign_ready || !out || capacity <= 0) return 0;
    if (n64c_in.assign.dev[0].connected) { /* listed only when SDL reports a keyboard or a mouse */
        snprintf(out[count].id, sizeof out[count].id, "%s", N64C_ASSIGN_KBM);
        snprintf(out[count].name, sizeof out[count].name, "KEYBOARD AND MOUSE");
        out[count].player = n64c_in.assign.dev[0].owner;
        out[count++].choices = device_choices(N64C_ASSIGN_KBM);
    }
    const int first_pad = count;
    for (long after = 0; count < capacity;) {
        int next = -1;
        for (int i = 1; i < N64C_ASSIGN_DEVICES; ++i)
            if (n64c_in.pad_devices[i].pad && n64c_in.assign.dev[i].connected && n64c_in.assign.dev[i].order > after &&
                (next < 0 || n64c_in.assign.dev[i].order < n64c_in.assign.dev[next].order))
                next = i;
        if (next < 0) break;
        after = n64c_in.assign.dev[next].order;
        const char *name = SDL_GetGamepadName(n64c_in.pad_devices[next].pad);
        if (!name || !*name) name = "GAMEPAD";
        /* Two pads with the same name: the second takes a 2 after its name, the third a 3, in connect order. */
        int same = 1;
        for (int earlier = 0; earlier < count - first_pad; ++earlier)
            if (!strcmp(raw[earlier], name)) ++same;
        snprintf(raw[count - first_pad], sizeof raw[0], "%s", name);
        snprintf(out[count].id, sizeof out[count].id, "%s", n64c_in.assign.dev[next].id);
        if (same > 1) snprintf(out[count].name, sizeof out[count].name, "%.*s %d", (int)sizeof out[count].name - 6, name,
                               same < 100 ? same : 99);
        else snprintf(out[count].name, sizeof out[count].name, "%s", name);
        out[count].choices = device_choices(n64c_in.assign.dev[next].id);
        out[count++].player = n64c_in.assign.dev[next].owner;
    }
    return count;
}
int n64c_input_assign_is_auto(void) { return assign_ready && n64c_in.assign.auto_mode; }
const char *n64c_input_last_pad(void) { return last_pad; }
int n64c_input_pad_label_swap(const char *pad_id)
{
    if (!assign_ready) return 0;
    for (int i = 1; i < N64C_ASSIGN_DEVICES; ++i)
        if (n64c_in.pad_devices[i].pad && !strcmp(n64c_in.assign.dev[i].id, pad_id)) return n64c_in.pad_devices[i].nintendo_confirm;
    return 0;
}
const char *n64c_input_port_pad_id(int port)
{
    const int device = assign_ready ? n64c_assign_pad_for_port(&n64c_in.assign, port) : -1;
    return device >= 0 ? n64c_in.assign.dev[device].id : "";
}
unsigned n64c_input_last_pad_serial(void) { return last_pad_serial; }
/* Select Players stages its edits (Ruling 2101): an edit plays at once, and the host keeps the table only on Go Back
 * (n64c_input_assign_save). assign_staged is on from the page's first edit until that save. */
static bool assign_staged, assign_dirty;
void n64c_input_assign_stage(bool staged) { assign_staged = staged; }
bool n64c_input_assign_save(char *error, size_t capacity)
{
    if (error && capacity) error[0] = 0;
    const bool dirty = assign_dirty;
    assign_staged = false;
    assign_dirty = false;
    if (!assign_ready || !dirty) return true;
    pthread_mutex_lock(&host_mutex);
    const AssignHost h = assign_host;
    pthread_mutex_unlock(&host_mutex);
    if (!h.request) return true;
    char reason[160] = "";
    N64cAssignStore store;
    n64c_assign_export(&n64c_in.assign, &store);
    if (h.request(h.context, &store, reason, sizeof reason)) return true;
    if (error && capacity) snprintf(error, capacity, "%s", reason[0] ? reason : "the host refused the assignment");
    return false;
}
/* Keeps the edit made to the live table: asks the host, or while staged marks it for the save on Go Back. On a refusal
 * the table goes back to what it was. */
static bool assign_commit(const N64cAssign *before, char *error, size_t capacity)
{
    pthread_mutex_lock(&host_mutex);
    const AssignHost h = assign_host;
    pthread_mutex_unlock(&host_mutex);
    char reason[160] = "";
    bool ok = true;
    if (assign_staged) {
        assign_dirty = true;
    } else if (h.request) {
        N64cAssignStore store;
        n64c_assign_export(&n64c_in.assign, &store);
        ok = h.request(h.context, &store, reason, sizeof reason);
    }
    if (!ok) {
        n64c_in.assign = *before;
        if (error && capacity) snprintf(error, capacity, "%s", reason[0] ? reason : "the host refused the assignment");
    }
    bind_ports();
    n64c_input_refresh_presence();
    refresh_standing();
    notify_input_event(NULL);
    return ok;
}
bool n64c_input_assign_plug(const char *id, int on, char *error, size_t capacity)
{
    if (error && capacity) error[0] = 0;
    const int idx = assign_ready ? n64c_assign_find(&n64c_in.assign, id) : -1;
    if (!assign_ready || n64c_in.assign.locked || idx < 0 || !n64c_in.assign.dev[idx].connected) {
        if (error && capacity)
            snprintf(error, capacity, "%s", n64c_in.assign.locked ? "the assignment is read only inside a match" : "no such input");
        return false;
    }
    const N64cAssign before = n64c_in.assign;
    if (!n64c_assign_plug(&n64c_in.assign, id, on)) {
        if (error && capacity) snprintf(error, capacity, "no player is free");
        return false;
    }
    return assign_commit(&before, error, capacity);
}
/* SET DEFAULT BINDINGS of an input: the factory bindings of the player it plays for. */
bool n64c_input_assign_defaults(const char *id, char *error, size_t capacity)
{
    if (error && capacity) error[0] = 0;
    const int owner = assign_ready ? n64c_assign_owner(&n64c_in.assign, id) : 0;
    if (owner < 1) {
        if (error && capacity) snprintf(error, capacity, "plug the input in first");
        return false;
    }
    return n64c_input_binds_reset(owner - 1, error, capacity);
}
bool n64c_input_assign_set(const char *id, int player, char *error, size_t capacity)
{
    if (error && capacity) error[0] = 0;
    const int idx = assign_ready ? n64c_assign_find(&n64c_in.assign, id) : -1;
    if (!assign_ready || n64c_in.assign.locked || idx < 0 || !n64c_in.assign.dev[idx].connected) {
        if (error && capacity)
            snprintf(error, capacity, "%s", n64c_in.assign.locked ? "the assignment is read only inside a match" : "no such input");
        return false;
    }
    const N64cAssign before = n64c_in.assign;
    if (!n64c_assign_set(&n64c_in.assign, id, player)) {
        if (error && capacity) snprintf(error, capacity, "player %d is not available", player);
        return false;
    }
    return assign_commit(&before, error, capacity);
}
/* The player first edits of Select Players (n64c_assign.h). */
bool n64c_input_assign_player_plug(int player, bool on, char *error, size_t capacity)
{
    if (error && capacity) error[0] = 0;
    if (!assign_ready || n64c_in.assign.locked) {
        if (error && capacity) snprintf(error, capacity, "the assignment is read only inside a match");
        return false;
    }
    const N64cAssign before = n64c_in.assign;
    if (!n64c_assign_player_plug(&n64c_in.assign, player, on)) {
        if (error && capacity)
            snprintf(error, capacity, "%s", player == 1 && !on ? "player 1 is always plugged in"
                                             : on ? "no spare input for player" : "player is not available");
        return false;
    }
    return assign_commit(&before, error, capacity);
}
bool n64c_input_assign_player_give(int player, const char *id, char *error, size_t capacity)
{
    if (error && capacity) error[0] = 0;
    if (!assign_ready || n64c_in.assign.locked) {
        if (error && capacity) snprintf(error, capacity, "the assignment is read only inside a match");
        return false;
    }
    const N64cAssign before = n64c_in.assign;
    if (!n64c_assign_player_give(&n64c_in.assign, player, id)) {
        if (error && capacity) snprintf(error, capacity, "player %d cannot take that input", player);
        return false;
    }
    return assign_commit(&before, error, capacity);
}
bool n64c_input_assign_auto(char *error, size_t capacity)
{
    if (error && capacity) error[0] = 0;
    if (!assign_ready || n64c_in.assign.locked) {
        if (error && capacity) snprintf(error, capacity, "the assignment is read only inside a match");
        return false;
    }
    const N64cAssign before = n64c_in.assign;
    n64c_assign_auto(&n64c_in.assign);
    return assign_commit(&before, error, capacity);
}
void n64c_input_match_lock(int locked)
{
    if (!assign_ready) return;
    n64c_assign_lock(&n64c_in.assign, locked);
    bind_ports();
    n64c_input_refresh_presence();
}
int n64c_input_cursor_scale_now(void)
{
    int width = 0, height = 0;
    if (n64c_in.window) SDL_GetWindowSize(n64c_in.window, &width, &height);
    return n64c_cursor_scale(height);
}

SDL_Cursor *n64c_input_cursor_create(int scale)
{
    static unsigned char pixels[N64C_CURSOR_MAX_SCALE * N64C_CURSOR_MAX_SCALE * N64C_CURSOR_COLS * N64C_CURSOR_ROWS * 4];
    n64c_cursor_render(pixels, scale);
    SDL_Surface *surface = SDL_CreateSurfaceFrom(n64c_cursor_width(scale), n64c_cursor_height(scale),
                                                  SDL_PIXELFORMAT_RGBA32, pixels, n64c_cursor_width(scale) * 4);
    if (!surface) return NULL;
    SDL_Cursor *cursor = SDL_CreateColorCursor(surface, n64c_cursor_hot_x(scale), n64c_cursor_hot_y(scale));
    SDL_DestroySurface(surface);
    return cursor;
}

void n64c_input_menu_cursor(int visible)
{
    if (visible) n64c_input_ed_cursor_select();
    if (visible && !SDL_CursorVisible()) SDL_ShowCursor();
    if (!visible && SDL_CursorVisible()) SDL_HideCursor();
}

void n64c_input_stop(void)
{
    keyboard_seen = mouse_seen = false;
    n64c_menu_pointer_pad_input();
    if (!n64c_in.window) return;
    n64c_cont_set_presence(NULL, NULL);
    n64c_cont_set_input(NULL, NULL);
    n64c_input_ed_stop_mouse();
    n64c_in.menu_mouse_buttons = 0;
    n64c_input_ed_gesture_cancel();
    n64c_in.menu_activation.at = 0;
    n64c_input_pulse_reset();
    n64c_in.menu_backspace = false;
    memset(n64c_in.key_pressed, 0, sizeof n64c_in.key_pressed);
    memset(n64c_in.pad_pressed, 0, sizeof n64c_in.pad_pressed);
    n64c_input_wheel_reset();
    n64c_in.focus_lost = false;
    n64c_input_ed_stop_state();
    n64c_menu_pointer_clear();
    for (int p = 0; p < N64C_PLAYERS; ++p) {
        drop_pad(p);
        n64c_input_publish(p, (OSContPad){0}, 0, false);
    }
    for (int i = 1; i < N64C_ASSIGN_DEVICES; ++i) close_device(i);
    if (assign_ready) n64c_assign_export(&n64c_in.assign, &assign_kept);
    last_pad[0] = 0;
    n64c_in.capture.state = 0;
    if (n64c_in.menu_color_cursor) {
        SDL_DestroyCursor(n64c_in.menu_color_cursor);
        n64c_in.menu_color_cursor = NULL;
    }
    n64c_in.window = NULL;
    n64c_input_rig_stop();
    if (haptic_subsystem) SDL_QuitSubSystem(SDL_INIT_HAPTIC);
    haptic_subsystem = false;
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}
int n64c_input_start(SDL_Window *window, int headless)
{
    n64c_input_stop();
    if (!window || headless) {
        /* Headless guest menus use the archived tuning even without live devices. */
        if (window && headless && n64c_input_ed_headless_config()) load_config();
        return 1;
    }
#if defined(__ANDROID__)
    n64c_input_platform_hints(1);
#else
    n64c_input_platform_hints(0);
#endif
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD)) return 0;
    haptic_subsystem = SDL_InitSubSystem(SDL_INIT_HAPTIC);
    n64c_in.window = window;
    n64c_in.menu_cursor_scale = n64c_input_cursor_scale_now();
    n64c_in.menu_color_cursor = n64c_input_cursor_create(n64c_in.menu_cursor_scale);
    load_config();
    load_assign();
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0"); /* fingers drive the touch zones, not a mouse pointer */
    n64c_touch_begin_window();
    n64c_in.mouse_dx = n64c_in.mouse_dy = 0;
    n64c_input_wheel_reset();
    n64c_in.capture.state = 0;
    for (int p = 0; p < N64C_PLAYERS; ++p) n64c_input_publish(p, (OSContPad){0}, p == 0, false);
    n64c_input_rig_start();
    n64c_input_ed_start_before_devices();
    discover();
    n64c_input_ed_start_after_devices();
    n64c_input_refresh_presence(); /* pads already plugged in at launch are present for the game's first osContInit */
    n64c_name_entry_tick(n64c_assign_kbm_port(&n64c_in.assign));
    n64c_cont_set_presence(port_present, NULL);
    n64c_cont_set_input(read_pad, NULL);
    return 1;
}
/* ---- rebinding ---- */
int n64c_input_capture_begin(int device)
{
    if (device < 0 || device >= N64C_DEV_COUNT || !n64c_in.window) return 0;
    n64c_in.capture.device = device;
    n64c_in.capture.kbm = 0;
    n64c_in.capture.allow_motion = device == N64C_DEV_MOUSE;
    n64c_in.capture.state = 1;
    n64c_in.capture.look_x = n64c_in.capture.look_y = 0;
    n64c_input_ed_capture_begin();
    return 1;
}
int n64c_input_capture_begin_kbm(int allow_motion)
{
    if (!n64c_in.window) return 0;
    n64c_in.capture.device = N64C_DEV_KEYBOARD;
    n64c_in.capture.kbm = 1;
    n64c_in.capture.allow_motion = allow_motion != 0;
    n64c_in.capture.state = 1;
    n64c_in.capture.look_x = n64c_in.capture.look_y = 0;
    n64c_input_ed_capture_begin();
    return 1;
}
int n64c_input_capture_poll(N64cBind *out)
{
    if (n64c_in.capture.state == 1) return 0;
    int got = n64c_in.capture.state == 2;
    if (got && out) *out = n64c_in.capture.result;
    n64c_in.capture.state = 0;
    return got ? 1 : -1;
}
void n64c_input_capture_cancel(void) { n64c_in.capture.state = 0; }
int n64c_input_capturing(void) { return n64c_in.capture.state == 1; }
static void captured(N64cBind bind) { n64c_in.capture.result = bind; n64c_in.capture.state = 2; }
void n64c_input_capture_event(const SDL_Event *e)
{
    int dev = n64c_in.capture.device;
    int kbm = n64c_in.capture.kbm;
    N64cBind wheel;
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
        if (e->key.repeat) break;
        {
            const SDL_Scancode code = n64c_input_key_scancode(e);
            if (n64c_input_ed_capture_cancels(kbm ? N64C_DEV_KEYBOARD : dev, code)) n64c_in.capture.state = 3;
            else if (kbm || dev == N64C_DEV_KEYBOARD) captured((N64cBind){N64C_BIND_KEY, 0, (short)code});
        }
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if (!kbm && dev == N64C_DEV_GAMEPAD) captured((N64cBind){N64C_BIND_PAD_BUTTON, 0, (short)e->gbutton.button});
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
        int v = e->gaxis.value;
        if (!kbm && dev == N64C_DEV_GAMEPAD && (v >= n64c_in.binds.button_threshold || v <= -n64c_in.binds.button_threshold))
            captured((N64cBind){N64C_BIND_PAD_AXIS, (signed char)(v > 0 ? 1 : -1), (short)e->gaxis.axis});
        break;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (kbm) {
            /* Every mouse button binds as it is, the right one too: a player with only a mouse binds it directly. The
             * menu keeps the held right button, so its release never reaches the menu as Back. */
            if (e->button.button == SDL_BUTTON_RIGHT && n64c_input_ed_menu_uses_pointer())
                n64c_in.menu_mouse_buttons |= SDL_BUTTON_RMASK;
            captured((N64cBind){N64C_BIND_MOUSE_BUTTON, 0, (short)e->button.button});
        } else if (e->button.button == SDL_BUTTON_RIGHT && dev != N64C_DEV_MOUSE && n64c_input_ed_menu_uses_pointer()) {
            n64c_in.capture.state = 3;
            n64c_in.menu_mouse_buttons |= SDL_BUTTON_RMASK;
        } else if (dev == N64C_DEV_MOUSE) captured((N64cBind){N64C_BIND_MOUSE_BUTTON, 0, (short)e->button.button});
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        if ((kbm || dev == N64C_DEV_MOUSE) && n64c_input_ed_capture_wheel(e, &wheel)) captured(wheel);
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (!n64c_in.capture.allow_motion) break;
        n64c_in.capture.look_x += (int)e->motion.xrel;
        n64c_in.capture.look_y += (int)e->motion.yrel;
        if (abs(n64c_in.capture.look_x) >= LOOK_CAPTURE_PIXELS || abs(n64c_in.capture.look_y) >= LOOK_CAPTURE_PIXELS) {
            int on_x = abs(n64c_in.capture.look_x) >= abs(n64c_in.capture.look_y),
                v = on_x ? n64c_in.capture.look_x : n64c_in.capture.look_y;
            captured((N64cBind){N64C_BIND_MOUSE_LOOK, (signed char)(v > 0 ? 1 : -1), (short)(on_x ? 0 : 1)});
        }
        break;
    default: break;
    }
}
int n64c_input_wheel_steps(float delta)
{
    float steps = delta < 0 ? -delta : delta;
    return steps >= MAX_MENU_WHEEL_STEPS ? MAX_MENU_WHEEL_STEPS : steps < 1 ? 1 : (int)steps;
}

int n64c_input_send_menu_pointer(enum N64cPointerPage page, N64cMenuPointer pointer, unsigned epoch,
                                 int width, int height, int steps)
{
    pointer = n64c_menu_pointer_map(page, pointer, width, height);
    int handled = 0;
    for (int step = 0; step < steps; ++step) {
        if (page == N64C_POINTER_GAME) handled |= n64c_menu_pointer_submit(pointer, epoch);
        else {
            n64c_input_ed_send_page_pointer(page, pointer);
            handled = 1;
        }
    }
    return handled;
}

void n64c_input_menu_pad_input(const SDL_Event *event)
{
    int pad = 0;
    switch (event->type) {
    /* A key press drives the menu like a pad, so it hides the cursor and disarms clicks until the mouse moves. */
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
        pad = 1;
        break;
    case SDL_EVENT_JOYSTICK_HAT_MOTION:
        pad = event->jhat.value != SDL_HAT_CENTERED;
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        /* The filter hides the cursor itself, and only on a push from rest. */
        {
            const int device = n64c_input_device_of_instance(event->gaxis.which);
            if (device > 0 && (unsigned)event->gaxis.axis < SDL_GAMEPAD_AXIS_COUNT &&
                n64c_menu_pointer_pad_axis(&n64c_in.pad_devices[device].axis_push[event->gaxis.axis], event->gaxis.value,
                                           n64c_in.binds.button_threshold)) {
                n64c_input_menu_cursor(0);
                n64c_input_ed_gesture_cancel();
            }
        }
        return;
    default:
        break;
    }
    if (!pad) return;
    n64c_menu_pointer_pad_input();
    n64c_input_menu_cursor(0);
    n64c_input_ed_gesture_cancel();
}
/* Typed keys of the profile name entry screen: letters, digits and space, and backspace. Mapped by key code, so the
 * layout decides the letter, not the key position. */
static int name_entry_typed_char(const SDL_Event *event)
{
    const SDL_Keycode key = event->key.key;
    if (event->key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) return 0;
    if ((key >= SDLK_A && key <= SDLK_Z) || (key >= SDLK_0 && key <= SDLK_9) || key == SDLK_SPACE) return (int)key;
    return 0;
}

/* The edit a key down makes in the name entry: Backspace, Enter (either one) and Escape by key code, else a typed
 * character. Returns -1 for a key the entry does not take. A held Enter or Escape repeats nothing. */
static int name_entry_key_kind(const SDL_Event *event)
{
    if (n64c_input_is_android_back(event)) return event->key.repeat ? -1 : N64C_NAME_KEY_CANCEL;
    switch (event->key.key) {
    case SDLK_BACKSPACE: return N64C_NAME_KEY_BACKSPACE;
    case SDLK_RETURN:
    case SDLK_KP_ENTER: return event->key.repeat ? -1 : N64C_NAME_KEY_CONFIRM;
    case SDLK_ESCAPE: return event->key.repeat ? -1 : N64C_NAME_KEY_CANCEL;
    default: return name_entry_typed_char(event) ? N64C_NAME_KEY_CHAR : -1;
    }
}

/* Scancodes the name entry screen takes while it is up. The bind sampling skips them so a letter, the space bar, Enter
 * or Escape does not also move the picker, confirm through the menu or act as the back button. The arrows stay binds,
 * so the picker works beside the typing. */
int n64c_input_name_entry_scancode(int code)
{
    if (!n64c_name_entry_screen_up()) return 0;
    return (code >= SDL_SCANCODE_A && code <= SDL_SCANCODE_0) || code == SDL_SCANCODE_SPACE ||
           code == SDL_SCANCODE_BACKSPACE || code == SDL_SCANCODE_RETURN || code == SDL_SCANCODE_KP_ENTER ||
           code == SDL_SCANCODE_ESCAPE || code == SDL_SCANCODE_AC_BACK;
}

/* Offers a key down to the name entry screen. Returns 1 when it took the key. */
int n64c_input_name_entry_offer_key(const SDL_Event *event)
{
    if (SDL_GetKeyboardFocus() != n64c_in.window || n64c_in.capture.state == 1) return 0;
    const int kind = name_entry_key_kind(event);
    if (kind < 0 || !n64c_name_entry_offer(kind, kind == N64C_NAME_KEY_CHAR ? (int)event->key.key : 0)) return 0;
    const SDL_Scancode code = n64c_input_key_scancode(event);
    if ((unsigned)code < SDL_SCANCODE_COUNT) n64c_in.key_pressed[code] = false;
    return 1;
}
bool n64c_input_is_android_back(const SDL_Event *event)
{
    return event && (event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_KEY_UP) &&
           (event->key.scancode == SDL_SCANCODE_AC_BACK || event->key.key == SDLK_AC_BACK);
}

bool n64c_input_is_system_key(const SDL_Event *event)
{
    if (!event || (event->type != SDL_EVENT_KEY_DOWN && event->type != SDL_EVENT_KEY_UP))
        return false;
    if (n64c_input_is_android_back(event))
        return true;
    switch (event->key.scancode) {
    case SDL_SCANCODE_UNKNOWN:
    case SDL_SCANCODE_POWER:
    case SDL_SCANCODE_MUTE:
    case SDL_SCANCODE_VOLUMEUP:
    case SDL_SCANCODE_VOLUMEDOWN:
    case SDL_SCANCODE_SLEEP:
    case SDL_SCANCODE_WAKE:
    case SDL_SCANCODE_CALL:
    case SDL_SCANCODE_ENDCALL:
    case SDL_SCANCODE_MEDIA_PLAY:
    case SDL_SCANCODE_MEDIA_PAUSE:
    case SDL_SCANCODE_MEDIA_RECORD:
    case SDL_SCANCODE_MEDIA_FAST_FORWARD:
    case SDL_SCANCODE_MEDIA_REWIND:
    case SDL_SCANCODE_MEDIA_NEXT_TRACK:
    case SDL_SCANCODE_MEDIA_PREVIOUS_TRACK:
    case SDL_SCANCODE_MEDIA_STOP:
    case SDL_SCANCODE_MEDIA_EJECT:
    case SDL_SCANCODE_MEDIA_PLAY_PAUSE:
    case SDL_SCANCODE_MEDIA_SELECT:
    case SDL_SCANCODE_AC_NEW:
    case SDL_SCANCODE_AC_OPEN:
    case SDL_SCANCODE_AC_CLOSE:
    case SDL_SCANCODE_AC_EXIT:
    case SDL_SCANCODE_AC_SAVE:
    case SDL_SCANCODE_AC_PRINT:
    case SDL_SCANCODE_AC_PROPERTIES:
    case SDL_SCANCODE_AC_SEARCH:
    case SDL_SCANCODE_AC_HOME:
    case SDL_SCANCODE_AC_BACK:
    case SDL_SCANCODE_AC_FORWARD:
    case SDL_SCANCODE_AC_STOP:
    case SDL_SCANCODE_AC_REFRESH:
    case SDL_SCANCODE_AC_BOOKMARKS:
        return true;
    default:
        return false;
    }
}

SDL_Scancode n64c_input_key_scancode(const SDL_Event *event)
{
    if (n64c_input_is_android_back(event)) return SDL_SCANCODE_AC_BACK;
    return event ? event->key.scancode : SDL_SCANCODE_UNKNOWN;
}

/* A key only a physical keyboard has. A gamepad, a phone controller or a TV remote that Android reports with the
 * KEYBOARD class (a GameSir X5 Lite is KEYBOARD, GAMEPAD, JOYSTICK, EXTERNAL) sends its d-pad as the arrow keys, its
 * centre as SELECT, Enter, Escape and Menu, and its face buttons as keys SDL has no scancode for. None of those prove a
 * keyboard. A typing key does: a letter, a digit, Space, Tab, Backspace, punctuation, a function key or a modifier. */
bool n64c_input_key_is_physical_keyboard(SDL_Scancode scancode)
{
    return (scancode >= SDL_SCANCODE_A && scancode <= SDL_SCANCODE_0) || scancode == SDL_SCANCODE_SPACE ||
           scancode == SDL_SCANCODE_TAB || scancode == SDL_SCANCODE_BACKSPACE ||
           (scancode >= SDL_SCANCODE_MINUS && scancode <= SDL_SCANCODE_SLASH) ||
           (scancode >= SDL_SCANCODE_F1 && scancode <= SDL_SCANCODE_F12) ||
           (scancode >= SDL_SCANCODE_LCTRL && scancode <= SDL_SCANCODE_RGUI);
}

/* Android reads every gamepad through its own input devices (SDLControllerManager), USB and Bluetooth alike, with no
 * permission step. SDL's HIDAPI USB driver instead claims an Xbox protocol pad (GameSir, 8BitDo and others) the moment it
 * enumerates it, which makes the Android joystick driver skip that pad, and then waits on a USB permission prompt to open
 * it. Until the prompt is answered the pad is no gamepad at all and its buttons arrive as key events. So on Android HIDAPI
 * stays off and the platform path opens every pad. Set before SDL_INIT_GAMEPAD. */
void n64c_input_platform_hints(int android)
{
    if (android) SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
}

static bool is_real_kbm_event(const SDL_Event *event)
{
    switch (event->type) {
    case SDL_EVENT_KEY_DOWN:
        if (n64c_input_is_system_key(event)) return false;
        /* On a phone or tablet only a typing key proves a physical keyboard (n64c_input_key_is_physical_keyboard). */
        return !n64c_menu_is_mobile() || n64c_input_key_is_physical_keyboard(event->key.scancode);
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        return event->button.which != SDL_TOUCH_MOUSEID;
    case SDL_EVENT_MOUSE_MOTION:
        return event->motion.which != SDL_TOUCH_MOUSEID &&
               (event->motion.xrel != 0.0f || event->motion.yrel != 0.0f);
    case SDL_EVENT_MOUSE_WHEEL:
        return event->wheel.which != SDL_TOUCH_MOUSEID &&
               (event->wheel.x != 0.0f || event->wheel.y != 0.0f);
    default:
        return false;
    }
}

void n64c_input_note_kbm_event(const SDL_Event *event)
{
    if (!assign_ready || !event || !is_real_kbm_event(event)) return;
    if (event->type == SDL_EVENT_KEY_DOWN) keyboard_seen = true;
    else mouse_seen = true;
    if (n64c_in.assign.dev[0].connected) return;
    report_kbm_present();
    bind_ports();
    n64c_input_refresh_presence();
    refresh_standing();
    notify_input_event("Keyboard or mouse detected");
    n64c_name_entry_tick(n64c_assign_kbm_port(&n64c_in.assign));
}

/* The pads, the keyboard and the mouse coming and going, the last pad pressed and a finger on the touch zones. A pad
 * button down is the one press of a pad this tells the edition about through n64c_input_pad_press. */
int n64c_input_event_devices(const SDL_Event *event)
{
    if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
        const int device = n64c_input_device_of_instance(event->gbutton.which);
        if (device > 0) {
            snprintf(last_pad, sizeof last_pad, "%s", n64c_in.assign.dev[device].id);
            ++last_pad_serial;
        }
    }
    if (event->type == SDL_EVENT_GAMEPAD_REMOVED) {
        reconcile_pads();
    } else if (event->type == SDL_EVENT_GAMEPAD_ADDED) {
        discover();
        n64c_input_refresh_presence();
    } else if (event->type == SDL_EVENT_KEYBOARD_ADDED || event->type == SDL_EVENT_KEYBOARD_REMOVED ||
               event->type == SDL_EVENT_MOUSE_ADDED || event->type == SDL_EVENT_MOUSE_REMOVED) {
        if (event->type == SDL_EVENT_KEYBOARD_REMOVED) keyboard_seen = false;
        if (event->type == SDL_EVENT_MOUSE_REMOVED) mouse_seen = false;
        report_kbm_present();
        bind_ports();
        n64c_input_refresh_presence();
        refresh_standing();
        notify_input_event("Keyboard or mouse changed");
        n64c_name_entry_tick(n64c_assign_kbm_port(&n64c_in.assign));
    } else if (event->type == SDL_EVENT_FINGER_DOWN || event->type == SDL_EVENT_FINGER_MOTION ||
               event->type == SDL_EVENT_FINGER_UP || event->type == SDL_EVENT_FINGER_CANCELED) {
        if (n64c_menu_touch_disabled()) {
            n64c_touch_release_all();
            return N64C_EVENT_DONE;
        }
        int w = 0, h = 0;
        SDL_GetWindowSize(n64c_in.window, &w, &h);
        if (w > 0 && h > 0) n64c_touch_set_aspect((float)w / (float)h);
        long long id = (long long)event->tfinger.fingerID;
        if (event->type == SDL_EVENT_FINGER_DOWN) {
            const int first_touch = !n64c_touch_seen();
            int corner = n64c_touch_down(id, event->tfinger.x, event->tfinger.y);
            if (first_touch) notify_input_event("Touch input detected");
            if (corner == N64C_TOUCH_CORNER_MENU) n64c_input_touch_edit(!n64c_touch_editing());
            else if (corner == N64C_TOUCH_CORNER_RESET && n64c_touch_editing()) {
                n64c_touch_defaults(n64c_touch_layout());
            }
        } else if (event->type == SDL_EVENT_FINGER_MOTION) n64c_touch_move(id, event->tfinger.x, event->tfinger.y);
        else n64c_touch_up(id);
        return N64C_EVENT_DONE;
    } else {
        return N64C_EVENT_OPEN;
    }
    return N64C_EVENT_TAKEN;
}

/* A pad button went down on the pad that plays a port. The sample after this one sees it, however short the press. */
void n64c_input_pad_press(const SDL_Event *event)
{
    const int button = event->gbutton.button;
    if (button >= 0 && button < SDL_GAMEPAD_BUTTON_COUNT) {
        for (int p = 0; p < N64C_PLAYERS; ++p)
            if (n64c_in.pads[p] && SDL_GetGamepadID(n64c_in.pads[p]) == event->gbutton.which)
                n64c_in.pad_pressed[p][button] = true;
    }
}

void n64c_input_wheel_reset(void)
{
    memset(n64c_in.wheel_pending, 0, sizeof n64c_in.wheel_pending);
    memset(n64c_in.wheel_pressed, 0, sizeof n64c_in.wheel_pressed);
    n64c_in.wheel_accum = 0.0f;
}

/* A turn of the wheel: accumulate fractional high resolution motion, cancel opposite pending ticks immediately,
 * and bound pending pulses to MAX_WHEEL_PENDING so rapid bursts never queue multi second swaps. */
void n64c_input_wheel_push(const SDL_Event *event)
{
    const float eps = 1e-4f;
    float delta = event->wheel.y;
    if (!isfinite(delta) || delta == 0.0f) return;
    if (event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED) delta = -delta;
    const int down = delta < 0.0f ? 1 : 0;
    const int opposite = 1 - down;
    if (n64c_in.wheel_pending[opposite] > 0) n64c_in.wheel_pending[opposite] = 0;
    if ((delta > 0.0f && n64c_in.wheel_accum < 0.0f) || (delta < 0.0f && n64c_in.wheel_accum > 0.0f))
        n64c_in.wheel_accum = 0.0f;
    if (n64c_in.wheel_pending[down] >= MAX_WHEEL_PENDING) {
        n64c_in.wheel_accum = 0.0f;
        return;
    }
    n64c_in.wheel_accum += delta;
    const float mag = fabsf(n64c_in.wheel_accum);
    if (mag + eps < 1.0f) return;
    const int raw_steps = mag + eps >= (float)MAX_WHEEL_PENDING ? MAX_WHEEL_PENDING : (int)(mag + eps);
    const float consumed = delta > 0.0f ? (float)raw_steps : -(float)raw_steps;
    n64c_in.wheel_accum -= consumed;
    if (fabsf(n64c_in.wheel_accum) < eps ||
        (delta > 0.0f && n64c_in.wheel_accum < 0.0f) ||
        (delta < 0.0f && n64c_in.wheel_accum > 0.0f))
        n64c_in.wheel_accum = 0.0f;
    if (n64c_in.wheel_pending[down] + raw_steps >= MAX_WHEEL_PENDING) {
        n64c_in.wheel_pending[down] = MAX_WHEEL_PENDING;
        n64c_in.wheel_accum = 0.0f;
    } else {
        n64c_in.wheel_pending[down] += raw_steps;
    }
}

void n64c_input_wheel_update(bool active)
{
    if (!active) {
        n64c_input_wheel_reset();
        return;
    }
    for (int i = 0; i < 2; ++i) {
        /* Leave a release sample between successive wheel pulses. */
        n64c_in.wheel_pressed[i] = !n64c_in.wheel_pressed[i] && n64c_in.wheel_pending[i] > 0;
        n64c_in.wheel_pending[i] -= n64c_in.wheel_pressed[i];
    }
}
int n64c_input_action_level(const InputSample *sample, const N64cBind slots[N64C_SLOT_COUNT], int action, int digital)
{
    int stick = action >= N64C_ACT_STICK_UP && action <= N64C_ACT_STICK_RIGHT;
    int best = 0;
    for (int s = 0; s < N64C_SLOT_COUNT; ++s) {
        const N64cBind *bind = &slots[s];
        int level = 0;
        if (bind->kind == N64C_BIND_PAD_AXIS) {
            int v = n64c_input_ed_axis_level(sample, bind);
            if (stick && v > 0) level = n64c_input_axis(v, n64c_input_ed_move_dead_raw(sample->port));
            if (!stick && v > n64c_input_ed_trigger_raw(sample->port)) level = STICK_MAX;
        } else if (bind->kind == N64C_BIND_MOUSE_LOOK) {
            if (sample->scheme != 2 || !stick) {
                level = n64c_input_ed_mouse_level(sample, bind);
                if (level > STICK_MAX) level = STICK_MAX;
            }
        } else if (n64c_input_ed_digital_down(sample, bind)) {
            level = stick ? digital : STICK_MAX;
        }
        if (level > best) best = level;
    }
    return best;
}

int n64c_input_walk_level(const InputSample *sample, const N64cPlayerBinds *player)
{
    int p = sample->port;
    if (n64c_in.walk[p].scheme != sample->scheme || n64c_in.walk[p].toggle != n64c_in.keyboard_tuning.walk_mode) {
        memset(&n64c_in.walk[p], 0, sizeof n64c_in.walk[p]);
        n64c_in.walk[p].scheme = sample->scheme;
        n64c_in.walk[p].toggle = n64c_in.keyboard_tuning.walk_mode;
    }
    if (sample->scheme == 0) return STICK_MAX;
    const int down = n64c_input_action_level(sample, player->slot[N64C_ACT_WALK], N64C_ACT_WALK, STICK_MAX) != 0;
    return n64c_walk_level(&n64c_in.walk[p].latch, &n64c_in.keyboard_tuning, down, STICK_MAX);
}

int n64c_input_clamp_stick(int value) { return value < -STICK_MAX ? -STICK_MAX : value > STICK_MAX ? STICK_MAX : value; }

/* The keys the input rig holds for a movie run (n64c_input_rig.h) merge into the sample as physical ones. */
static bool rig_keys_merged[SDL_SCANCODE_COUNT];

void n64c_input_rig_keys_apply(InputSample *sample)
{
    bool held[SDL_SCANCODE_COUNT] = {false};
    int pressed[N64C_RIG_KEYS_MAX];
    const int fresh = n64c_input_rig_keys(n64c_tas_poll_count(), sample->has_focus, held, SDL_SCANCODE_COUNT, pressed,
                                          N64C_RIG_KEYS_MAX);
    if (fresh < 0) return;
    for (int i = 0; i < fresh; ++i) {
        if (n64c_input_ed_key_blocked(pressed[i])) continue;
        n64c_in.key_pressed[pressed[i]] = true;
    }
    const int count = sample->key_count < SDL_SCANCODE_COUNT ? sample->key_count : SDL_SCANCODE_COUNT;
    for (int key = 0; key < SDL_SCANCODE_COUNT; ++key)
        rig_keys_merged[key] = (sample->keys && key < count && sample->keys[key]) || held[key];
    sample->keys = rig_keys_merged;
    sample->key_count = SDL_SCANCODE_COUNT;
}

/* The pads and the name entry screen, once an update. */
void n64c_input_devices_tick(void)
{
    reconcile_pads();
    identify_tick();
    pulse_tick();
    heartbeat_tick();
    refresh_standing();
    n64c_name_entry_tick(n64c_assign_kbm_port(&n64c_in.assign));
}

/* What an update clears when it is done: the presses it took and the motion it counted. */
void n64c_input_frame_end(void)
{
    memset(n64c_in.key_pressed, 0, sizeof n64c_in.key_pressed);
    memset(n64c_in.pad_pressed, 0, sizeof n64c_in.pad_pressed);
    n64c_in.focus_lost = false;
    n64c_input_refresh_presence();
    n64c_in.mouse_dx = n64c_in.mouse_dy = 0;
}
/* ---- labels ---- */
void n64c_bind_label(const N64cBind *b, char *out, size_t cap)
{
    static const char *const buttons[] = {"A", "B", "X", "Y", "BACK", "GUIDE", "START", "LSTICK", "RSTICK", "LB", "RB",
                                          "DPAD UP", "DPAD DOWN", "DPAD LEFT", "DPAD RIGHT", "MISC", "PADDLE1",
                                          "PADDLE2", "PADDLE3", "PADDLE4", "TOUCHPAD"};
    static const char *const axes[] = {"LS X", "LS Y", "RS X", "RS Y", "LT", "RT"};
    switch (b->kind) {
    case N64C_BIND_KEY: {
        const char *name = SDL_GetScancodeName((SDL_Scancode)b->code);
        snprintf(out, cap, "%s", name && *name ? name : "KEY ?");
        break;
    }
    case N64C_BIND_PAD_BUTTON:
        if ((size_t)b->code < sizeof buttons / sizeof *buttons) snprintf(out, cap, "%s", buttons[b->code]);
        else snprintf(out, cap, "BTN %d", b->code);
        break;
    case N64C_BIND_PAD_AXIS:
        if ((size_t)b->code < sizeof axes / sizeof *axes)
            snprintf(out, cap, b->code >= 4 ? "%s" : "%s%c", axes[b->code], b->dir > 0 ? '+' : '-');
        else snprintf(out, cap, "AXIS %d%c", b->code, b->dir > 0 ? '+' : '-');
        break;
    case N64C_BIND_MOUSE_BUTTON:
        if (b->code == N64C_MOUSE_WHEEL_UP || b->code == N64C_MOUSE_WHEEL_DOWN)
            snprintf(out, cap, "WHEEL %s", b->code == N64C_MOUSE_WHEEL_UP ? "UP" : "DOWN");
        else snprintf(out, cap, "MOUSE %d", b->code);
        break;
    case N64C_BIND_MOUSE_LOOK:
        snprintf(out, cap, "LOOK %s", b->code ? (b->dir > 0 ? "DOWN" : "UP") : (b->dir > 0 ? "RIGHT" : "LEFT"));
        break;
    default: snprintf(out, cap, "-"); break;
    }
}

size_t n64c_input_format_peripherals(char *out, size_t cap)
{
    if (!out || cap == 0) return 0;
    out[0] = '\0';
    size_t used = 0;
    int n = 0;
    if (!assign_ready) {
        n = snprintf(out, cap, "  Input: not initialized\n");
        return n > 0 ? ((size_t)n < cap ? (size_t)n : cap - 1) : 0;
    }
    if (n64c_in.assign.dev[0].connected) {
        const int owner = n64c_in.assign.dev[0].owner;
        if (owner > 0)
            n = snprintf(out + used, cap - used, "  Keyboard/Mouse: detected (Player %d%s)\n", owner,
                         n64c_in.assign.auto_mode ? ", auto-assign" : "");
        else
            n = snprintf(out + used, cap - used, "  Keyboard/Mouse: detected (unassigned%s)\n",
                         n64c_in.assign.auto_mode ? ", auto-assign" : "");
    } else {
        n = snprintf(out + used, cap - used, "  Keyboard/Mouse: not detected\n");
    }
    if (n > 0) used += (size_t)n < cap - used ? (size_t)n : cap - used - 1;

    int pad_count = 0;
    for (long after = 0;;) {
        int next = -1;
        for (int i = 1; i < N64C_ASSIGN_DEVICES; ++i)
            if (n64c_in.pad_devices[i].pad && n64c_in.assign.dev[i].connected &&
                n64c_in.assign.dev[i].order > after &&
                (next < 0 || n64c_in.assign.dev[i].order < n64c_in.assign.dev[next].order))
                next = i;
        if (next < 0) break;
        after = n64c_in.assign.dev[next].order;
        ++pad_count;
        const PadDevice *d = &n64c_in.pad_devices[next];
        const char *name = SDL_GetGamepadName(d->pad);
        const char *type = gamepad_type_label(SDL_GetGamepadType(d->pad));
        const char *fam = input_family_label(d->family);
        const Uint16 vid = SDL_GetGamepadVendor(d->pad);
        const Uint16 pid = SDL_GetGamepadProduct(d->pad);
        const int owner = n64c_in.assign.dev[next].owner;
        char slot_text[24];
        if (owner > 0) snprintf(slot_text, sizeof slot_text, "Player %d", owner);
        else snprintf(slot_text, sizeof slot_text, "unassigned");
        if (vid || pid)
            n = snprintf(out + used, cap - used, "  Gamepad %d: %.128s (%s, %s/%s, VID:PID %04x:%04x)\n",
                         pad_count, (name && name[0]) ? name : "Gamepad", slot_text, type, fam,
                         (unsigned)vid, (unsigned)pid);
        else
            n = snprintf(out + used, cap - used, "  Gamepad %d: %.128s (%s, %s/%s)\n",
                         pad_count, (name && name[0]) ? name : "Gamepad", slot_text, type, fam);
        if (n > 0) used += (size_t)n < cap - used ? (size_t)n : cap - used - 1;
    }
    if (pad_count == 0) {
        n = snprintf(out + used, cap - used, "  Gamepads: none connected\n");
        if (n > 0) used += (size_t)n < cap - used ? (size_t)n : cap - used - 1;
    }
    const int touch_active = n64c_touch_seen();
    const int touch_edit = n64c_touch_editing();
    const int mobile = n64c_menu_is_mobile();
    n = snprintf(out + used, cap - used, "  Touch: %s%s%s\n",
                 touch_active ? "active" : "inactive",
                 touch_edit ? " (editing layout)" : "",
                 mobile ? " (mobile)" : "");
    if (n > 0) used += (size_t)n < cap - used ? (size_t)n : cap - used - 1;
    return used;
}
#endif
