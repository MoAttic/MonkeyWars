/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hand-written host input adapter. SDL is sampled by the window owner; guest SI
 * reads only the last complete snapshot, never pumps a window from a guest thread.
 * Four N64 ports: port N reads the Nth gamepad that was plugged in (hot-plug aware) plus whichever keyboard and
 * mouse binds that player holds (native_binds.h). */
#ifndef NATIVE_INPUT_H
#define NATIVE_INPUT_H
#include <stdint.h>
#include "native_binds.h"
#include "native_assign.h"
#include "ui/button_icons.h"
#include "native_keyboard.h"
#include "native_cont.h"
#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#include "game/src/ENGINE/CONTPAD/n64c_weapon_select.h"
int native_input_rumble_present(int port);
int native_input_rumble(int port, int on);
int native_input_rumble_level(int port, float level);
enum {
    NATIVE_PAD_A = 0x8000, NATIVE_PAD_B = 0x4000, NATIVE_PAD_Z = 0x2000,
    NATIVE_PAD_START = 0x1000, NATIVE_PAD_UP = 0x0800, NATIVE_PAD_DOWN = 0x0400,
    NATIVE_PAD_LEFT = 0x0200, NATIVE_PAD_RIGHT = 0x0100,
    NATIVE_PAD_L = 0x0020, NATIVE_PAD_R = 0x0010,
    NATIVE_PAD_CUP = 0x0008, NATIVE_PAD_CDOWN = 0x0004,
    NATIVE_PAD_CLEFT = 0x0002, NATIVE_PAD_CRIGHT = 0x0001
};
/* Bit of the SI button word for an action; 0 for the four stick directions. */
unsigned native_action_button(int action);
/* The live bind table, valid before start and after stop. Edit it with native_binds_set(), then call
 * native_input_binds_commit() to keep the change. Only the window thread may touch it. */
NativeBinds *native_input_binds(void);
/* The controls seam. The host program binds a context with two callbacks and owns the file and its lifecycle: the shim
 * reads and writes no controls file (the host archives the table in its one config file, with the text form of
 * native_binds_format / native_binds_parse). Both callbacks run on the window thread, with no shim lock held.
 *   load:    at every input start, with a copy of the table in force (the factory table until something else was kept);
 *            fills it from the host's archive and returns true, or returns false when it has none (the table stays).
 *   request: when Game Bindings asks to keep an edit, with the complete table requested. The host validates it,
 *            applies it to its own state and saves its archive (atomically), and returns true only when all of that held.
 *            On false it has changed nothing and writes the reason into error (capacity bytes, supplied by the shim); the
 *            shim then puts the table back to the last one the host accepted and reports the reason.
 * The context is borrowed: the host keeps it alive from bind until native_input_host_unbind. The registration is the host's
 * and outlives native_game_main and every native_input_start/stop: the host binds before calling it, the game's boot binds its
 * flags-only host only when none is bound, and only native_input_host_unbind removes a binding. With none bound the Controls
 * page refuses every change. There is no file fallback. */
typedef bool (*NativeInputLoadFn)(void *context, NativeBinds *binds);
typedef bool (*NativeInputRequestFn)(void *context, const NativeBinds *requested, char *error, size_t capacity);
/* False, with nothing changed, when a callback is missing or a host is already bound. */
bool native_input_host_bind(void *context, NativeInputLoadFn load, NativeInputRequestFn request);
void native_input_host_unbind(void);
/* Keeps the edit made to the live table: asks the host. True: the host accepted and saved it. False: the table is back to
 * the last accepted one and error says why. */
bool native_input_binds_commit(char *error, size_t capacity);
/* Factory bindings applied to the live table (all players or one), then committed as above. */
bool native_input_binds_reset(int player /* -1 = all */, char *error, size_t capacity);
/* Device registry and player assignment (native_assign.h). The keyboard and mouse is the device "kbm" and each gamepad is
 * "pad:<GUID>:<n>". Each device plays for one player, or none. Registering is optional and belongs to the host like the
 * controls seam above: without it an edit lasts for the run.
 *   load:    at every input start, fills the stored choices and returns true, or returns false when there are none.
 *   request: when an edit is made, with the choices to keep. True only when the host saved them. On false the shim puts the
 *            assignment back and reports the reason.
 * Both run on the window thread. The context is borrowed until native_input_assign_unbind. */
typedef bool (*NativeInputAssignLoadFn)(void *context, NativeAssignStore *store);
typedef bool (*NativeInputAssignRequestFn)(void *context, const NativeAssignStore *store, char *error, size_t capacity);
bool native_input_assign_bind(void *context, NativeInputAssignLoadFn load, NativeInputAssignRequestFn request);
void native_input_assign_unbind(void);
/* One connected input as the assign page lists it: the keyboard and mouse first, then pads in connect order. player is
 * 0 for NONE, 1 to 4 otherwise. Returns how many were written. Window thread only. */
typedef struct {
    char id[NATIVE_ASSIGN_ID_MAX];
    char name[64];
    int player;
    unsigned choices; /* bit (p - 1) is set when native_assign_choices offers player p to this input */
} NativeInputDevice;
int native_input_devices(NativeInputDevice *out, int capacity);
int native_input_assign_is_auto(void);
/* The id of the pad that plays port (0..3), or "" when none does. Window thread only. The pointer is valid until the next
 * input update. */
const char *native_input_port_pad_id(int port);
/* Edit from the assign page (player 0 is OFF, 1 to 4 is ON with that player). Only a number native_assign_choices offers is
 * taken. Swaps with any device that holds the player. Refused inside a match. */
bool native_input_assign_set(const char *id, int player, char *error, size_t capacity);
/* Back to the defaults: detected inputs sequentially on players 1 through 4 in connect order. */
bool native_input_assign_auto(char *error, size_t capacity);
/* A match starts (1) or ends (0). Starting fixes the roster of players, so a pad plugged in later waits for the next one. */
void native_input_match_lock(int locked);
/* The id of the pad that last had a button pressed, or "" (the assign page focuses its row). */
const char *native_input_last_pad(void);
/* Counts the pad button presses. The page focuses the row of the last pad when this changes. */
unsigned native_input_last_pad_serial(void);
/* Keyboard behavior (walk mode and speed, weapon wheel key). The host gives a function that fills the tuning, called
 * once per native_input_update on the window thread. A value out of range, or no source, leaves the factory values with
 * the old walk toggle of the binds. The host copies the settings store's keyboard fields in. */
typedef void (*NativeKeyboardSourceFn)(NativeKeyboardTuning *out);
void native_input_keyboard_source(NativeKeyboardSourceFn source);
/* TEST VIBRATION: the pad with this id rumbles 300 ms where SDL reports a rumble motor and shows the menu gold for 600 ms
 * where it reports a colour light (a pad with player lamps only blinks them). The count runs in input frames. Nothing is
 * asked of a capability the pad does not report. Returns 1 when the pad was asked for something, else 0. */
int native_input_identify(const char *id);
/* Periodic vibrate and LED blink while configuring a player's controls (CONFIGURE INPUT DEVICES / GAME BINDINGS).
 * player is 1..4 to pulse that player's assigned gamepad at a regular interval, or 0 to stop and restore standing LEDs.
 * Window thread only. */
void native_input_configure_pulse_player(int player);
/* The cadence that names a player on its pad: every NATIVE_CADENCE_PERIOD_FRAMES input frames, PLAYER N rumbles and blinks
 * its light N times, NATIVE_CADENCE_GAP_FRAMES apart (one beat for player 0 or 1). */
enum { NATIVE_CADENCE_PERIOD_FRAMES = 96, NATIVE_CADENCE_GAP_FRAMES = 14, NATIVE_CADENCE_RUMBLE_MS = 90,
       NATIVE_CADENCE_LED_FRAMES = 7 };
/* 1 when frame (0 up to NATIVE_CADENCE_PERIOD_FRAMES - 1 of the period) starts a beat of player's cadence. */
int native_input_cadence_beat(int frame, int player);
/* The cadence rumble and LED identification of the input Select Players shows for PLAYER player (1..4): the pad with this
 * id beats player's cadence. NULL, "" or "kbm" stops rumble and restores the standing light at once. Window thread only. */
void native_input_focus_heartbeat(const char *id, int player);
/* Select Players player first edits (native_assign_player_plug and native_assign_player_give). Player 1 is never unplugged. */
bool native_input_assign_player_plug(int player, bool on, char *error, size_t capacity);
bool native_input_assign_player_give(int player, const char *id, char *error, size_t capacity);
/* Select Players stages its edits: while staged an edit plays at once and the host keeps nothing. The
 * save on Go Back asks the host to keep the table as it is and ends the staging. Window thread only. */
void native_input_assign_stage(bool staged);
bool native_input_assign_save(char *error, size_t capacity);
/* Rescan connected SDL3 gamepads cleanly: updates SDL gamepad state, drops disconnected pads, opens newly connected ones,
 * and refreshes port bindings, standing LEDs, and presence. Window thread only. */
bool native_input_refresh_devices(void);
/* PLUGGED IN of an input: ON takes the lowest free player (native_assign_plug). Refused inside a match or with no player free. */
bool native_input_assign_plug(const char *id, int on, char *error, size_t capacity);
/* SET DEFAULT BINDINGS of an input: the factory bindings of the player it plays for. Refused while it is not plugged in. */
bool native_input_assign_defaults(const char *id, char *error, size_t capacity);
/* A NULL window and a headless window (the host made it with no display) disable live
 * input. A headless window still loads the archived tuning the guest menus read. */
int native_input_start(SDL_Window *window, int headless);
void native_input_event(const SDL_Event *event);
void native_input_update(void);
void native_input_background_pause(void);
void native_input_background_resume(void);
void native_input_stop(void);
int native_input_axis(int raw, int deadzone);
/* Gamepad owning an N64 port (NULL name = none) and the port's presence as the guest sees it. */
const char *native_input_pad_name(int port);
int native_input_port_present(int port);
/* Standardized button prompt family for a player port (0..3) from that player's assigned device,
 * and for menus (always follows Player 1's assigned device). Thread-safe. */
InputFamily input_player_family(int port);
InputFamily input_menu_family(void);
/* Acknowledge the live button levels used by a game input frame. */
void native_input_consume_buttons(int port, uint16_t buttons);
/* The game frame number of a port: how many times the game has committed its input there (each consume call). It keys
 * the port's recorded command stream; 0 for a port that does not exist. Thread-safe. */
uint64_t native_input_game_frame(int port);
/* Rebinding: wait for the next input of one device (NATIVE_DEV_*). Escape cancels. While waiting the game sees
 * neutral pads. poll returns 0 waiting, 1 captured (*out set), -1 cancelled
 * or idle. */
int native_input_capture_begin(int device);
/* Unified keyboard and mouse capture: accepts keys, mouse buttons, mouse wheel, and when allow_motion is nonzero
 * mouse look movement. F10 cancels; plain right click cancels unless Shift is held. */
int native_input_capture_begin_kbm(int allow_motion);
int native_input_capture_poll(NativeBind *out);
void native_input_capture_cancel(void);
int native_input_capturing(void);
/* Short label of a bind for Game Bindings ("X", "LB", "LS RIGHT", "MOUSE 1", "LOOK LEFT"). */
void native_bind_label(const NativeBind *bind, char *out, size_t cap);
/* Optional telemetry callback invoked on gamepad connect, disconnect, or assignment changes.
 * step_event is a short human-readable event description or NULL for a snapshot-only refresh. */
typedef void (*NativeInputEventHook)(const char *step_event);
void native_input_set_event_hook(NativeInputEventHook hook);
/* The in game console takes key downs and typed text before the game sees them. The host installs it (NULL removes it);
 * it answers nonzero for an event it took, which the game then never sees. Window thread. */
typedef int (*NativeInputConsoleOffer)(const SDL_Event *event);
void native_input_set_console_offer(NativeInputConsoleOffer offer);
/* Offers an event to the console. Answers nonzero when the console took it. */
int native_input_console_offer(const SDL_Event *event);
/* Whether the console is open, asked every update. While it answers nonzero the keyboard state the poll reads is never
 * sampled for the game or the menus: the pads publish neutral, and the keys held meanwhile stay blocked until released
 * after the console closes. The host installs it (NULL removes it). */
typedef int (*NativeInputConsoleOpen)(void);
void native_input_set_console_open(NativeInputConsoleOpen query);
int native_input_console_open(void);
/* Format connected input peripherals (keyboard/mouse, gamepads with player/type/VID:PID). */
size_t native_input_format_peripherals(char *out, size_t cap);
#ifdef __cplusplus
}
#endif
#endif
