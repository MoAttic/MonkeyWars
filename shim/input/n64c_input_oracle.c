/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The 1:1 oracle edition of the input adapter: the original input model the lockstep proves, with one pointer gesture
 * model and the binds' own dead zone and thresholds. Linked only into a 1:1 build.
 * The shared core is n64c_input.c, the seam is n64c_input_edition.h. */
#ifdef N64C_INPUT_SDL3
#include "n64c_input_edition.h"
#include "n64c_input_rig.h"
#include "n64c_padproc.h"
#include "ui/n64c_menu.h"
#include "n64c_touch.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static int relative_mouse;
static bool input_background;
static Uint32 mouse_pressed;
static struct {
    int active, touch, dragged;
    unsigned epoch;
    SDL_FingerID finger;
    SDL_TouchID touch_id;
    SDL_MouseID mouse_id;
    enum N64cPointerPage page;
    float x, y, step_x;
} menu_gesture;

/* ---- the seam: start, stop and the pad table ---- */
int n64c_input_ed_headless_config(void) { return 0; }
void n64c_input_ed_start_before_devices(void) {}
void n64c_input_ed_start_after_devices(void) {}

void n64c_input_ed_stop_mouse(void)
{
    if (relative_mouse) SDL_SetWindowRelativeMouseMode(n64c_in.window, false);
    relative_mouse = 0;
}

void n64c_input_ed_stop_state(void)
{
    mouse_pressed = 0;
    input_background = false;
}
void n64c_input_ed_gesture_cancel(void) { menu_gesture.active = 0; }
void n64c_input_ed_pad_opened(PadDevice *device, const char *id, int owner) { (void)device; (void)id; (void)owner; }
void n64c_input_ed_pad_bound(int port, Uint32 aliased_triggers, bool nintendo_confirm)
{
    (void)port; (void)aliased_triggers; (void)nintendo_confirm;
}
void n64c_input_ed_pad_dropped(int port) { (void)port; }
void n64c_input_ed_stamp_snapshot(int port) { (void)port; }
int n64c_input_ed_snapshot_stale(int port) { (void)port; return 0; }

void n64c_input_ed_capture_begin(void) {}
int n64c_input_ed_capture_cancels(int device, SDL_Scancode scancode)
{
    (void)device;
    return scancode == SDL_SCANCODE_ESCAPE || scancode == SDL_SCANCODE_AC_BACK;
}
int n64c_input_ed_capture_wheel(const SDL_Event *event, N64cBind *out) { (void)event; (void)out; return 0; }
int n64c_input_ed_keyboard_default(N64cKeyboardTuning *out) { (void)out; return 0; }
unsigned n64c_input_ed_menu_button(int action) { (void)action; return 0; }
int n64c_input_ed_key_blocked(int scancode) { (void)scancode; return 0; }

/* ---- menus and the pointer ---- */
void n64c_input_ed_cursor_select(void)
{
    if (n64c_in.menu_color_cursor && SDL_GetCursor() != n64c_in.menu_color_cursor)
        SDL_SetCursor(n64c_in.menu_color_cursor);
}

int n64c_input_ed_menu_uses_pointer(void)
{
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

static int menu_pointer_event(const SDL_Event *event)
{
    if (event->type == SDL_EVENT_WILL_ENTER_BACKGROUND)
        menu_gesture.active = 0;
    if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        memset(n64c_in.key_pressed, 0, sizeof n64c_in.key_pressed);
        mouse_pressed = 0;
        n64c_input_wheel_reset();
        n64c_in.menu_backspace = false;
        n64c_in.focus_lost = true;
        n64c_input_menu_cursor(0);
        n64c_menu_pointer_pad_input();
        menu_gesture.active = 0;
        n64c_menu_pointer_clear();
    }
    const int touch = event->type == SDL_EVENT_FINGER_DOWN || event->type == SDL_EVENT_FINGER_MOTION ||
        event->type == SDL_EVENT_FINGER_UP || event->type == SDL_EVENT_FINGER_CANCELED;
    /* On a phone the touch zones never play in a menu: in a pointer menu a finger drives the menu pointer below, so a
     * tap focuses and activates the row under it. Outside a menu it belongs to the touch zones. */
    const int menu = n64c_input_ed_menu_uses_pointer();
    if ((event->type == SDL_EVENT_MOUSE_BUTTON_DOWN || event->type == SDL_EVENT_MOUSE_BUTTON_UP) &&
        event->button.which != SDL_TOUCH_MOUSEID && event->button.button > 0 && event->button.button <= 32) {
        const Uint32 mask = SDL_BUTTON_MASK(event->button.button);
        if (event->type == SDL_EVENT_MOUSE_BUTTON_UP) n64c_in.menu_mouse_buttons &= ~mask;
        else if (menu) n64c_in.menu_mouse_buttons |= mask;
    }
    if (!menu || (!touch && (relative_mouse || SDL_GetKeyboardFocus() != n64c_in.window))) {
        menu_gesture.active = 0;
        return 0;
    }

    const enum N64cPointerPage page = menu_pointer_page();
    const unsigned epoch = n64c_menu_pointer_epoch();
    if (menu_gesture.active && (menu_gesture.page != page || menu_gesture.epoch != epoch))
        menu_gesture.active = 0;
    int width = 0, height = 0;
    N64cMenuPointer pointer = {0};
    int steps = 1;
    int down = 0, up = 0, motion = 0;
    if (touch) {
        n64c_menu_pointer_touch();
        n64c_touch_release_all();
        if (n64c_in.capture.state || event->tfinger.touchID == SDL_MOUSE_TOUCHID) return 1;
        if (menu_gesture.active && (!menu_gesture.touch || menu_gesture.touch_id != event->tfinger.touchID ||
                                    menu_gesture.finger != event->tfinger.fingerID))
            return 1;
        if (event->type == SDL_EVENT_FINGER_CANCELED) {
            menu_gesture.active = 0;
            return 1;
        }
        SDL_GetWindowSize(n64c_in.window, &width, &height);
        pointer.x = event->tfinger.x * width;
        pointer.y = event->tfinger.y * height;
        down = event->type == SDL_EVENT_FINGER_DOWN;
        up = event->type == SDL_EVENT_FINGER_UP;
        motion = event->type == SDL_EVENT_FINGER_MOTION;
    } else switch (event->type) {
    case SDL_EVENT_MOUSE_MOTION:
        if (event->motion.which == SDL_TOUCH_MOUSEID) return 1;
        if (menu_gesture.active && (menu_gesture.touch || menu_gesture.mouse_id != event->motion.which)) return 1;
        n64c_menu_pointer_motion();
        pointer = (N64cMenuPointer){event->motion.x, event->motion.y, N64C_POINTER_HOVER};
        motion = 1;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (event->button.which == SDL_TOUCH_MOUSEID) return 1;
        if (n64c_in.capture.state) return 0;
        if (event->button.button != SDL_BUTTON_LEFT && event->button.button != SDL_BUTTON_RIGHT) return 0;
        down = event->button.button == SDL_BUTTON_LEFT;
        if (menu_gesture.active && (down || menu_gesture.touch)) return 1;
        pointer = (N64cMenuPointer){event->button.x, event->button.y, down ? N64C_POINTER_HOVER : N64C_POINTER_BACK};
        if (!down) menu_gesture.active = 0;
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event->button.which == SDL_TOUCH_MOUSEID) return 1;
        if (event->button.button != SDL_BUTTON_LEFT) return 0;
        if (!menu_gesture.active || menu_gesture.touch || menu_gesture.mouse_id != event->button.which) return 1;
        up = 1;
        pointer = (N64cMenuPointer){event->button.x, event->button.y, N64C_POINTER_HOVER};
        break;
    case SDL_EVENT_MOUSE_WHEEL: {
        if (event->wheel.which == SDL_TOUCH_MOUSEID || !event->wheel.y) return 1;
        if (n64c_in.capture.state) return 0;
        const int positive = (event->wheel.y > 0) != (event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED);
        steps = n64c_input_wheel_steps(event->wheel.y);
        pointer = (N64cMenuPointer){event->wheel.mouse_x, event->wheel.mouse_y,
            positive ? N64C_POINTER_WHEEL_UP : N64C_POINTER_WHEEL_DOWN};
        break;
    }
    default:
        return 0;
    }
    if (!touch) SDL_GetWindowSize(n64c_in.window, &width, &height);
    if (n64c_in.capture.state) return 0;
    n64c_input_menu_cursor(n64c_menu_pointer_cursor_visible());
    if (width <= 0 || height <= 0) return 1;
    if (down) {
        if (!n64c_menu_pointer_armed()) return 1;
        if (menu_gesture.active) return 1;
        menu_gesture.active = 1;
        menu_gesture.touch = touch;
        menu_gesture.dragged = 0;
        if (touch) {
            menu_gesture.finger = event->tfinger.fingerID;
            menu_gesture.touch_id = event->tfinger.touchID;
        } else menu_gesture.mouse_id = event->button.which;
        menu_gesture.page = page;
        menu_gesture.epoch = epoch;
        menu_gesture.x = menu_gesture.step_x = pointer.x;
        menu_gesture.y = pointer.y;
        return 1;
    }
    const float step_width = fmaxf(MENU_MIN_DRAG_PIXELS, width * MENU_DRAG_STEP_FRACTION);
    const float tap_height = fmaxf(MENU_MIN_DRAG_PIXELS, height * MENU_DRAG_STEP_FRACTION);
    if (motion && menu_gesture.active) {
        const float dx = pointer.x - menu_gesture.step_x;
        const float dy = fabsf(pointer.y - menu_gesture.y);
        if (!menu_gesture.dragged && dy >= tap_height && dy > fabsf(dx)) {
            menu_gesture.active = 0;
            return 1;
        }
        if (fabsf(dx) >= step_width) {
            steps = n64c_input_wheel_steps(dx / step_width);
            menu_gesture.step_x += (dx > 0 ? 1 : -1) * steps * step_width;
            menu_gesture.dragged = 1;
            pointer = (N64cMenuPointer){menu_gesture.x, menu_gesture.y,
                dx > 0 ? N64C_POINTER_STEP_RIGHT : N64C_POINTER_STEP_LEFT};
        } else {
            return 1;
        }
    }
    if (up) {
        if (!menu_gesture.active) return 1;
        menu_gesture.active = 0;
        if (menu_gesture.dragged || fabsf(pointer.x - menu_gesture.x) >= step_width ||
            fabsf(pointer.y - menu_gesture.y) >= tap_height)
            return 1;
        pointer = (N64cMenuPointer){menu_gesture.x, menu_gesture.y, N64C_POINTER_CONFIRM};
    }
    if (pointer.action == N64C_POINTER_CONFIRM || pointer.action == N64C_POINTER_BACK) {
        const Uint64 timestamp = event->common.timestamp ? event->common.timestamp : SDL_GetTicksNS();
        const Uint64 device = touch ? (Uint64)event->tfinger.touchID | (1ull << 63) :
            event->type == SDL_EVENT_MOUSE_WHEEL ? (Uint64)event->wheel.which : (Uint64)event->button.which;
        const int mirror = n64c_in.menu_activation.at && n64c_in.menu_activation.device != device &&
            timestamp >= n64c_in.menu_activation.at &&
            timestamp - n64c_in.menu_activation.at < SDL_MS_TO_NS(MENU_MIRROR_WINDOW_MS);
        if (!mirror && n64c_input_send_menu_pointer(page, pointer, epoch, width, height, steps))
            n64c_in.menu_activation.at = timestamp, n64c_in.menu_activation.device = device;
    } else n64c_input_send_menu_pointer(page, pointer, epoch, width, height, steps);
    return 1;
}

void n64c_input_background_pause(void)
{
    n64c_touch_release_all();
    input_background = true;
    if (!n64c_in.window) return;
    if (relative_mouse) {
        SDL_SetWindowRelativeMouseMode(n64c_in.window, false);
        relative_mouse = 0;
    }
    memset(n64c_in.key_pressed, 0, sizeof n64c_in.key_pressed);
    memset(n64c_in.pad_pressed, 0, sizeof n64c_in.pad_pressed);
    mouse_pressed = 0;
    n64c_in.mouse_dx = n64c_in.mouse_dy = 0;
    n64c_in.menu_mouse_buttons = 0;
    n64c_input_wheel_reset();
    menu_gesture.active = 0;
    n64c_in.menu_activation.at = 0;
    n64c_menu_pointer_clear();
    n64c_input_pulse_reset();
    n64c_input_menu_cursor(0);
    for (int p = 0; p < N64C_PLAYERS; ++p) {
        (void)n64c_input_rumble(p, 0);
        n64c_in.walk[p].latch.down = 0;
        n64c_input_publish(p, (OSContPad){0}, -1, false);
    }
}

void n64c_input_background_resume(void)
{
    input_background = false;
}

/* ---- events ---- */
void n64c_input_event(const SDL_Event *event)
{
    if (!n64c_in.window) return;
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
    if (event->type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        n64c_touch_release_all();
        menu_gesture.active = 0;
        n64c_menu_pointer_clear();
    }
    if (input_background && event->type != SDL_EVENT_GAMEPAD_ADDED && event->type != SDL_EVENT_GAMEPAD_REMOVED &&
        event->type != SDL_EVENT_KEYBOARD_ADDED && event->type != SDL_EVENT_KEYBOARD_REMOVED &&
        event->type != SDL_EVENT_MOUSE_ADDED && event->type != SDL_EVENT_MOUSE_REMOVED)
        return;
    n64c_input_menu_pad_input(event);
    n64c_input_note_kbm_event(event);
    if (menu_pointer_event(event)) return;
    if (event->type == SDL_EVENT_KEY_DOWN && n64c_input_name_entry_offer_key(event)) return;
    if (event->type == SDL_EVENT_KEY_UP && event->key.scancode == SDL_SCANCODE_BACKSPACE)
        n64c_in.menu_backspace = false;
    if (event->type == SDL_EVENT_KEY_DOWN) {
        const SDL_Scancode key = n64c_input_key_scancode(event);
        if (key == SDL_SCANCODE_BACKSPACE && SDL_GetKeyboardFocus() == n64c_in.window &&
            n64c_in.capture.state != 1 && n64c_input_ed_menu_uses_pointer()) {
            n64c_in.key_pressed[key] = false;
            if (!event->key.repeat && !n64c_in.menu_backspace) {
                n64c_in.menu_backspace = true;
                n64c_input_send_menu_pointer(menu_pointer_page(), (N64cMenuPointer){0, 0, N64C_POINTER_BACK},
                                             n64c_menu_pointer_epoch(), 0, 0, 1);
            }
            return;
        }
        if (!event->key.repeat && key > 0 && key < SDL_SCANCODE_COUNT &&
            SDL_GetKeyboardFocus() == n64c_in.window && n64c_in.capture.state != 1)
            n64c_in.key_pressed[key] = true;
    }
    const int devices = n64c_input_event_devices(event);
    if (devices == N64C_EVENT_DONE) return;
    if (devices == N64C_EVENT_OPEN) {
        if (event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && n64c_in.capture.state != 1) {
            n64c_input_pad_press(event);
        } else if (event->type == SDL_EVENT_MOUSE_BUTTON_DOWN && n64c_in.capture.state == 0 &&
                   event->button.which != SDL_TOUCH_MOUSEID && event->button.button > 0 &&
                   event->button.button <= 32 && SDL_GetKeyboardFocus() == n64c_in.window) {
            mouse_pressed |= SDL_BUTTON_MASK(event->button.button);
        } else if (event->type == SDL_EVENT_MOUSE_WHEEL && n64c_in.capture.state == 0 &&
                   event->wheel.which != SDL_TOUCH_MOUSEID && event->wheel.y &&
                   SDL_GetKeyboardFocus() == n64c_in.window) {
            n64c_input_wheel_push(event);
        } else if (event->type == SDL_EVENT_MOUSE_MOTION) {
            n64c_in.mouse_dx += (int)event->motion.xrel;
            n64c_in.mouse_dy += (int)event->motion.yrel;
        }
    }
    if (n64c_in.capture.state == 1) n64c_input_capture_event(event);
}

/* ---- sampling ---- */
int n64c_input_ed_move_dead_raw(int port) { (void)port; return n64c_in.binds.deadzone; }
int n64c_input_ed_trigger_raw(int port) { (void)port; return n64c_in.binds.button_threshold; }

int n64c_input_ed_axis_level(const InputSample *sample, const N64cBind *bind)
{
    return n64c_in.pads[sample->port]
               ? SDL_GetGamepadAxis(n64c_in.pads[sample->port], (SDL_GamepadAxis)bind->code) * bind->dir
               : 0;
}

int n64c_input_ed_digital_down(const InputSample *sample, const N64cBind *bind)
{
    switch (bind->kind) {
    case N64C_BIND_KEY:
        if (n64c_input_name_entry_scancode(bind->code)) return 0;
        if (bind->code == SDL_SCANCODE_BACKSPACE && sample->suppress_backspace) return 0;
        return sample->has_focus && sample->keys && bind->code > 0 && bind->code < sample->key_count &&
               (sample->keys[bind->code] || n64c_in.key_pressed[bind->code]);
    case N64C_BIND_PAD_BUTTON:
        return n64c_in.pads[sample->port] && bind->code >= 0 && bind->code < SDL_GAMEPAD_BUTTON_COUNT &&
               (SDL_GetGamepadButton(n64c_in.pads[sample->port], (SDL_GamepadButton)bind->code) ||
                n64c_in.pad_pressed[sample->port][bind->code]);
    case N64C_BIND_MOUSE_BUTTON:
        if (!sample->has_focus) return 0;
        if (bind->code == N64C_MOUSE_WHEEL_UP || bind->code == N64C_MOUSE_WHEEL_DOWN)
            return 0;
        return bind->code > 0 && bind->code <= 32 && (sample->mouse_mask & ((Uint32)1 << (bind->code - 1)));
    default: return 0;
    }
}

int n64c_input_ed_mouse_level(const InputSample *sample, const N64cBind *bind)
{
    int pixels = (bind->code ? n64c_in.mouse_dy : n64c_in.mouse_dx) * bind->dir;
    return sample->has_focus && pixels > 0 ? pixels * n64c_in.binds.mouse_sensitivity : 0;
}

void n64c_input_update(void)
{
    if (!n64c_in.window) return;
    n64c_input_rig_tick();
    n64c_input_refresh_keyboard_tuning();
    int has_focus = !input_background && SDL_GetKeyboardFocus() == n64c_in.window;
    int page = n64c_in.capture.state == 1;
    if (input_background) {
        n64c_touch_release_all();
        for (int p = 0; p < N64C_PLAYERS; ++p) n64c_input_publish(p, (OSContPad){0}, -1, false);
        mouse_pressed = 0;
        n64c_input_frame_end();
        return;
    }
    const int pointer_menu = n64c_input_ed_menu_uses_pointer();
    if (!pointer_menu || !has_focus) n64c_input_menu_cursor(0);
    n64c_input_devices_tick();
    N64cBinds effective = n64c_in.binds;
    const int target = n64c_assign_kbm_port(&n64c_in.assign);
    for (int p = 0; p < N64C_PLAYERS; ++p)
        n64c_input_route_kbm(&effective.player[p], p == target ? &n64c_in.binds.player[0] : NULL);
    int scheme[N64C_PLAYERS] = {0};
    /* A phone plays by touch and never asks the desktop pointer capture. */
    int want_relative = has_focus && !page && !pointer_menu && !n64c_menu_is_mobile() &&
                        n64c_binds_has_mouse_look(&effective);
    if (want_relative != relative_mouse) {
        SDL_SetWindowRelativeMouseMode(n64c_in.window, want_relative != 0);
        relative_mouse = want_relative;
    }
    InputSample sample = {.has_focus = has_focus, .suppress_backspace = pointer_menu || n64c_in.menu_backspace};
    sample.keys = SDL_GetKeyboardState(&sample.key_count);
    n64c_input_rig_keys_apply(&sample);
    sample.mouse_mask = SDL_GetMouseState(NULL, NULL);
    if (pointer_menu) {
        n64c_in.menu_mouse_buttons |= sample.mouse_mask;
        mouse_pressed = 0;
    }
    n64c_in.menu_mouse_buttons &= sample.mouse_mask;
    sample.mouse_mask = (sample.mouse_mask | mouse_pressed) & ~n64c_in.menu_mouse_buttons;
    if (pointer_menu || n64c_menu_touch_disabled()) n64c_touch_release_all();
    n64c_input_wheel_update(has_focus && !page && !pointer_menu);
    for (int p = 0; p < N64C_PLAYERS; ++p) {
        OSContPad pad = {0};
        if (!page) {
            const N64cPlayerBinds *player = &effective.player[p];
            sample.port = p;
            sample.scheme = scheme[p];
            int digital = n64c_input_walk_level(&sample, player);
            int level[N64C_ACT_LOOK_UP];
            for (int a = 0; a < N64C_ACT_LOOK_UP; ++a) {
                level[a] = n64c_input_action_level(&sample, player->slot[a], a, digital);
                if (n64c_action_button(a) && level[a]) pad.button |= (u16)n64c_action_button(a);
            }
            pad.stick_x = (s8)n64c_input_clamp_stick(level[N64C_ACT_STICK_RIGHT] - level[N64C_ACT_STICK_LEFT]);
            pad.stick_y = (s8)n64c_input_clamp_stick(level[N64C_ACT_STICK_UP] - level[N64C_ACT_STICK_DOWN]);
            if (p == 0 && has_focus && !n64c_input_name_entry_scancode(SDL_SCANCODE_AC_BACK) &&
                ((sample.keys && SDL_SCANCODE_AC_BACK < sample.key_count && sample.keys[SDL_SCANCODE_AC_BACK]) ||
                 n64c_in.key_pressed[SDL_SCANCODE_AC_BACK]))
                pad.button |= (n64c_menu_is_open() || n64c_menu_current()) ? N64C_PAD_B : N64C_PAD_START;
        }
        if (p == 0 && !page && n64c_touch_seen() && !n64c_menu_touch_disabled()) {
            unsigned tb;
            int tx, ty;
            n64c_touch_pad(&tb, &tx, &ty);
            pad.button |= (u16)tb;
            if (!pad.stick_x) pad.stick_x = (s8)tx;
            if (!pad.stick_y) pad.stick_y = (s8)ty;
        }
        if (p == 0) n64c_menu_filter(&pad, !page && sample.keys && sample.key_count > SDL_SCANCODE_F1 && sample.keys[SDL_SCANCODE_F1]);
        else if (n64c_menu_is_open()) pad = (OSContPad){0}; /* no guest poll reads it: the frame loop holds the guest while the screen is open */
        n64c_input_publish(p, pad, -1, !n64c_in.focus_lost && !page && !n64c_menu_is_open());
    }
    mouse_pressed = 0;
    n64c_input_frame_end();
}
#endif
