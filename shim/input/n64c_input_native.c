/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Enhanced edition of the input adapter: the context of the input (game, title, menu, options, capture), the mouse
 * processing, the pad tuning, the weapon wheel and the menu pointer of the native pages. Linked only into an Enhanced
 * build. The shared core is n64c_input.c, the seam is n64c_input_edition.h. */
#ifdef N64C_INPUT_SDL3
#include "n64c_input_edition.h"
#include "n64c_input_rig.h"
#include "ui/n64c_prompt.h"
#include "n64c_look_host.h"
#include "n64c_mouse.h"
#include "native_controls.h"
#include "n64c_padproc.h"
#include "ui/n64c_cursor.h"
#include "ui/n64c_menu.h"
#include "ui/n64c_screens.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Each port plays from one pad's gamepad settings, read from the controls store once per update. Window thread only. */
static N64cPadTuning pad_tuning[N64C_PLAYERS];
static int move_dead_raw(int port) { return n64c_padproc_dead_raw(pad_tuning[port].move_dead_zone); }
static int look_dead_raw(int port) { return n64c_padproc_dead_raw(pad_tuning[port].look_dead_zone); }
static int trigger_raw(int port) { return n64c_padproc_trigger_raw(pad_tuning[port].trigger_threshold); }
static void refresh_pad_tuning(void)
{
    N64cControlSettings store;
    NativeControls_Get(&store);
    for (int p = 0; p < N64C_PLAYERS; ++p) {
        const char *id = n64c_input_port_pad_id(p);
        const N64cStoredPad *stored = *id ? N64cControls_FindPad(&store, id) : NULL;
        const N64cGamepadSettings *g = stored ? &stored->settings : &store.gamepad_default;
        pad_tuning[p] = (N64cPadTuning){g->look_sensitivity, g->look_vertical_ratio, g->invert_y, g->look_invert_x,
                                        g->look_curve, g->move_dead_zone, g->move_sensitivity, g->move_invert_x,
                                        g->move_invert_y, g->look_dead_zone, g->outer_dead_zone, g->dead_zone_shape,
                                        g->trigger_threshold, g->stick_layout, g->vibration, g->vibration_strength};
        n64c_input_set_rumble_strength(p, n64c_padproc_rumble(&pad_tuning[p]));
    }
}
int n64c_input_ed_move_dead_raw(int port) { return move_dead_raw(port); }
int n64c_input_ed_trigger_raw(int port) { return trigger_raw(port); }

static bool blocked_keys[SDL_SCANCODE_COUNT];
static Uint32 blocked_mouse, mouse_down, mouse_pressed;
static struct {
    Uint32 blocked_axes;
    Uint32 aliased_triggers;
    bool nintendo_confirm;
    bool blocked_buttons[SDL_GAMEPAD_BUTTON_COUNT];
    Sint16 axes[SDL_GAMEPAD_AXIS_COUNT];
    bool buttons[SDL_GAMEPAD_BUTTON_COUNT];
} pad_input[N64C_PLAYERS];
static enum { INPUT_GAME, INPUT_TITLE, INPUT_MENU, INPUT_OPTIONS, INPUT_CAPTURE } input_context;
static bool input_focused, input_background;
static unsigned input_context_serial;
static unsigned snapshot_serial[N64C_PLAYERS];
static N64cWeaponInput weapon_input[N64C_PLAYERS];
static int weapon_number_key;
static struct {
    int active, drag_axis;
    int slide; /* the press took a slider: the gesture is its PRESS, DRAG and RELEASE and never a click or a step */
    unsigned epoch;
    SDL_MouseID mouse_id;
    Uint8 mouse_button;
    enum N64cPointerPage page;
    float x, y, step;
} menu_gesture;
static double look_pixels_x, look_pixels_y;
static double mouse_carry_x, mouse_carry_y; /* the fraction of a count not yet handed to the integer path */
/* look_pixels is the raw relative motion of the frame. look_moved is the same motion after the mouse processing of
   the Control Options design, section 6. mouse_cfg is the settings store read once per update. */
static double look_moved_x, look_moved_y;
static N64cMouseSettings mouse_cfg;
static N64cMouseState mouse_state;
static Uint64 mouse_frame_ns;
static int mouse_raw_applied = -1;
static bool mouse_capture_suppress;
static N64cWheelKey wheel_key[N64C_PLAYERS];

/* ---- the seam: start, stop and the pad table ---- */
int n64c_input_ed_headless_config(void) { return 1; }

/* Explicit mappings for 4-axis DInput adapters absent from SDL's built-in table
 * (e.g. Mayflash MAGIC-NS 0079:18d2 with Switch controllers). Without these, SDL's
 * Linux fallback aliases lefttrigger:a2/righttrigger:a3 onto rightx/righty (resting
 * at 16384 > button_threshold -> stuck fire) and maps top face button b0 to South. */
static void register_gamepad_mappings(void)
{
    static const char *const mappings[] = {
        "0300b60479000000d218000011010000,MAGIC-NS,"
        "a:b2,b:b1,x:b3,y:b0,back:b8,start:b9,guide:b12,"
        "leftshoulder:b4,rightshoulder:b5,lefttrigger:b6,righttrigger:b7,"
        "leftstick:b10,rightstick:b11,"
        "dpup:h0.1,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,"
        "leftx:a0,lefty:a1,rightx:a2,righty:a3,platform:Linux,",
        "0300000079000000d218000011010000,Mayflash Magic NS,"
        "a:b2,b:b1,x:b3,y:b0,back:b8,start:b9,guide:b12,"
        "leftshoulder:b4,rightshoulder:b5,lefttrigger:b6,righttrigger:b7,"
        "leftstick:b10,rightstick:b11,"
        "dpup:h0.1,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,"
        "leftx:a0,lefty:a1,rightx:a2,righty:a3,platform:Linux,",
        "0300000079000000d218000000000000,Mayflash Magic NS,"
        "a:b2,b:b1,x:b3,y:b0,back:b8,start:b9,guide:b12,"
        "leftshoulder:b4,rightshoulder:b5,lefttrigger:b6,righttrigger:b7,"
        "leftstick:b10,rightstick:b11,"
        "dpup:h0.1,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,"
        "leftx:a0,lefty:a1,rightx:a2,righty:a3,",
    };
    /* Once, when the gamepad subsystem starts: SDL keeps the list until it quits. A line SDL refuses is said, not skipped. */
    for (size_t i = 0; i < sizeof mappings / sizeof *mappings; ++i)
        if (SDL_AddGamepadMapping(mappings[i]) < 0)
            fprintf(stderr, "input: SDL refused the extra gamepad mapping %zu: %s\n", i, SDL_GetError());
}

/* Finds a mapping defect: a fallback evdev mapping that binds a trigger to the same raw axis as a centered stick (for
 * example lefttrigger:a2 + rightx:a2), which makes SDL's trigger scaling report ~16384 at rest and fire continuously. The
 * triggers it names are read as released, and open_pad says so. */
static Uint32 detect_aliased_triggers(SDL_Gamepad *pad)
{
    int count = 0;
    SDL_GamepadBinding **list = SDL_GetGamepadBindings(pad, &count);
    if (!list) return 0;
    Uint32 stick_axes = 0, aliased = 0;
    for (int i = 0; i < count; ++i) {
        const SDL_GamepadBinding *b = list[i];
        if (!b || b->input_type != SDL_GAMEPAD_BINDTYPE_AXIS ||
            b->output_type != SDL_GAMEPAD_BINDTYPE_AXIS) continue;
        const SDL_GamepadAxis out = b->output.axis.axis;
        if ((out == SDL_GAMEPAD_AXIS_LEFTX || out == SDL_GAMEPAD_AXIS_LEFTY ||
             out == SDL_GAMEPAD_AXIS_RIGHTX || out == SDL_GAMEPAD_AXIS_RIGHTY) &&
            b->input.axis.axis >= 0 && b->input.axis.axis < 32)
            stick_axes |= 1u << b->input.axis.axis;
    }
    for (int i = 0; i < count; ++i) {
        const SDL_GamepadBinding *b = list[i];
        if (!b || b->input_type != SDL_GAMEPAD_BINDTYPE_AXIS ||
            b->output_type != SDL_GAMEPAD_BINDTYPE_AXIS) continue;
        const SDL_GamepadAxis out = b->output.axis.axis;
        if ((out == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || out == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) &&
            b->input.axis.axis >= 0 && b->input.axis.axis < 32 &&
            (stick_axes & (1u << b->input.axis.axis)))
            aliased |= 1u << out;
    }
    SDL_free(list);
    return aliased;
}

void n64c_input_ed_pad_opened(PadDevice *d, const char *id, int owner)
{
    d->aliased_triggers = detect_aliased_triggers(d->pad);
    if (d->aliased_triggers) /* a defect of the mapping SDL chose, said every time the pad opens */
        fprintf(stderr, "input: pad %s (%s): SDL's mapping binds a trigger to a stick axis, so trigger mask 0x%x is "
                        "disabled; a mapping for this pad is needed\n", id, SDL_GetGamepadName(d->pad), d->aliased_triggers);
    n64c_input_rig_log_pad_open(d->pad, id, owner - 1, (int)d->nintendo_confirm, d->aliased_triggers);
}

static void reset_weapon_input(int port)
{
    pthread_mutex_lock(&n64c_in.snapshot_mutex);
    weapon_input[port] = (N64cWeaponInput){.serial = weapon_input[port].serial + 1};
    pthread_mutex_unlock(&n64c_in.snapshot_mutex);
    wheel_key[port] = (N64cWheelKey){0};
}

void n64c_input_ed_pad_dropped(int port)
{
    memset(&pad_input[port], 0, sizeof pad_input[port]);
    reset_weapon_input(port);
}

void n64c_input_ed_pad_bound(int port, Uint32 aliased_triggers, bool nintendo_confirm)
{
    pad_input[port].blocked_axes = (1u << SDL_GAMEPAD_AXIS_COUNT) - 1;
    pad_input[port].aliased_triggers = aliased_triggers;
    pad_input[port].nintendo_confirm = nintendo_confirm;
}

void n64c_input_ed_stamp_snapshot(int port) { snapshot_serial[port] = input_context_serial; }

int n64c_input_ed_snapshot_stale(int port) { return snapshot_serial[port] != n64c_menu_input_serial(); }

N64cWeaponInput n64c_weapon_input_take(int port)
{
    pthread_mutex_lock(&n64c_in.snapshot_mutex);
    const N64cWeaponInput input = weapon_input[port];
    weapon_input[port].direct = weapon_input[port].pressed = weapon_input[port].cancel = 0;
    weapon_input[port].mouse_x = weapon_input[port].mouse_y = 0;
    if (!input.held) weapon_input[port].stick_x = weapon_input[port].stick_y = 0;
    pthread_mutex_unlock(&n64c_in.snapshot_mutex);
    return input;
}

static int current_input_context(void)
{
    if (n64c_in.capture.state) return INPUT_CAPTURE;
    if (n64c_menu_is_open()) return INPUT_OPTIONS;
    /* The tabbed pause options can share the title screen's stack depth. */
    if (n64c_menu_presentation().context == N64C_MENU_PAUSE) return INPUT_MENU;
    if (n64c_menu_title_active()) return INPUT_TITLE;
    return n64c_menu_current() ? INPUT_MENU : INPUT_GAME;
}

static void reset_mouse_motion_buffer(void)
{
    n64c_in.mouse_dx = n64c_in.mouse_dy = 0;
    mouse_carry_x = mouse_carry_y = 0;
    look_pixels_x = look_pixels_y = 0;
    look_moved_x = look_moved_y = 0;
    mouse_state = (N64cMouseState){0};
}

/* A refused grab is reported by name. The state stays off, so the next focus or click asks again. Mobile never asks for
 * desktop pointer capture, which Android would turn into a captured pointer. */
static void set_relative_mouse(bool enabled)
{
    if (n64c_menu_is_mobile()) enabled = false;
    if (SDL_GetWindowRelativeMouseMode(n64c_in.window) == enabled) return;
    if (!SDL_SetWindowRelativeMouseMode(n64c_in.window, enabled)) {
        if (enabled) fprintf(stderr, "input: mouse capture unavailable: %s\n", SDL_GetError());
        return;
    }
    if (enabled) {
        /* Suppress synthetic warp motion delivered right after relative capture activates. */
        mouse_capture_suppress = true;
        reset_mouse_motion_buffer();
    } else {
        mouse_capture_suppress = false;
    }
}

/* Read the mouse settings, set the raw input hint and run the frame's motion through the mouse processing. */
static void prepare_mouse(bool game)
{
    N64cControlSettings controls;
    NativeControls_Get(&controls);
    mouse_cfg = controls.mouse;
    if (mouse_raw_applied != mouse_cfg.raw_input) {
        /* ON takes SDL's unscaled motion, OFF lets the OS pointer speed apply. */
        SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, mouse_cfg.raw_input ? "0" : "1");
        mouse_raw_applied = mouse_cfg.raw_input;
    }
    const Uint64 now = SDL_GetTicksNS();
    const double seconds = n64c_mouse_frame_seconds(mouse_frame_ns, now);
    mouse_frame_ns = now;
    if (!game) {
        mouse_state = (N64cMouseState){0};
        look_moved_x = look_moved_y = 0;
        return;
    }
    const N64cMouseTune tune = {mouse_cfg.vertical_ratio, mouse_cfg.acceleration, mouse_cfg.accel_strength,
                                mouse_cfg.smoothing};
    const N64cMouseLook moved = n64c_mouse_process(&mouse_state, &tune, look_pixels_x, look_pixels_y, seconds);
    look_moved_x = moved.x;
    look_moved_y = moved.y;
}

/* Each player's table: gamepad slots from that player's own binds, keyboard and mouse slots from the one keyboard and
 * mouse scheme (the keyboard and mouse slots of the first player's binds) for the player that device is assigned to.
 * A keyboard and mouse assigned to nobody still drives the menus through player 1. */
static int kbm_target_port(void)
{
    if (!n64c_in.assign.dev[0].connected) return -1;
    const int port = n64c_assign_kbm_port(&n64c_in.assign);
    return port >= 0 ? port : input_context != INPUT_GAME ? 0 : -1;
}

/* The table player p is sampled from: its gamepad slots from the pad that plays its port, its keyboard and mouse slots
 * from the one keyboard and mouse scheme when that device is assigned to p (target), else none. */
static void resolve_player_binds(int p, int scheme, const N64cPlayerBinds *kbm, int target, N64cPlayerBinds *out)
{
    n64c_binds_player_effective(&n64c_in.binds, p, scheme, out);
    n64c_input_route_kbm(out, p == target ? kbm : NULL);
    n64c_binds_compose_pad(&n64c_in.binds, n64c_input_port_pad_id(p), p, scheme, out);
}

static void resolve_input_binds(N64cBinds *effective, int scheme[N64C_PLAYERS])
{
    *effective = n64c_in.binds;
    N64cPlayerBinds kbm;
    const int target = kbm_target_port();
    n64c_binds_player_effective(&n64c_in.binds, 0, n64c_look_current_scheme(target >= 0 ? target : 0), &kbm);
    for (int p = 0; p < N64C_PLAYERS; ++p) {
        scheme[p] = n64c_look_current_scheme(p);
        resolve_player_binds(p, scheme[p], &kbm, target, &effective->player[p]);
    }
}

/* The cap of glyph on family's device of port, read from the table that port is sampled from. A keyboard prompt reads
 * the keyboard and mouse scheme, which only its assigned port is sampled with, so it reads that scheme whatever port it
 * names. */
static int port_prompt_cap(int port, int present, N64cInputFamily family, int glyph, N64cSteelCap *out,
                           N64cPromptNoun *noun)
{
    N64cPlayerBinds kbm, table;
    const int kbm_port = family == N64C_INPUT_FAMILY_KBM ? port : kbm_target_port();
    n64c_binds_player_effective(&n64c_in.binds, 0, n64c_look_current_scheme(kbm_port >= 0 ? kbm_port : 0), &kbm);
    resolve_player_binds(port, n64c_look_current_scheme(port), &kbm, kbm_port, &table);
    return n64c_steel_cap_for_player(present, family, (N64cPromptGlyph)glyph, &table, out, noun);
}

int n64c_input_player_prompt_cap(int port, int glyph, N64cSteelCap *out, N64cPromptNoun *noun)
{
    return port_prompt_cap(port, n64c_input_port_present(port), n64c_input_player_family(port), glyph, out, noun);
}

int n64c_input_menu_prompt_cap(int glyph, N64cSteelCap *out, N64cPromptNoun *noun)
{
    return port_prompt_cap(0, 1, n64c_input_menu_family(), glyph, out, noun);
}

static void drain_input(void)
{
    int count;
    const bool *keys = SDL_GetKeyboardState(&count);
    n64c_input_rig_log_drain((int)input_context, (int)input_focused);
    for (int key = 0; key < count && key < SDL_SCANCODE_COUNT; ++key)
        blocked_keys[key] |= keys && keys[key];
    blocked_mouse |= SDL_GetMouseState(NULL, NULL) | mouse_down;
    mouse_down = 0;
    memset(n64c_in.key_pressed, 0, sizeof n64c_in.key_pressed);
    memset(n64c_in.pad_pressed, 0, sizeof n64c_in.pad_pressed);
    mouse_pressed = 0;
    weapon_number_key = 0;
    n64c_in.mouse_dx = n64c_in.mouse_dy = 0;
    look_pixels_x = look_pixels_y = 0;
    look_moved_x = look_moved_y = 0;
    mouse_state = (N64cMouseState){0};
    n64c_input_wheel_reset();
    menu_gesture.active = 0;
    n64c_in.menu_activation.at = 0;
    n64c_menu_pointer_clear();
    n64c_input_pulse_reset();
    for (int p = 0; p < N64C_PLAYERS; ++p) {
        memset(pad_input[p].axes, 0, sizeof pad_input[p].axes);
        memset(pad_input[p].buttons, 0, sizeof pad_input[p].buttons);
        if (n64c_in.pads[p]) {
            pad_input[p].blocked_axes = (1u << SDL_GAMEPAD_AXIS_COUNT) - 1;
            for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; ++b)
                pad_input[p].blocked_buttons[b] |= SDL_GetGamepadButton(n64c_in.pads[p], (SDL_GamepadButton)b);
        }
        (void)n64c_input_rumble(p, 0);
        n64c_in.walk[p].latch.down = 0;
        n64c_look_clear(p);
        reset_weapon_input(p);
        n64c_input_publish(p, (OSContPad){0}, -1, false);
    }
}

/* A streamed Wayland seat may lose wl_keyboard while its pointer still owns the
 * game window. Do not treat a regular desktop keyboard focus loss as a grab. */
static bool window_focused(int context)
{
    if (input_background) return false;
    SDL_Window *keyboard = SDL_GetKeyboardFocus();
    if (keyboard) return keyboard == n64c_in.window;
    if (context != INPUT_GAME || SDL_GetMouseFocus() != n64c_in.window || SDL_HasKeyboard()) return false;
    const char *driver = SDL_GetCurrentVideoDriver();
    return driver && !strcmp(driver, "wayland");
}

static void sync_input_context(void)
{
    const unsigned serial = n64c_menu_input_serial();
    const int context = current_input_context();
    const bool focused = window_focused(context);
    if (context != (int)input_context || focused != input_focused || serial != input_context_serial) {
        input_context = context;
        input_focused = focused;
        input_context_serial = serial;
        drain_input();
    }
}

void n64c_input_ed_start_before_devices(void)
{
    refresh_pad_tuning();
    n64c_in.mouse_dx = n64c_in.mouse_dy = 0;
    look_pixels_x = look_pixels_y = 0;
    for (int p = 0; p < N64C_PLAYERS; ++p) n64c_look_clear(p);
    mouse_state = (N64cMouseState){0};
    look_moved_x = look_moved_y = 0;
    mouse_frame_ns = 0;
    mouse_raw_applied = -1;
    mouse_capture_suppress = false;
    /* Never synthesize relative motion from pointer warps while captured. */
    SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_WARP_MOTION, "0");
    register_gamepad_mappings();
}

void n64c_input_ed_start_after_devices(void)
{
    input_context = current_input_context();
    input_focused = window_focused(input_context);
    input_context_serial = n64c_menu_input_serial();
}

void n64c_input_ed_stop_mouse(void) { set_relative_mouse(false); }

void n64c_input_ed_stop_state(void)
{
    memset(blocked_keys, 0, sizeof blocked_keys);
    blocked_mouse = mouse_down = mouse_pressed = 0;
    mouse_capture_suppress = false;
    input_background = false;
    weapon_number_key = 0;
    for (int p = 0; p < N64C_PLAYERS; ++p) n64c_look_clear(p);
}

void n64c_input_ed_gesture_cancel(void) { menu_gesture.active = 0; }

void n64c_input_ed_capture_begin(void) { sync_input_context(); }

int n64c_input_ed_capture_cancels(int device, SDL_Scancode scancode)
{
    return scancode == SDL_SCANCODE_F10 || scancode == SDL_SCANCODE_AC_BACK ||
           (device != N64C_DEV_KEYBOARD && scancode == SDL_SCANCODE_ESCAPE);
}

int n64c_input_ed_capture_wheel(const SDL_Event *event, N64cBind *out)
{
    if (!event->wheel.y) return 0;
    const int up = (event->wheel.y > 0) != (event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED);
    *out = (N64cBind){N64C_BIND_MOUSE_BUTTON, 0, up ? N64C_MOUSE_WHEEL_UP : N64C_MOUSE_WHEEL_DOWN};
    return 1;
}

int n64c_input_ed_keyboard_default(N64cKeyboardTuning *out)
{
    /* No host override: the settings store is the source. */
    N64cControlSettings controls;
    NativeControls_Get(&controls);
    *out = (N64cKeyboardTuning){controls.keyboard.walk_mode, controls.keyboard.walk_speed,
                                controls.keyboard.wheel_key, controls.keyboard.wheel_pick,
                                controls.keyboard.wheel_cursor_speed, controls.keyboard.wheel_select,
                                controls.keyboard.number_keys};
    return 1;
}

unsigned n64c_input_ed_menu_button(int action)
{
    switch (action) {
    case N64C_ACT_MENU_UP: return N64C_PAD_UP;
    case N64C_ACT_MENU_DOWN: return N64C_PAD_DOWN;
    case N64C_ACT_MENU_LEFT: return N64C_PAD_LEFT;
    case N64C_ACT_MENU_RIGHT: return N64C_PAD_RIGHT;
    case N64C_ACT_MENU_CONFIRM: return N64C_PAD_A;
    case N64C_ACT_MENU_BACK: return N64C_PAD_B;
    case N64C_ACT_MENU_PAUSE: return N64C_PAD_START;
    default: return 0;
    }
}

int n64c_input_ed_key_blocked(int scancode) { return blocked_keys[scancode]; }

/* ---- menus and the pointer ---- */
void n64c_input_ed_cursor_select(void)
{
    if (n64c_in.menu_color_cursor) {
        /* A resize that changes the pixel scale rebuilds the cursor so its edges stay crisp. */
        const int scale = n64c_input_cursor_scale_now();
        if (scale != n64c_in.menu_cursor_scale) {
            SDL_Cursor *fresh = n64c_input_cursor_create(scale);
            if (fresh) {
                SDL_DestroyCursor(n64c_in.menu_color_cursor);
                n64c_in.menu_color_cursor = fresh;
                n64c_in.menu_cursor_scale = scale;
            }
        }
    }
    SDL_Cursor *cursor = n64c_in.menu_color_cursor && n64c_menu_cursor_stylized() ?
        n64c_in.menu_color_cursor : SDL_GetDefaultCursor();
    if (cursor && SDL_GetCursor() != cursor) SDL_SetCursor(cursor);
}

int n64c_input_ed_menu_uses_pointer(void)
{
    if (n64c_menu_current()) return 1;
    return n64c_menu_is_open();
}

void n64c_input_ed_send_page_pointer(enum N64cPointerPage page, N64cMenuPointer pointer)
{
    (void)page;
    n64c_menu_pointer_options(pointer);
}

static enum N64cPointerPage menu_pointer_page(void)
{
    return n64c_menu_is_open() ? N64C_POINTER_OPTIONS : N64C_POINTER_GAME;
}

static int pointer_action(int code)
{
    const N64cBind input = {N64C_BIND_MOUSE_BUTTON, 0, (short)code};
    static const int actions[] = {N64C_ACT_MENU_BACK, N64C_ACT_MENU_CONFIRM,
                                  N64C_ACT_MENU_UP, N64C_ACT_MENU_DOWN,
                                  N64C_ACT_MENU_LEFT, N64C_ACT_MENU_RIGHT};
    for (size_t i = 0; i < sizeof actions / sizeof *actions; ++i)
        for (int p = 0; p < N64C_PLAYERS; ++p)
            for (int s = N64C_DEV_MOUSE * N64C_SLOTS_PER_DEVICE; s < N64C_SLOT_COUNT; ++s)
                if (n64c_bind_equal(&n64c_in.binds.player[p].slot[actions[i]][s], &input))
                    return actions[i];
    return -1;
}

static int menu_pointer_event(const SDL_Event *event)
{
    const int menu = n64c_input_ed_menu_uses_pointer();
    if (!menu || ((!input_focused && SDL_GetMouseFocus() != n64c_in.window) ||
                  SDL_GetWindowRelativeMouseMode(n64c_in.window))) {
        menu_gesture.active = 0;
        return 0;
    }

    const enum N64cPointerPage page = menu_pointer_page();
    const unsigned epoch = n64c_menu_pointer_epoch();
    if (input_context_serial != n64c_menu_input_serial()) return 1;
    if (menu_gesture.active && (menu_gesture.page != page || menu_gesture.epoch != epoch))
        menu_gesture.active = 0;
    int width = 0, height = 0;
    N64cMenuPointer pointer = {0};
    int steps = 1;
    int down = 0, up = 0, motion = 0;
    switch (event->type) {
    case SDL_EVENT_MOUSE_MOTION:
        if (event->motion.which == SDL_TOUCH_MOUSEID) return 1;
        if (menu_gesture.active && menu_gesture.mouse_id != event->motion.which) return 1;
        pointer = (N64cMenuPointer){event->motion.x, event->motion.y, N64C_POINTER_HOVER};
        motion = 1;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (event->button.which == SDL_TOUCH_MOUSEID) return 1;
        if (n64c_in.capture.state) return 0;
        {
            const int action = pointer_action(event->button.button);
            if (action != N64C_ACT_MENU_CONFIRM && action != N64C_ACT_MENU_BACK) return 0;
            down = action == N64C_ACT_MENU_CONFIRM;
        }
        if (menu_gesture.active && down) return 1;
        pointer = (N64cMenuPointer){event->button.x, event->button.y, down ? N64C_POINTER_HOVER : N64C_POINTER_BACK};
        if (!down) menu_gesture.active = 0;
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event->button.which == SDL_TOUCH_MOUSEID) return 1;
        if (pointer_action(event->button.button) != N64C_ACT_MENU_CONFIRM) return 0;
        if (menu_gesture.mouse_button != event->button.button) return 1;
        if (!menu_gesture.active || menu_gesture.mouse_id != event->button.which) return 1;
        up = 1;
        pointer = (N64cMenuPointer){event->button.x, event->button.y, N64C_POINTER_HOVER};
        break;
    case SDL_EVENT_MOUSE_WHEEL: {
        if (event->wheel.which == SDL_TOUCH_MOUSEID) return 1;
        if (n64c_in.capture.state) return 0;
        if (!event->wheel.y) {
            if (!event->wheel.x || page != N64C_POINTER_GAME) return 1;
            const int right = (event->wheel.x > 0) != (event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED);
            pointer = (N64cMenuPointer){event->wheel.mouse_x, event->wheel.mouse_y,
                right ? N64C_POINTER_STEP_RIGHT : N64C_POINTER_STEP_LEFT};
            steps = n64c_input_wheel_steps(event->wheel.x);
            break;
        }
        const int positive = (event->wheel.y > 0) != (event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED);
        steps = n64c_input_wheel_steps(event->wheel.y);
        const int action = pointer_action(positive ? N64C_MOUSE_WHEEL_UP : N64C_MOUSE_WHEEL_DOWN);
        enum N64cPointerAction direction;
        switch (action) {
        case N64C_ACT_MENU_UP: direction = N64C_POINTER_WHEEL_UP; break;
        case N64C_ACT_MENU_DOWN: direction = N64C_POINTER_WHEEL_DOWN; break;
        case N64C_ACT_MENU_LEFT: direction = N64C_POINTER_STEP_LEFT; break;
        case N64C_ACT_MENU_RIGHT: direction = N64C_POINTER_STEP_RIGHT; break;
        case N64C_ACT_MENU_CONFIRM: direction = N64C_POINTER_CONFIRM; steps = 1; break;
        case N64C_ACT_MENU_BACK: direction = N64C_POINTER_BACK; steps = 1; break;
        default: return 0;
        }
        pointer = (N64cMenuPointer){event->wheel.mouse_x, event->wheel.mouse_y, direction};
        break;
    }
    default:
        return 0;
    }
    SDL_GetWindowSize(n64c_in.window, &width, &height);
    if (n64c_in.capture.state) return 0;
    n64c_input_menu_cursor(n64c_menu_pointer_cursor_visible());
    if (width <= 0 || height <= 0) return 1;
    if (down) {
        if (!n64c_menu_pointer_armed()) return 1;
        if (menu_gesture.active) return 1;
        menu_gesture.active = 1;
        menu_gesture.drag_axis = 0;
        menu_gesture.mouse_id = event->button.which;
        menu_gesture.mouse_button = event->button.button;
        menu_gesture.page = page;
        menu_gesture.epoch = epoch;
        menu_gesture.x = pointer.x;
        menu_gesture.y = pointer.y;
        /* A slider takes hold at the press, not at the release a click is made of. Only the game's menus have them, and
         * only a pointer resting on one makes this a slider's gesture: every other press waits for its release. */
        menu_gesture.slide = page == N64C_POINTER_GAME && n64c_menu_pointer_slider_hovered();
        if (menu_gesture.slide) {
            pointer.action = N64C_POINTER_PRESS;
            n64c_input_send_menu_pointer(page, pointer, epoch, width, height, 1);
        } else if (page == N64C_POINTER_GAME) {
            /* The menu learns what is under the press when it goes down, so a press that came with no move ahead of it
             * focuses its row and a slider under it is known before the release. */
            n64c_input_send_menu_pointer(page, pointer, epoch, width, height, 1);
        }
        return 1;
    }
    const N64cMenuRect view = n64c_menu_pointer_rect(page);
    const float step_width = fmaxf(MENU_MIN_DRAG_PIXELS, width * MENU_DRAG_STEP_FRACTION *
                                   (page == N64C_POINTER_GAME ? view.width : 1.0f));
    const float step_height = fmaxf(MENU_MIN_DRAG_PIXELS, view.height * height * MENU_DRAG_STEP_FRACTION);
    if (motion && menu_gesture.active) {
        enum { DRAG_X = 1, DRAG_Y };
        /* Every move of a held slider reaches it at the cursor's own place, however far the cursor leaves the bar. */
        if (menu_gesture.slide) {
            const N64cMenuPointer drag = {pointer.x, pointer.y, N64C_POINTER_DRAG};
            n64c_input_send_menu_pointer(page, drag, epoch, width, height, 1);
            return 1;
        }
        if (!menu_gesture.drag_axis) {
            const float dx = fabsf(pointer.x - menu_gesture.x) / step_width;
            const float dy = fabsf(pointer.y - menu_gesture.y) / step_height;
            if (dx < 1 && dy < 1) return 1;
            menu_gesture.drag_axis = dx >= dy ? DRAG_X : DRAG_Y;
            menu_gesture.step = dx >= dy ? menu_gesture.x : menu_gesture.y;
        }
        const int horizontal = menu_gesture.drag_axis == DRAG_X;
        if (!horizontal && page != N64C_POINTER_GAME) return 1;
        const float size = horizontal ? step_width : step_height;
        const float delta = ((horizontal ? pointer.x : pointer.y) - menu_gesture.step) / size;
        if (fabsf(delta) < 1) return 1;
        steps = n64c_input_wheel_steps(delta);
        menu_gesture.step += (delta > 0 ? 1 : -1) * steps * size;
        pointer = (N64cMenuPointer){menu_gesture.x, menu_gesture.y,
            horizontal ? (delta > 0 ? N64C_POINTER_STEP_RIGHT : N64C_POINTER_STEP_LEFT) :
                         (delta > 0 ? N64C_POINTER_STEP_DOWN : N64C_POINTER_STEP_UP)};
    }
    if (up) {
        if (!menu_gesture.active) return 1;
        menu_gesture.active = 0;
        if (menu_gesture.slide) {
            const N64cMenuPointer release = {pointer.x, pointer.y, N64C_POINTER_RELEASE};
            menu_gesture.slide = 0;
            n64c_input_send_menu_pointer(page, release, epoch, width, height, 1);
            return 1;
        }
        if (menu_gesture.drag_axis || fabsf(pointer.x - menu_gesture.x) >= step_width ||
            fabsf(pointer.y - menu_gesture.y) >= step_height)
            return 1;
        pointer = (N64cMenuPointer){menu_gesture.x, menu_gesture.y, N64C_POINTER_CONFIRM};
    }
    if (pointer.action == N64C_POINTER_CONFIRM || pointer.action == N64C_POINTER_BACK) {
        const Uint64 timestamp = event->common.timestamp ? event->common.timestamp : SDL_GetTicksNS();
        const Uint64 device =
            event->type == SDL_EVENT_MOUSE_WHEEL ? (Uint64)event->wheel.which : (Uint64)event->button.which;
        const int mirror = n64c_in.menu_activation.at && n64c_in.menu_activation.device != device &&
            timestamp >= n64c_in.menu_activation.at &&
            timestamp - n64c_in.menu_activation.at < SDL_MS_TO_NS(MENU_MIRROR_WINDOW_MS);
        if (!mirror && n64c_input_send_menu_pointer(page, pointer, epoch, width, height, steps))
            n64c_in.menu_activation.at = timestamp, n64c_in.menu_activation.device = device;
    } else n64c_input_send_menu_pointer(page, pointer, epoch, width, height, steps);
    return 1;
}

/* ---- events ---- */
static bool blocked_pad_press(const SDL_GamepadButtonEvent *event)
{
    for (int port = 0; port < N64C_PLAYERS; ++port)
        if (n64c_in.pads[port] && SDL_GetGamepadID(n64c_in.pads[port]) == event->which)
            return pad_input[port].blocked_buttons[event->button];
    return false;
}

static bool pad_nintendo_confirm(SDL_JoystickID which)
{
    for (int port = 0; port < N64C_PLAYERS; ++port)
        if (n64c_in.pads[port] && SDL_GetGamepadID(n64c_in.pads[port]) == which)
            return pad_input[port].nintendo_confirm;
    return false;
}

static void title_press(const SDL_Event *event)
{
    switch (event->type) {
    case SDL_EVENT_KEY_DOWN: {
        const SDL_Scancode key = n64c_input_key_scancode(event);
        if (event->key.repeat || ((unsigned)key < SDL_SCANCODE_COUNT && blocked_keys[key])) return;
        break;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (event->button.which == SDL_TOUCH_MOUSEID) return;
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if (event->gbutton.button == SDL_GAMEPAD_BUTTON_NORTH) return;
        if (pad_nintendo_confirm(event->gbutton.which) &&
            (event->gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH ||
             event->gbutton.button == SDL_GAMEPAD_BUTTON_WEST)) return;
        break;
    default:
        return;
    }
    n64c_menu_title_press(input_context_serial);
}

void n64c_input_background_pause(void)
{
    input_background = true;
    input_focused = false;
    if (!n64c_in.window) return;
    set_relative_mouse(false);
    drain_input();
    n64c_menu_pointer_pad_input();
    n64c_input_menu_cursor(0);
}

void n64c_input_background_resume(void)
{
    input_background = false;
    mouse_frame_ns = 0;
    if (!n64c_in.window) return;
    sync_input_context();
}

void n64c_input_event(const SDL_Event *event)
{
    if (!n64c_in.window) return;
    /* The in game console comes first: while it is open its keys and typed text never reach the game's controls. */
    if ((event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_TEXT_INPUT) && n64c_input_console_offer(event)) return;
    if (event->type == SDL_EVENT_WILL_ENTER_BACKGROUND || event->type == SDL_EVENT_DID_ENTER_BACKGROUND) {
        n64c_input_background_pause();
        return;
    }
    if (event->type == SDL_EVENT_WILL_ENTER_FOREGROUND) {
        input_background = true;
        return;
    }
    if (event->type == SDL_EVENT_DID_ENTER_FOREGROUND) {
        n64c_input_background_resume();
        return;
    }
    n64c_input_menu_pad_input(event);
    sync_input_context();
    n64c_input_note_kbm_event(event);
    if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        set_relative_mouse(false);
        drain_input();
        mouse_down = 0;
        n64c_menu_pointer_clear();
        n64c_menu_pointer_pad_input();
        n64c_input_menu_cursor(0);
        return;
    }
    if (event->type == SDL_EVENT_WINDOW_FOCUS_GAINED) {
        const Uint32 held = SDL_GetMouseState(NULL, NULL);
        mouse_down &= held;
        blocked_mouse &= held;
        if (input_context == INPUT_GAME) {
            mouse_capture_suppress = true;
            reset_mouse_motion_buffer();
        }
    }
    const int pointer_menu = n64c_input_ed_menu_uses_pointer();
    /* Real mouse motion over the menu shows the cursor. It does not wait on keyboard focus, which a streamed or remote
     * window may never hold, and a motion with no movement is no motion. */
    if (pointer_menu && event->type == SDL_EVENT_MOUSE_MOTION && event->motion.which != SDL_TOUCH_MOUSEID &&
        (event->motion.xrel != 0 || event->motion.yrel != 0) && !SDL_GetWindowRelativeMouseMode(n64c_in.window))
        n64c_menu_pointer_motion();
    /* A press or a wheel turn of a real mouse is the mouse in use as much as a move is. A menu that opens under a resting
     * mouse, or one a key press just handed back to the pad, takes the very first click instead of swallowing it. */
    else if (pointer_menu && !SDL_GetWindowRelativeMouseMode(n64c_in.window) &&
             ((event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.which != SDL_TOUCH_MOUSEID) ||
              (event->type == SDL_EVENT_MOUSE_WHEEL && event->wheel.which != SDL_TOUCH_MOUSEID)))
        n64c_menu_pointer_motion();
    const bool game_mouse = input_context == INPUT_GAME && input_focused;
    const bool mouse_click = event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && event->button.which != SDL_TOUCH_MOUSEID;
    if (!game_mouse) {
        set_relative_mouse(false);
    } else if (mouse_click || event->type == SDL_EVENT_WINDOW_FOCUS_GAINED) {
        N64cBinds effective;
        int scheme[N64C_PLAYERS];
        resolve_input_binds(&effective, scheme);
        set_relative_mouse(n64c_binds_has_mouse(&effective));
    }
    n64c_input_menu_cursor(pointer_menu && n64c_menu_pointer_cursor_visible());
    if (event->type == SDL_EVENT_KEY_UP) {
        const SDL_Scancode key = n64c_input_key_scancode(event);
        if ((unsigned)key < SDL_SCANCODE_COUNT) blocked_keys[key] = false;
    }
    if ((event->type == SDL_EVENT_MOUSE_BUTTON_DOWN || event->type == SDL_EVENT_MOUSE_BUTTON_UP) &&
        event->button.which != SDL_TOUCH_MOUSEID && event->button.button > 0 && event->button.button <= 32) {
        const Uint32 mask = SDL_BUTTON_MASK(event->button.button);
        if (event->type == SDL_EVENT_MOUSE_BUTTON_UP) {
            const Uint32 blocked = blocked_mouse & mask;
            blocked_mouse &= ~mask;
            mouse_down &= ~mask;
            if (blocked) return;
        } else {
            const Uint32 already_down = mouse_down & mask;
            mouse_down |= mask;
            if (already_down || (blocked_mouse & mask)) return;
        }
    }
    const bool device_hotplug =
        event->type == SDL_EVENT_GAMEPAD_ADDED || event->type == SDL_EVENT_GAMEPAD_REMOVED ||
        event->type == SDL_EVENT_KEYBOARD_ADDED || event->type == SDL_EVENT_KEYBOARD_REMOVED ||
        event->type == SDL_EVENT_MOUSE_ADDED || event->type == SDL_EVENT_MOUSE_REMOVED;
    if (!input_focused && !device_hotplug)
        return;
    if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
        (event->gbutton.button >= SDL_GAMEPAD_BUTTON_COUNT || blocked_pad_press(&event->gbutton))) return;
    if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN)
        n64c_input_rig_log_pad_button((unsigned)event->gbutton.which, (int)event->gbutton.button, (int)input_context);
    if (input_context == INPUT_TITLE && !device_hotplug && event->type != SDL_EVENT_GAMEPAD_BUTTON_UP) {
        title_press(event);
        return;
    }
    if (menu_pointer_event(event)) return;
    if (event->type == SDL_EVENT_KEY_DOWN && n64c_input_name_entry_offer_key(event)) {
        /* Feel quirk kept: the entry's own keys end with the game frame that takes them, as on the N64 pad. Quirk
         * erased: the held key reads as a fresh Yes or No press once the entry ends (the game takes keys about 30 times
         * a second, the window samples at the display rate, so at 165 Hz the key outlives the entry for several
         * samples and the next prompt answered itself). Hold the key out of the binds until it is released (issue 5). */
        const SDL_Scancode taken = n64c_input_key_scancode(event);
        if ((unsigned)taken < SDL_SCANCODE_COUNT) blocked_keys[taken] = true;
        return;
    }
    if (event->type == SDL_EVENT_KEY_DOWN) {
        const SDL_Scancode key = n64c_input_key_scancode(event);
        if (!event->key.repeat && key > 0 && key < SDL_SCANCODE_COUNT &&
            SDL_GetKeyboardFocus() == n64c_in.window && n64c_in.capture.state != 1
            && !blocked_keys[key])
            n64c_in.key_pressed[key] = true;
        if (input_context == INPUT_GAME && !event->key.repeat && key >= SDL_SCANCODE_1 && key <= SDL_SCANCODE_0 &&
            n64c_in.key_pressed[key])
            weapon_number_key = key - SDL_SCANCODE_1 + 1;
    }
    const int devices = n64c_input_event_devices(event);
    if (devices == N64C_EVENT_OPEN) {
        if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && n64c_in.capture.state != 1) {
            n64c_input_pad_press(event);
        } else if (event->type == SDL_EVENT_GAMEPAD_BUTTON_UP) {
            const int button = event->gbutton.button;
            for (int p = 0; p < N64C_PLAYERS; ++p)
                if (button >= 0 && button < SDL_GAMEPAD_BUTTON_COUNT && n64c_in.pads[p] &&
                    SDL_GetGamepadID(n64c_in.pads[p]) == event->gbutton.which)
                    pad_input[p].blocked_buttons[button] = false;
        } else if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && n64c_in.capture.state == 0 &&
                   event->button.which != SDL_TOUCH_MOUSEID && event->button.button > 0 && event->button.button <= 32) {
            mouse_pressed |= SDL_BUTTON_MASK(event->button.button);
        } else if (event->type == SDL_EVENT_MOUSE_WHEEL && n64c_in.capture.state == 0 &&
                   event->wheel.which != SDL_TOUCH_MOUSEID && event->wheel.y) {
            n64c_input_wheel_push(event);
        } else if (event->type == SDL_EVENT_MOUSE_MOTION) {
            if (event->motion.which == SDL_TOUCH_MOUSEID) return;
            if (input_context == INPUT_GAME) {
                if (!SDL_GetWindowRelativeMouseMode(n64c_in.window) || mouse_capture_suppress) return;
                look_pixels_x += event->motion.xrel;
                look_pixels_y += event->motion.yrel;
            }
            /* Raw counts are fractional: carry the fraction, never truncate it away. */
            n64c_in.mouse_dx += n64c_mouse_whole_counts(&mouse_carry_x, event->motion.xrel);
            n64c_in.mouse_dy += n64c_mouse_whole_counts(&mouse_carry_y, event->motion.yrel);
        }
    }
    if (n64c_in.capture.state == 1) n64c_input_capture_event(event);
}

/* ---- sampling ---- */
int n64c_input_ed_axis_level(const InputSample *sample, const N64cBind *bind)
{
    if ((unsigned)bind->code >= SDL_GAMEPAD_AXIS_COUNT) return 0;
    return pad_input[sample->port].axes[bind->code] * bind->dir;
}

int n64c_input_ed_digital_down(const InputSample *sample, const N64cBind *bind)
{
    switch (bind->kind) {
    case N64C_BIND_KEY:
        if (n64c_input_name_entry_scancode(bind->code)) return 0;
        return sample->has_focus && sample->keys && bind->code > 0 && bind->code < sample->key_count &&
               bind->code < SDL_SCANCODE_COUNT && !blocked_keys[bind->code] &&
               (sample->keys[bind->code] || n64c_in.key_pressed[bind->code]);
    case N64C_BIND_PAD_BUTTON:
        return (unsigned)bind->code < SDL_GAMEPAD_BUTTON_COUNT && pad_input[sample->port].buttons[bind->code];
    case N64C_BIND_MOUSE_BUTTON:
        if (!sample->has_focus) return 0;
        if (bind->code == N64C_MOUSE_WHEEL_UP || bind->code == N64C_MOUSE_WHEEL_DOWN)
            return n64c_in.wheel_pressed[bind->code - N64C_MOUSE_WHEEL_UP];
        return bind->code > 0 && bind->code <= 32 && (sample->mouse_mask & ((Uint32)1 << (bind->code - 1)));
    default: return 0;
    }
}

int n64c_input_ed_mouse_level(const InputSample *sample, const N64cBind *bind)
{
    int pixels = (bind->code ? n64c_in.mouse_dy : n64c_in.mouse_dx) * bind->dir;
    return sample->has_focus && pixels > 0
               ? (int)lround((double)pixels * n64c_mouse_sensitivity_scale(mouse_cfg.sensitivity))
               : 0;
}

typedef struct {
    float axis, digital;
    double mouse, pixels;
} DirectionLevel;

static DirectionLevel direction_level(const InputSample *sample, const N64cBind slots[N64C_SLOT_COUNT],
                                      const N64cBind *mouse_slots)
{
    DirectionLevel result = {0};
    double mouse_x = 0, mouse_y = 0, pixels_x = 0, pixels_y = 0;
    for (int s = 0; s < N64C_SLOT_COUNT; ++s) {
        const N64cBind *bind = &slots[s];
        if (bind->kind == N64C_BIND_PAD_AXIS) {
            const float level = (float)n64c_input_ed_axis_level(sample, bind) / (bind->dir < 0 ? 32768.0f : 32767.0f);
            if (level > result.axis) result.axis = level;
        } else if (n64c_input_ed_digital_down(sample, bind)) {
            result.digital = 1.0f;
        }
        if (!mouse_slots) continue;
        const N64cBind *mouse[] = {bind, &mouse_slots[s]};
        for (size_t i = 0; i < sizeof mouse / sizeof *mouse; ++i) {
            if (mouse[i]->kind != N64C_BIND_MOUSE_LOOK) continue;
            const double pixels = (mouse[i]->code ? look_pixels_y : look_pixels_x) * mouse[i]->dir;
            const double moved = (mouse[i]->code ? look_moved_y : look_moved_x) * mouse[i]->dir;
            double *best_pixels = mouse[i]->code ? &pixels_y : &pixels_x;
            double *best = mouse[i]->code ? &mouse_y : &mouse_x;
            if (pixels > *best_pixels) *best_pixels = pixels;
            if (moved > *best) *best = moved;
        }
    }
    result.pixels = pixels_x + pixels_y;
    result.mouse = (mouse_cfg.invert_y ? mouse_x - mouse_y : mouse_x + mouse_y) *
                   n64c_mouse_sensitivity_scale(mouse_cfg.sensitivity);
    return result;
}

static N64cStick radial_stick(float x, float y, float deadzone)
{
    const float length = sqrtf(x * x + y * y);
    if (deadzone >= 1.0f || length <= deadzone) return (N64cStick){0};
    const float magnitude = (fminf(length, 1.0f) - deadzone) / (1.0f - deadzone);
    const float scale = magnitude / length;
    return (N64cStick){x * scale, y * scale};
}

/* The move or look stick of a port. The pad's dead zones, shape and curve shape the analog part. The keys and buttons
 * stay linear. The vertical ratio and invert are applied by the caller after the merge. */
static N64cStick stick_vector(const DirectionLevel directions[4], int port, bool look)
{
    const float ax = directions[3].axis - directions[2].axis, ay = directions[0].axis - directions[1].axis;
    const N64cPadVec shaped = look ? n64c_padproc_look_shape(&pad_tuning[port], ax, ay)
                                   : n64c_padproc_move(&pad_tuning[port], ax, ay);
    const N64cStick analog = {shaped.x, shaped.y};
    const N64cStick digital = radial_stick(directions[3].digital - directions[2].digital,
                                          directions[0].digital - directions[1].digital, 0);
    return radial_stick(fabsf(digital.x) > fabsf(analog.x) ? digital.x : analog.x,
                        fabsf(digital.y) > fabsf(analog.y) ? digital.y : analog.y, 0);
}

static void sample_gamepad(int port, bool modern)
{
    if (!n64c_in.pads[port]) return;
    for (int button = 0; button < SDL_GAMEPAD_BUTTON_COUNT; ++button) {
        const bool down = SDL_GetGamepadButton(n64c_in.pads[port], (SDL_GamepadButton)button);
        const bool pressed = n64c_in.pad_pressed[port][button];
        pad_input[port].buttons[button] = (down || pressed) && !pad_input[port].blocked_buttons[button];
        pad_input[port].blocked_buttons[button] &= down || pressed;
    }
    Sint16 axes[SDL_GAMEPAD_AXIS_COUNT];
    for (int axis = 0; axis < SDL_GAMEPAD_AXIS_COUNT; ++axis)
        axes[axis] = SDL_GetGamepadAxis(n64c_in.pads[port], (SDL_GamepadAxis)axis);
    if (pad_tuning[port].stick_layout) {
        /* Southpaw: the left stick looks and the right stick moves. */
        const Sint16 left_x = axes[SDL_GAMEPAD_AXIS_LEFTX], left_y = axes[SDL_GAMEPAD_AXIS_LEFTY];
        axes[SDL_GAMEPAD_AXIS_LEFTX] = axes[SDL_GAMEPAD_AXIS_RIGHTX];
        axes[SDL_GAMEPAD_AXIS_LEFTY] = axes[SDL_GAMEPAD_AXIS_RIGHTY];
        axes[SDL_GAMEPAD_AXIS_RIGHTX] = left_x;
        axes[SDL_GAMEPAD_AXIS_RIGHTY] = left_y;
    }
    Uint32 radial_axes = 0;
    if (modern) {
        const int horizontal[] = {SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_RIGHTX};
        const int vertical[] = {SDL_GAMEPAD_AXIS_LEFTY, SDL_GAMEPAD_AXIS_RIGHTY};
        for (size_t stick = 0; stick < sizeof horizontal / sizeof *horizontal; ++stick) {
            const int x = horizontal[stick], y = vertical[stick];
            const Uint32 mask = (1u << x) | (1u << y);
            radial_axes |= mask;
            const float dx = axes[x], dy = axes[y];
            const float dead = (float)(stick == 0 ? move_dead_raw(port) : look_dead_raw(port));
            if (dx * dx + dy * dy <= dead * dead)
                pad_input[port].blocked_axes &= ~mask;
        }
    }
    for (int axis = 0; axis < SDL_GAMEPAD_AXIS_COUNT; ++axis) {
        const Uint32 mask = 1u << axis;
        if (pad_input[port].aliased_triggers & mask) {
            pad_input[port].blocked_axes &= ~mask;
            pad_input[port].axes[axis] = 0;
            continue;
        }
        Sint16 raw = axes[axis];
        const bool trigger = axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
        if (trigger && raw < 0) raw = 0;
        const int dead = trigger ? trigger_raw(port)
                                 : (axis == SDL_GAMEPAD_AXIS_RIGHTX || axis == SDL_GAMEPAD_AXIS_RIGHTY
                                        ? look_dead_raw(port)
                                        : move_dead_raw(port));
        if (!(radial_axes & mask) && abs(raw) <= dead) pad_input[port].blocked_axes &= ~mask;
        pad_input[port].axes[axis] = (pad_input[port].blocked_axes & mask) ? 0 : raw;
    }
}

static bool menu_bind_used(const N64cPlayerBinds *player, const N64cBind *bind)
{
    for (int action = N64C_ACT_MENU_UP; action < N64C_ALL_ACT_COUNT; ++action)
        for (int s = 0; s < N64C_SLOT_COUNT; ++s)
            if (n64c_bind_equal(&player->slot[action][s], bind)) return true;
    return false;
}

static bool android_back_down(const InputSample *sample)
{
    if (n64c_input_name_entry_scancode(SDL_SCANCODE_AC_BACK)) return false;
    return sample->has_focus && !blocked_keys[SDL_SCANCODE_AC_BACK] &&
           ((sample->keys && SDL_SCANCODE_AC_BACK < sample->key_count && sample->keys[SDL_SCANCODE_AC_BACK]) ||
            n64c_in.key_pressed[SDL_SCANCODE_AC_BACK]);
}

static OSContPad sample_menu(const InputSample *sample, const N64cPlayerBinds *player, bool cheat_buttons)
{
    N64cPlayerBinds menu_binds = *player;
    n64c_binds_back_takes_pause(&menu_binds);
    OSContPad pad = {0};
    for (int action = N64C_ACT_MENU_UP; action < N64C_ALL_ACT_COUNT; ++action) {
        N64cBind slots[N64C_SLOT_COUNT];
        memcpy(slots, menu_binds.slot[action], sizeof slots);
        /* Button clicks and wheel gestures that target a row are delivered by the pointer path. */
        if (action == N64C_ACT_MENU_CONFIRM || action == N64C_ACT_MENU_BACK || action == N64C_ACT_MENU_PAUSE) {
            for (int s = N64C_DEV_MOUSE * N64C_SLOTS_PER_DEVICE; s < N64C_SLOT_COUNT; ++s)
                if (slots[s].kind == N64C_BIND_MOUSE_BUTTON) slots[s] = (N64cBind){0};
        }
        if (n64c_input_action_level(sample, slots, action, STICK_MAX)) pad.button |= (u16)n64c_action_button(action);
    }
    if (sample->port == 0 && android_back_down(sample)) pad.button |= N64C_PAD_B;
    /* Frontend menus (Trial Catalog OPTIONS, Character SKIN, Equipment DEFAULT, Arena OPTIONS, Bot RANK) draw
     * N64C_PROMPT_OPTION (TAB on keyboard, North face button on standard pads, C-Up on N64) and listen for menu
     * button event 10 with control 0 (N64C_PAD_CUP). Emit N64C_PAD_CUP when those inputs are not rebound to another
     * menu action. */
    {
        const bool kbm = sample->port == kbm_target_port();
        const N64cBind opt_key = {N64C_BIND_KEY, 0, SDL_SCANCODE_TAB};
        const N64cBind opt_pad = {N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_NORTH};
        N64cBind slots[N64C_SLOT_COUNT] = {{0}};
        if (kbm && !menu_bind_used(&menu_binds, &opt_key)) slots[0] = opt_key;
        if (kbm && menu_binds.slot[N64C_ACT_CUP][0].kind == N64C_BIND_KEY &&
            !menu_bind_used(&menu_binds, &menu_binds.slot[N64C_ACT_CUP][0]))
            slots[1] = menu_binds.slot[N64C_ACT_CUP][0];
        if (!menu_bind_used(&menu_binds, &opt_pad)) slots[2] = opt_pad;
        for (int s = N64C_DEV_GAMEPAD * N64C_SLOTS_PER_DEVICE; s < (N64C_DEV_GAMEPAD + 1) * N64C_SLOTS_PER_DEVICE; ++s) {
            const N64cBind b = menu_binds.slot[N64C_ACT_CUP][s];
            if (b.kind == N64C_BIND_PAD_BUTTON && !n64c_bind_equal(&b, &opt_pad) && !menu_bind_used(&menu_binds, &b)) {
                slots[3] = b;
                break;
            }
        }
        if (n64c_input_action_level(sample, slots, N64C_ACT_CUP, STICK_MAX)) pad.button |= N64C_PAD_CUP;
    }
    if (cheat_buttons) {
        /* The Cheats screen declares it needs raw buttons (n64c_screens.h). It unlocks on DOWN + L + R + CLEFT + CRIGHT (0x433). Emit L, R, CLEFT
         * and CRIGHT on that screen regardless of in-game scheme so gamepad and keyboard match. */
        static const struct {
            int action;
            N64cBind key;
            N64cBind pad[2];
        } extra[] = {
            {N64C_ACT_L, {N64C_BIND_KEY, 0, SDL_SCANCODE_A},
             {{N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER}, {0}}},
            {N64C_ACT_R, {N64C_BIND_KEY, 0, SDL_SCANCODE_S},
             {{N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER}, {0}}},
            {N64C_ACT_CLEFT, {N64C_BIND_KEY, 0, SDL_SCANCODE_J},
             {{N64C_BIND_PAD_AXIS, -1, SDL_GAMEPAD_AXIS_RIGHTX},
              {N64C_BIND_PAD_BUTTON, 0, SDL_GAMEPAD_BUTTON_WEST}}},
            {N64C_ACT_CRIGHT, {N64C_BIND_KEY, 0, SDL_SCANCODE_L},
             {{N64C_BIND_PAD_AXIS, 1, SDL_GAMEPAD_AXIS_RIGHTX}, {0}}},
        };
        const bool kbm = sample->port == kbm_target_port();
        for (size_t i = 0; i < sizeof extra / sizeof *extra; ++i) {
            N64cBind slots[N64C_SLOT_COUNT] = {{0}};
            if (kbm) slots[0] = extra[i].key;
            slots[2] = extra[i].pad[0];
            slots[3] = extra[i].pad[1];
            if (n64c_input_action_level(sample, slots, extra[i].action, STICK_MAX))
                pad.button |= (u16)n64c_action_button(extra[i].action);
        }
    }
    return pad;
}

/* The wheel action (A) split by device: the keyboard and mouse slots go through the wheel key modes of the keyboard
 * settings, a gamepad slot keeps the plain hold. */
typedef struct { bool kbm, pad; } WheelSource;

static WheelSource wheel_source(const InputSample *sample, const N64cPlayerBinds *player)
{
    N64cBind kbm[N64C_SLOT_COUNT] = {{0}}, gamepad[N64C_SLOT_COUNT] = {{0}};
    for (int s = 0; s < N64C_SLOT_COUNT; ++s)
        (n64c_bind_slot_device(s) == N64C_DEV_GAMEPAD ? gamepad : kbm)[s] = player->slot[N64C_ACT_A][s];
    return (WheelSource){n64c_input_action_level(sample, kbm, N64C_ACT_A, STICK_MAX) != 0,
                         n64c_input_action_level(sample, gamepad, N64C_ACT_A, STICK_MAX) != 0};
}

static bool sample_weapon_input(int port, OSContPad *pad, N64cModernInput *modern, N64cStick aim, N64cMouseLook pixels,
                                WheelSource source, bool click, bool cancel)
{
    const N64cKeyboardTuning *tuning = &n64c_in.keyboard_tuning;
    const N64cWheelStep step = n64c_wheel_key_step(&wheel_key[port], tuning, source.kbm, click, cancel);
    const bool held = step.held || source.pad;
    n64c_input_rig_log_wheel(port, source.kbm, held, tuning->wheel_key);
    const bool keys = step.held && tuning->wheel_pick == N64C_WHEEL_PICK_KEYS;
    pad->button &= ~N64C_PAD_A;
    /* An open toggle wheel and the click that picked do not also fire. */
    if (step.click_used || (step.held && tuning->wheel_key == N64C_WHEEL_KEY_TOGGLE)) pad->button &= N64C_PAD_START;
    N64cStick pick = aim;
    if (keys) {
        /* The direction of the movement keys, whatever walk speed scales them to. */
        const float length = hypotf(modern->move.x, modern->move.y);
        pick = length > 0 ? (N64cStick){modern->move.x / length, modern->move.y / length} : (N64cStick){0};
        modern->move = (N64cStick){0};
        pad->stick_x = pad->stick_y = 0;
    }
    const float gain = n64c_wheel_cursor_gain(tuning);
    pthread_mutex_lock(&n64c_in.snapshot_mutex);
    N64cWeaponInput *input = &weapon_input[port];
    const bool opening = held && !input->held;
    input->active = 1;
    input->pressed |= opening;
    input->held = held;
    input->cancel = (input->cancel && !opening) || step.cancel;
    if (held) {
        pad->button &= ~(N64C_PAD_LEFT | N64C_PAD_RIGHT);
        input->direct = 0;
        if (!keys) {
            input->mouse_x += pixels.x * gain;
            input->mouse_y += pixels.y * gain;
        }
        input->stick_x = pick.x;
        input->stick_y = -pick.y;
    } else {
        if (port == n64c_assign_kbm_port(&n64c_in.assign) && weapon_number_key && tuning->number_keys)
            input->direct = weapon_number_key;
    }
    pthread_mutex_unlock(&n64c_in.snapshot_mutex);
    if (opening) n64c_look_clear(port);
    return held;
}

void n64c_input_update(void)
{
    if (!n64c_in.window) return;
    if (n64c_input_console_open()) {
        /* An open console owns the keyboard: nothing polled reaches the game or the menus. Every held key is blocked
           each frame, so releasing the toggle, Return or Escape after the console closes triggers nothing. */
        drain_input();
        n64c_input_menu_cursor(0); /* the console is typed into: no arrow, the pointer is not in use */
        for (int p = 0; p < N64C_PLAYERS; ++p) {
            if (weapon_input[p].active) reset_weapon_input(p);
            n64c_modern_input_sample(p, (N64cStick){0}, (N64cStick){0}, (N64cMouseLook){0});
            n64c_input_publish(p, (OSContPad){0}, -1, false);
        }
        n64c_input_frame_end();
        return;
    }
    n64c_input_rig_tick();
    n64c_input_refresh_keyboard_tuning();
    sync_input_context();
    const bool was_suppressed = mouse_capture_suppress;
    const int context = input_context;
    int has_focus = input_focused;
    const int pointer_menu = n64c_input_ed_menu_uses_pointer();
    N64cBinds effective;
    int scheme[N64C_PLAYERS];
    resolve_input_binds(&effective, scheme);
    n64c_input_rig_log_keyboard(n64c_assign_kbm_port(&n64c_in.assign), context, has_focus, scheme[0]);
    prepare_mouse(context == INPUT_GAME);
    set_relative_mouse(context == INPUT_GAME && has_focus && n64c_binds_has_mouse(&effective));
    n64c_input_menu_cursor(pointer_menu && has_focus && n64c_menu_pointer_cursor_visible());
    refresh_pad_tuning();
    n64c_input_devices_tick();
    InputSample sample = {.has_focus = has_focus, .suppress_backspace = pointer_menu || n64c_in.menu_backspace};
    if (SDL_GetKeyboardFocus() == n64c_in.window) sample.keys = SDL_GetKeyboardState(&sample.key_count);
    n64c_input_rig_keys_apply(&sample);
    sample.mouse_mask = SDL_GetMouseState(NULL, NULL);
    if (has_focus && sample.keys)
        for (int key = 0; key < sample.key_count && key < SDL_SCANCODE_COUNT; ++key)
            blocked_keys[key] &= sample.keys[key] || n64c_in.key_pressed[key];
    if (has_focus) {
        mouse_down &= sample.mouse_mask;
        blocked_mouse &= sample.mouse_mask;
        if (menu_gesture.active &&
            menu_gesture.mouse_button > 0 && menu_gesture.mouse_button <= 32 &&
            !(sample.mouse_mask & SDL_BUTTON_MASK(menu_gesture.mouse_button)))
            menu_gesture.active = 0;
    }
    sample.mouse_mask = (sample.mouse_mask | mouse_pressed) & ~blocked_mouse;
    n64c_input_wheel_update(has_focus && context != INPUT_CAPTURE);
    for (int p = 0; p < N64C_PLAYERS; ++p) {
        OSContPad pad = {0};
        N64cModernInput modern = {0};
        N64cStick wheel_stick = {0};
        N64cMouseLook wheel_pixels = {0};
        WheelSource wheel_from = {0};
        const N64cPlayerBinds *player = &effective.player[p];
        sample.port = p;
        sample.scheme = scheme[p];
        if (has_focus) sample_gamepad(p, sample.scheme == 2 && context == INPUT_GAME);
        if (has_focus && (context == INPUT_MENU || context == INPUT_OPTIONS)) {
            const N64cScreen *screen = n64c_screen_find(n64c_menu_presentation().owner);
            const bool cheat_buttons = context == INPUT_MENU && screen && (screen->needs & N64C_NEEDS_RAW_BUTTONS);
            pad = sample_menu(&sample, player, cheat_buttons);
        } else if (has_focus && context == INPUT_GAME) {
            int digital = n64c_input_walk_level(&sample, player);
            int level[N64C_ACT_LOOK_UP];
            for (int a = 0; a < N64C_ACT_LOOK_UP; ++a) {
                if (sample.scheme == 2 && a >= N64C_ACT_STICK_UP) {
                    level[a] = 0;
                    continue;
                }
                level[a] = n64c_input_action_level(&sample, player->slot[a], a, digital);
                if (n64c_action_button(a) && level[a]) pad.button |= (u16)n64c_action_button(a);
            }
            pad.stick_x = (s8)n64c_input_clamp_stick(level[N64C_ACT_STICK_RIGHT] - level[N64C_ACT_STICK_LEFT]);
            pad.stick_y = (s8)n64c_input_clamp_stick(level[N64C_ACT_STICK_UP] - level[N64C_ACT_STICK_DOWN]);
            if (n64c_input_action_level(&sample, player->slot[N64C_ACT_MENU_PAUSE], N64C_ACT_MENU_PAUSE, digital))
                pad.button |= N64C_PAD_START;
            if (p == 0 && android_back_down(&sample))
                pad.button |= N64C_PAD_START;
            if (sample.scheme == 2) {
                DirectionLevel move[4], aim[4];
                for (int i = 0; i < 4; ++i) {
                    const N64cBind *move_slots = player->slot[N64C_ACT_STICK_UP + i];
                    move[i] = direction_level(&sample, move_slots, NULL);
                    aim[i] = direction_level(&sample, player->slot[N64C_ACT_LOOK_UP + i], move_slots);
                }
                modern.has_sample = 1;
                wheel_from = wheel_source(&sample, player);
                modern.move = stick_vector(move, p, false);
                modern.move.x *= (float)digital / STICK_MAX;
                modern.move.y *= (float)digital / STICK_MAX;
                wheel_stick = stick_vector(aim, p, true);
                wheel_pixels = (N64cMouseLook){aim[3].pixels - aim[2].pixels, aim[1].pixels - aim[0].pixels};
                const N64cPadVec scaled = n64c_padproc_look_scale(&pad_tuning[p], (N64cPadVec){wheel_stick.x, wheel_stick.y});
                const float gain = n64c_padproc_look_gain(&pad_tuning[p]);
                modern.aim = (N64cStick){scaled.x * gain, scaled.y * gain};
                modern.mouse = (N64cMouseLook){aim[3].mouse - aim[2].mouse, aim[1].mouse - aim[0].mouse};
            }
        }
        if (modern.has_sample) {
            /* Use Item sends the cartridge's L bit. Modern has no L or D-Up action. */
            const bool use_item = (pad.button & N64C_PAD_DOWN) != 0;
            pad.button &= ~(N64C_PAD_L | N64C_PAD_UP | N64C_PAD_DOWN);
            if (use_item) pad.button |= N64C_PAD_L;
            pad.stick_x = (s8)lroundf(modern.move.x * STICK_MAX);
            pad.stick_y = (s8)lroundf(modern.move.y * STICK_MAX);
            if (sample_weapon_input(p, &pad, &modern, wheel_stick, wheel_pixels, wheel_from,
                                    (mouse_pressed & SDL_BUTTON_LMASK) != 0,
                                    n64c_in.key_pressed[SDL_SCANCODE_ESCAPE] ||
                                        n64c_in.key_pressed[SDL_SCANCODE_AC_BACK])) {
                modern.aim = (N64cStick){0};
                modern.mouse = (N64cMouseLook){0};
            }
            n64c_modern_input_sample(p, modern.move, modern.aim, modern.mouse);
        } else if (weapon_input[p].active) {
            reset_weapon_input(p);
        }
        const bool guest = has_focus && (context == INPUT_GAME || context == INPUT_MENU);
        n64c_input_publish(p, guest ? pad : (OSContPad){0}, -1, guest);
    }
    sync_input_context();
    if (was_suppressed) mouse_capture_suppress = false;
    mouse_pressed = 0;
    weapon_number_key = 0;
    n64c_input_frame_end();
    look_pixels_x = look_pixels_y = 0;
}
#endif
