/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The seam inside the native SDL3 input adapter. native_input.c is the core: devices, assignment, binds host,
 * rebinding, rumble, name entry and the pad table the guest reads. Native sampling and event handling live in
 * native_input_native.c (cmake/n64compat.cmake). Window thread only, unless a hook says it runs with the snapshot lock
 * held. */
#ifndef NATIVE_INPUT_EDITION_H
#define NATIVE_INPUT_EDITION_H
#ifdef NATIVE_INPUT_SDL3
#include "native_input.h"
#include "ui/menu_pointer.h"
#include <pthread.h>

enum { STICK_MAX = 80, MAX_WHEEL_PENDING = 2, MAX_MENU_WHEEL_STEPS = 8 };
enum { MENU_MIN_DRAG_PIXELS = 8 };
/* A streaming client can mirror a click across two mouse devices. An activation is dropped only when the one before it
 * came from another device this close. Two clicks of one device, a double click, are two activations. */
enum { MENU_MIRROR_WINDOW_MS = 150 };
/* How far a drag on a menu goes for one step, as a fraction of the menu's size, never less than MENU_MIN_DRAG_PIXELS so a
 * small window still tells a tap from a drag. A tuned value (2.5 percent), named once for both editions; it has no
 * derivation from the menu rows yet. */
#define MENU_DRAG_STEP_FRACTION 0.025f

/* Every connected gamepad is one device of the assignment table (native_assign.h), indexed like its entry. pads[] and haptics[]
 * are per port and borrow the handles of the pad that plays that port. */
typedef struct {
    SDL_JoystickID instance;
    SDL_Gamepad *pad;
    SDL_Haptic *haptic;
    Uint32 aliased_triggers;
    bool nintendo_confirm;
    AxisPush axis_push[SDL_GAMEPAD_AXIS_COUNT]; /* whether each axis rose from rest, for the menu cursor */
    InputFamily family;
    int shown_owner;      /* the player the pad's light shows, -1 when nothing was set yet */
    int identify_frames;  /* input frames left of the identify/pulse light, 0 when idle */
    int identify_half;    /* halfway frame for player-LED-only blink restore */
} PadDevice;

/* What one update samples for one port. */
typedef struct {
    int port, scheme, has_focus, key_count, suppress_backspace;
    const bool *keys;
    Uint32 mouse_mask;
} InputSample;

/* The state both editions read and write. The core owns it, one instance. */
typedef struct {
    SDL_Window *window;
    NativeBinds binds;
    NativeAssign assign;
    PadDevice pad_devices[NATIVE_ASSIGN_DEVICES];
    SDL_Gamepad *pads[NATIVE_PLAYERS];
    bool key_pressed[SDL_SCANCODE_COUNT];
    bool pad_pressed[NATIVE_PLAYERS][SDL_GAMEPAD_BUTTON_COUNT];
    bool focus_lost;
    pthread_mutex_t snapshot_mutex; /* guards the pad table the guest reads and present[] */
    int present[NATIVE_PLAYERS];
    int mouse_dx, mouse_dy;
    Uint32 menu_mouse_buttons;
    struct { Uint64 at, device; } menu_activation;
    bool menu_backspace;
    SDL_Cursor *menu_color_cursor;
    int menu_cursor_scale;
    int wheel_pending[2], wheel_pressed[2];
    float wheel_accum;
    struct { int scheme, toggle; NativeWalkLatch latch; } walk[NATIVE_PLAYERS];
    NativeKeyboardTuning keyboard_tuning; /* the values of this update, filled by native_input_refresh_keyboard_tuning */
    struct { int device, kbm, allow_motion, state; NativeBind result; int look_x, look_y; } capture; /* state: 0 idle 1 waiting 2 got 3 cancelled */
} NativeInputCore;
extern NativeInputCore native_in;

/* What the core did with a device event, for the edition's own chain after it. */
enum { NATIVE_EVENT_OPEN, NATIVE_EVENT_TAKEN };

/* ---- the core's services to an edition ---- */
void native_input_publish(int port, IN_PadState pad, int is_present, bool accept_presses);
void native_input_refresh_presence(void);
void native_input_route_kbm(NativePlayerBinds *out, const NativePlayerBinds *kbm);
void native_input_refresh_keyboard_tuning(void);
int native_input_device_of_instance(SDL_JoystickID instance);
void native_input_set_rumble_strength(int port, float strength); /* 0 is off, and stops a motor that runs */
void native_input_pulse_reset(void);                              /* the configure pulse stops where it stands */
void native_input_menu_cursor(int visible);
SDL_Cursor *native_input_cursor_create(int scale);
int native_input_cursor_scale_now(void);
void native_input_menu_pad_input(const SDL_Event *event);
int native_input_wheel_steps(float delta);
int native_input_send_menu_pointer(enum PointerPage page, MenuPointer pointer, unsigned epoch, int width,
                                 int height, int steps);
int native_input_name_entry_scancode(int code);
int native_input_name_entry_offer_key(const SDL_Event *event);
/* Pads and keyboard and mouse presence and the last pad's press: NATIVE_EVENT_TAKEN when the core took the event,
 * NATIVE_EVENT_OPEN when it is the edition's. */
void native_input_note_kbm_event(const SDL_Event *event);
bool native_input_is_android_back(const SDL_Event *event);
bool native_input_is_system_key(const SDL_Event *event);
/* A key only a physical keyboard has (native_input.c): on a phone or tablet only such a key marks a keyboard present. */
bool native_input_key_is_physical_keyboard(SDL_Scancode scancode);
/* The SDL hints the platform's gamepad path needs before SDL_INIT_GAMEPAD: on Android (android 1) HIDAPI stays off. */
void native_input_platform_hints(int android);
SDL_Scancode native_input_key_scancode(const SDL_Event *event);
int native_input_event_devices(const SDL_Event *event);
void native_input_pad_press(const SDL_Event *event);
void native_input_wheel_reset(void);
void native_input_wheel_push(const SDL_Event *event);
void native_input_wheel_update(bool active);
void native_input_capture_event(const SDL_Event *event);
void native_input_devices_tick(void);
void native_input_frame_end(void);
void native_input_rig_keys_apply(InputSample *sample);
int native_input_action_level(const InputSample *sample, const NativeBind slots[NATIVE_SLOT_COUNT], int action, int digital);
int native_input_walk_level(const InputSample *sample, const NativePlayerBinds *player);
int native_input_clamp_stick(int value);

/* ---- what each edition says ---- */
/* The edition's samples of one bind (native_input_action_level calls them). */
int native_input_ed_axis_level(const InputSample *sample, const NativeBind *bind);
int native_input_ed_digital_down(const InputSample *sample, const NativeBind *bind);
int native_input_ed_mouse_level(const InputSample *sample, const NativeBind *bind);
int native_input_ed_move_dead_raw(int port);
int native_input_ed_trigger_raw(int port);
/* Start and stop. before_devices runs ahead of the pad discovery, after_devices after it. */
int native_input_ed_headless_config(void); /* 1: a headless window still loads the controls */
void native_input_ed_start_before_devices(void);
void native_input_ed_start_after_devices(void);
void native_input_ed_stop_mouse(void);
void native_input_ed_stop_state(void);
void native_input_ed_gesture_cancel(void);
/* Pads. */
void native_input_ed_pad_opened(PadDevice *device, const char *id, int owner);
void native_input_ed_pad_bound(int port, Uint32 aliased_triggers, bool nintendo_confirm);
void native_input_ed_pad_dropped(int port);
/* The pad table the guest reads: these run with the snapshot lock held. */
void native_input_ed_stamp_snapshot(int port);
int native_input_ed_snapshot_stale(int port);
/* Menus and rebinding. */
void native_input_ed_cursor_select(void);
int native_input_ed_menu_uses_pointer(void);
void native_input_ed_send_page_pointer(enum PointerPage page, MenuPointer pointer);
void native_input_ed_capture_begin(void);
int native_input_ed_capture_cancels(int device, SDL_Scancode scancode);
int native_input_ed_capture_wheel(const SDL_Event *event, NativeBind *out);
/* Keys and buttons. */
int native_input_ed_keyboard_default(NativeKeyboardTuning *out); /* 1: the edition filled the keyboard settings */
unsigned native_input_ed_menu_button(int action);
int native_input_ed_key_blocked(int scancode);
#endif
#endif
