/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The one seam inside the native SDL3 input adapter. n64c_input.c is the shared core: devices, assignment, binds host,
 * rebinding, rumble, name entry and the pad table the guest reads. It knows no edition. Each edition completes it with
 * the sampling and the event handling of its own: the Enhanced edition in n64c_input_native.c and the 1:1 oracle in
 * n64c_input_oracle.c. Exactly one of the two is linked into a build (cmake/n64compat.cmake). Window thread only, unless
 * a hook says it runs with the snapshot lock held. */
#ifndef N64C_INPUT_EDITION_H
#define N64C_INPUT_EDITION_H
#ifdef N64C_INPUT_SDL3
#include "n64c_input.h"
#include "ui/n64c_menu_pointer.h"
#include <pthread.h>

enum { STICK_MAX = 80, MAX_WHEEL_PENDING = 2, MAX_MENU_WHEEL_STEPS = 8 };
enum { MENU_MIN_DRAG_PIXELS = 8 };
/* A streaming client mirrors a touch tap as a mouse click on another device (and a mouse click as a tap). The mirror is
 * told by its source: an activation is dropped only when the one before it came from another device this close. Two
 * clicks of one device, a double click, are two activations. */
enum { MENU_MIRROR_WINDOW_MS = 150 };
/* How far a drag on a menu goes for one step, as a fraction of the menu's size, never less than MENU_MIN_DRAG_PIXELS so a
 * small window still tells a tap from a drag. A tuned value (2.5 percent), named once for both editions; it has no
 * derivation from the menu rows yet. */
#define MENU_DRAG_STEP_FRACTION 0.025f

/* Every connected gamepad is one device of the assignment table (n64c_assign.h), indexed like its entry. pads[] and haptics[]
 * are per port and borrow the handles of the pad that plays that port. */
typedef struct {
    SDL_JoystickID instance;
    SDL_Gamepad *pad;
    SDL_Haptic *haptic;
    Uint32 aliased_triggers;
    bool nintendo_confirm;
    N64cAxisPush axis_push[SDL_GAMEPAD_AXIS_COUNT]; /* whether each axis rose from rest, for the menu cursor */
    N64cInputFamily family;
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
    N64cBinds binds;
    N64cAssign assign;
    PadDevice pad_devices[N64C_ASSIGN_DEVICES];
    SDL_Gamepad *pads[N64C_PLAYERS];
    bool key_pressed[SDL_SCANCODE_COUNT];
    bool pad_pressed[N64C_PLAYERS][SDL_GAMEPAD_BUTTON_COUNT];
    bool focus_lost;
    pthread_mutex_t snapshot_mutex; /* guards the pad table the guest reads and present[] */
    int present[N64C_PLAYERS];
    int mouse_dx, mouse_dy;
    Uint32 menu_mouse_buttons;
    struct { Uint64 at, device; } menu_activation;
    bool menu_backspace;
    SDL_Cursor *menu_color_cursor;
    int menu_cursor_scale;
    int wheel_pending[2], wheel_pressed[2];
    float wheel_accum;
    struct { int scheme, toggle; N64cWalkLatch latch; } walk[N64C_PLAYERS];
    N64cKeyboardTuning keyboard_tuning; /* the values of this update, filled by n64c_input_refresh_keyboard_tuning */
    struct { int device, kbm, allow_motion, state; N64cBind result; int look_x, look_y; } capture; /* state: 0 idle 1 waiting 2 got 3 cancelled */
} N64cInputCore;
extern N64cInputCore n64c_in;

/* What the core did with a device event, for the edition's own chain after it. */
enum { N64C_EVENT_OPEN, N64C_EVENT_TAKEN, N64C_EVENT_DONE };

/* ---- the core's services to an edition ---- */
void n64c_input_publish(int port, OSContPad pad, int is_present, bool accept_presses);
void n64c_input_refresh_presence(void);
void n64c_input_route_kbm(N64cPlayerBinds *out, const N64cPlayerBinds *kbm);
void n64c_input_refresh_keyboard_tuning(void);
int n64c_input_device_of_instance(SDL_JoystickID instance);
void n64c_input_set_rumble_strength(int port, float strength); /* 0 is off, and stops a motor that runs */
void n64c_input_pulse_reset(void);                              /* the configure pulse stops where it stands */
void n64c_input_menu_cursor(int visible);
SDL_Cursor *n64c_input_cursor_create(int scale);
int n64c_input_cursor_scale_now(void);
void n64c_input_menu_pad_input(const SDL_Event *event);
int n64c_input_wheel_steps(float delta);
int n64c_input_send_menu_pointer(enum N64cPointerPage page, N64cMenuPointer pointer, unsigned epoch, int width,
                                 int height, int steps);
int n64c_input_name_entry_scancode(int code);
int n64c_input_name_entry_offer_key(const SDL_Event *event);
/* Pads and keyboard and mouse presence, the last pad's press and a finger: N64C_EVENT_TAKEN when the core took the event,
 * N64C_EVENT_DONE when the event is done with, N64C_EVENT_OPEN when it is the edition's. */
void n64c_input_note_kbm_event(const SDL_Event *event);
bool n64c_input_is_android_back(const SDL_Event *event);
bool n64c_input_is_system_key(const SDL_Event *event);
/* A key only a physical keyboard has (n64c_input.c): on a phone or tablet only such a key marks a keyboard present. */
bool n64c_input_key_is_physical_keyboard(SDL_Scancode scancode);
/* The SDL hints the platform's gamepad path needs before SDL_INIT_GAMEPAD: on Android (android 1) HIDAPI stays off. */
void n64c_input_platform_hints(int android);
SDL_Scancode n64c_input_key_scancode(const SDL_Event *event);
int n64c_input_event_devices(const SDL_Event *event);
void n64c_input_pad_press(const SDL_Event *event);
void n64c_input_wheel_reset(void);
void n64c_input_wheel_push(const SDL_Event *event);
void n64c_input_wheel_update(bool active);
void n64c_input_capture_event(const SDL_Event *event);
void n64c_input_devices_tick(void);
void n64c_input_frame_end(void);
void n64c_input_rig_keys_apply(InputSample *sample);
int n64c_input_action_level(const InputSample *sample, const N64cBind slots[N64C_SLOT_COUNT], int action, int digital);
int n64c_input_walk_level(const InputSample *sample, const N64cPlayerBinds *player);
int n64c_input_clamp_stick(int value);

/* ---- what each edition says ---- */
/* The edition's samples of one bind (n64c_input_action_level calls them). */
int n64c_input_ed_axis_level(const InputSample *sample, const N64cBind *bind);
int n64c_input_ed_digital_down(const InputSample *sample, const N64cBind *bind);
int n64c_input_ed_mouse_level(const InputSample *sample, const N64cBind *bind);
int n64c_input_ed_move_dead_raw(int port);
int n64c_input_ed_trigger_raw(int port);
/* Start and stop. before_devices runs ahead of the pad discovery, after_devices after it. */
int n64c_input_ed_headless_config(void); /* 1: a headless window still loads the controls */
void n64c_input_ed_start_before_devices(void);
void n64c_input_ed_start_after_devices(void);
void n64c_input_ed_stop_mouse(void);
void n64c_input_ed_stop_state(void);
void n64c_input_ed_gesture_cancel(void);
/* Pads. */
void n64c_input_ed_pad_opened(PadDevice *device, const char *id, int owner);
void n64c_input_ed_pad_bound(int port, Uint32 aliased_triggers, bool nintendo_confirm);
void n64c_input_ed_pad_dropped(int port);
/* The pad table the guest reads: these run with the snapshot lock held. */
void n64c_input_ed_stamp_snapshot(int port);
int n64c_input_ed_snapshot_stale(int port);
/* Menus and rebinding. */
void n64c_input_ed_cursor_select(void);
int n64c_input_ed_menu_uses_pointer(void);
void n64c_input_ed_send_page_pointer(enum N64cPointerPage page, N64cMenuPointer pointer);
void n64c_input_ed_capture_begin(void);
int n64c_input_ed_capture_cancels(int device, SDL_Scancode scancode);
int n64c_input_ed_capture_wheel(const SDL_Event *event, N64cBind *out);
/* Keys and buttons. */
int n64c_input_ed_keyboard_default(N64cKeyboardTuning *out); /* 1: the edition filled the keyboard settings */
unsigned n64c_input_ed_menu_button(int action);
int n64c_input_ed_key_blocked(int scancode);
#endif
#endif
