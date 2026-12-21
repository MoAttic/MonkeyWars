/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The seam inside the native SDL3 input adapter. in_input.c is the core: devices, assignment, binds host,
 * rebinding, rumble, name entry and the pad table the guest reads. Native sampling and event handling live in
 * in_native.c (cmake/n64compat.cmake). Window thread only, unless a hook says it runs with the snapshot lock
 * held. */
#ifndef NATIVE_INPUT_EDITION_H
#define NATIVE_INPUT_EDITION_H
#ifdef NATIVE_INPUT_SDL3
#include "in_input.h"
#include "ui/ui_pointer.h"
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

/* Every connected gamepad is one device of the assignment table (in_assign.h), indexed like its entry. pads[] and haptics[]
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
    NativeKeyboardTuning keyboard_tuning; /* the values of this update, filled by IN_RefreshKeyboardTuning */
    struct { int device, kbm, allow_motion, state; NativeBind result; int look_x, look_y; } capture; /* state: 0 idle 1 waiting 2 got 3 cancelled */
} NativeInputCore;
extern NativeInputCore IN_In;

/* What the core did with a device event, for the edition's own chain after it. */
enum { NATIVE_EVENT_OPEN, NATIVE_EVENT_TAKEN };

/* ---- the core's services to an edition ---- */
void IN_Publish(int port, IN_PadState pad, int is_present, bool accept_presses);
void IN_RefreshPresence(void);
void IN_RouteKbm(NativePlayerBinds *out, const NativePlayerBinds *kbm);
void IN_RefreshKeyboardTuning(void);
int IN_DeviceOfInstance(SDL_JoystickID instance);
void IN_SetRumbleStrength(int port, float strength); /* 0 is off, and stops a motor that runs */
void IN_PulseReset(void);                              /* the configure pulse stops where it stands */
void IN_MenuCursor(int visible);
SDL_Cursor *IN_CursorCreate(int scale);
int IN_CursorScaleNow(void);
void IN_MenuPadInput(const SDL_Event *event);
int IN_WheelSteps(float delta);
int IN_SendMenuPointer(enum PointerPage page, MenuPointer pointer, unsigned epoch, int width,
                                 int height, int steps);
int IN_NameEntryScancode(int code);
int IN_NameEntryOfferKey(const SDL_Event *event);
/* Pads and keyboard and mouse presence and the last pad's press: NATIVE_EVENT_TAKEN when the core took the event,
 * NATIVE_EVENT_OPEN when it is the edition's. */
void IN_NoteKbmEvent(const SDL_Event *event);
bool IN_IsAndroidBack(const SDL_Event *event);
bool IN_IsSystemKey(const SDL_Event *event);
/* A key only a physical keyboard has (in_input.c): on a phone or tablet only such a key marks a keyboard present. */
bool IN_KeyIsPhysicalKeyboard(SDL_Scancode scancode);
/* The SDL hints the platform's gamepad path needs before SDL_INIT_GAMEPAD: on Android (android 1) HIDAPI stays off. */
void IN_PlatformHints(int android);
SDL_Scancode IN_KeyScancode(const SDL_Event *event);
int IN_EventDevices(const SDL_Event *event);
void IN_PadPress(const SDL_Event *event);
void IN_WheelReset(void);
void IN_WheelPush(const SDL_Event *event);
void IN_WheelUpdate(bool active);
void IN_CaptureEvent(const SDL_Event *event);
void IN_DevicesTick(void);
void IN_FrameEnd(void);
void IN_RigKeysApply(InputSample *sample);
int IN_ActionLevel(const InputSample *sample, const NativeBind slots[NATIVE_SLOT_COUNT], int action, int digital);
int IN_InputWalkLevel(const InputSample *sample, const NativePlayerBinds *player);
int IN_ClampStick(int value);

/* ---- what each edition says ---- */
/* The edition's samples of one bind (IN_ActionLevel calls them). */
int IN_EdAxisLevel(const InputSample *sample, const NativeBind *bind);
int IN_EdDigitalDown(const InputSample *sample, const NativeBind *bind);
int IN_EdMouseLevel(const InputSample *sample, const NativeBind *bind);
int IN_EdMoveDeadRaw(int port);
int IN_EdTriggerRaw(int port);
/* Start and stop. before_devices runs ahead of the pad discovery, after_devices after it. */
int IN_EdHeadlessConfig(void); /* 1: a headless window still loads the controls */
void IN_EdStartBeforeDevices(void);
void IN_EdStartAfterDevices(void);
void IN_EdStopMouse(void);
void IN_EdStopState(void);
void IN_EdGestureCancel(void);
/* Pads. */
void IN_EdPadOpened(PadDevice *device, const char *id, int owner);
void IN_EdPadBound(int port, Uint32 aliased_triggers, bool nintendo_confirm);
void IN_EdPadDropped(int port);
/* The pad table the guest reads: these run with the snapshot lock held. */
void IN_EdStampSnapshot(int port);
int IN_EdSnapshotStale(int port);
/* Menus and rebinding. */
void IN_EdCursorSelect(void);
int IN_EdMenuUsesPointer(void);
void IN_EdSendPagePointer(enum PointerPage page, MenuPointer pointer);
void IN_EdCaptureBegin(void);
int IN_EdCaptureCancels(int device, SDL_Scancode scancode);
int IN_EdCaptureWheel(const SDL_Event *event, NativeBind *out);
/* Keys and buttons. */
int IN_EdKeyboardDefault(NativeKeyboardTuning *out); /* 1: the edition filled the keyboard settings */
unsigned IN_EdMenuButton(int action);
int IN_EdKeyBlocked(int scancode);
#endif
#endif
