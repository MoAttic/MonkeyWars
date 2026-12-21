/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hand-written host input adapter. SDL is sampled by the window owner; guest SI
 * reads only the last complete snapshot, never pumps a window from a guest thread.
 * Four N64 ports: port N reads the Nth gamepad that was plugged in (hot-plug aware) plus whichever keyboard and
 * mouse binds that player holds (in_binds.h). */
#ifndef NATIVE_INPUT_H
#define NATIVE_INPUT_H
#include <stdint.h>
#include "in_binds.h"
#include "in_assign.h"
#include "ui/button_icons.h"
#include "in_keyboard.h"
#include "in_cont.h"
#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#include "game/src/ENGINE/CONTPAD/n64c_weapon_select.h"
int IN_RumblePresent(int port);
int IN_Rumble(int port, int on);
int IN_RumbleLevel(int port, float level);
enum {
    NATIVE_PAD_A = 0x8000, NATIVE_PAD_B = 0x4000, NATIVE_PAD_Z = 0x2000,
    NATIVE_PAD_START = 0x1000, NATIVE_PAD_UP = 0x0800, NATIVE_PAD_DOWN = 0x0400,
    NATIVE_PAD_LEFT = 0x0200, NATIVE_PAD_RIGHT = 0x0100,
    NATIVE_PAD_L = 0x0020, NATIVE_PAD_R = 0x0010,
    NATIVE_PAD_CUP = 0x0008, NATIVE_PAD_CDOWN = 0x0004,
    NATIVE_PAD_CLEFT = 0x0002, NATIVE_PAD_CRIGHT = 0x0001
};
/* Bit of the SI button word for an action; 0 for the four stick directions. */
unsigned IN_ActionButton(int action);
/* The live bind table, valid before start and after stop. Edit it with IN_BindsSet(), then call
 * IN_BindsCommit() to keep the change. Only the window thread may touch it. */
NativeBinds *IN_Binds(void);
/* The controls seam. The host program binds a context with two callbacks and owns the file and its lifecycle: the shim
 * reads and writes no controls file (the host archives the table in its one config file, with the text form of
 * IN_BindsFormat / IN_BindsParse). Both callbacks run on the window thread, with no shim lock held.
 *   load:    at every input start, with a copy of the table in force (the factory table until something else was kept);
 *            fills it from the host's archive and returns true, or returns false when it has none (the table stays).
 *   request: when Game Bindings asks to keep an edit, with the complete table requested. The host validates it,
 *            applies it to its own state and saves its archive (atomically), and returns true only when all of that held.
 *            On false it has changed nothing and writes the reason into error (capacity bytes, supplied by the shim); the
 *            shim then puts the table back to the last one the host accepted and reports the reason.
 * The context is borrowed: the host keeps it alive from bind until IN_HostUnbind. The registration is the host's
 * and outlives native_game_main and every IN_Start/stop: the host binds before calling it, the game's boot binds its
 * flags-only host only when none is bound, and only IN_HostUnbind removes a binding. With none bound the Controls
 * page refuses every change. There is no file fallback. */
typedef bool (*NativeInputLoadFn)(void *context, NativeBinds *binds);
typedef bool (*NativeInputRequestFn)(void *context, const NativeBinds *requested, char *error, size_t capacity);
/* False, with nothing changed, when a callback is missing or a host is already bound. */
bool IN_HostBind(void *context, NativeInputLoadFn load, NativeInputRequestFn request);
void IN_HostUnbind(void);
/* Keeps the edit made to the live table: asks the host. True: the host accepted and saved it. False: the table is back to
 * the last accepted one and error says why. */
bool IN_BindsCommit(char *error, size_t capacity);
/* Factory bindings applied to the live table (all players or one), then committed as above. */
bool IN_BindsReset(int player /* -1 = all */, char *error, size_t capacity);
/* Device registry and player assignment (in_assign.h). The keyboard and mouse is the device "kbm" and each gamepad is
 * "pad:<GUID>:<n>". Each device plays for one player, or none. Registering is optional and belongs to the host like the
 * controls seam above: without it an edit lasts for the run.
 *   load:    at every input start, fills the stored choices and returns true, or returns false when there are none.
 *   request: when an edit is made, with the choices to keep. True only when the host saved them. On false the shim puts the
 *            assignment back and reports the reason.
 * Both run on the window thread. The context is borrowed until IN_AssignUnbind. */
typedef bool (*NativeInputAssignLoadFn)(void *context, NativeAssignStore *store);
typedef bool (*NativeInputAssignRequestFn)(void *context, const NativeAssignStore *store, char *error, size_t capacity);
bool IN_AssignBind(void *context, NativeInputAssignLoadFn load, NativeInputAssignRequestFn request);
void IN_AssignUnbind(void);
/* One connected input as the assign page lists it: the keyboard and mouse first, then pads in connect order. player is
 * 0 for NONE, 1 to 4 otherwise. Returns how many were written. Window thread only. */
typedef struct {
    char id[NATIVE_ASSIGN_ID_MAX];
    char name[64];
    int player;
    unsigned choices; /* bit (p - 1) is set when IN_AssignChoices offers player p to this input */
} NativeInputDevice;
int IN_Devices(NativeInputDevice *out, int capacity);
int IN_AssignIsAuto(void);
/* The id of the pad that plays port (0..3), or "" when none does. Window thread only. The pointer is valid until the next
 * input update. */
const char *IN_PortPadId(int port);
/* Edit from the assign page (player 0 is OFF, 1 to 4 is ON with that player). Only a number IN_AssignChoices offers is
 * taken. Swaps with any device that holds the player. Refused inside a match. */
bool IN_InputAssignSet(const char *id, int player, char *error, size_t capacity);
/* Back to the defaults: detected inputs sequentially on players 1 through 4 in connect order. */
bool IN_InputAssignAuto(char *error, size_t capacity);
/* A match starts (1) or ends (0). Starting fixes the roster of players, so a pad plugged in later waits for the next one. */
void IN_MatchLock(int locked);
/* The id of the pad that last had a button pressed, or "" (the assign page focuses its row). */
const char *IN_LastPad(void);
/* Counts the pad button presses. The page focuses the row of the last pad when this changes. */
unsigned IN_LastPadSerial(void);
/* Keyboard behavior (walk mode and speed, weapon wheel key). The host gives a function that fills the tuning, called
 * once per IN_Update on the window thread. A value out of range, or no source, leaves the factory values with
 * the old walk toggle of the binds. The host copies the settings store's keyboard fields in. */
typedef void (*NativeKeyboardSourceFn)(NativeKeyboardTuning *out);
void IN_KeyboardSource(NativeKeyboardSourceFn source);
/* TEST VIBRATION: the pad with this id rumbles 300 ms where SDL reports a rumble motor and shows the menu gold for 600 ms
 * where it reports a colour light (a pad with player lamps only blinks them). The count runs in input frames. Nothing is
 * asked of a capability the pad does not report. Returns 1 when the pad was asked for something, else 0. */
int IN_Identify(const char *id);
/* Periodic vibrate and LED blink while configuring a player's controls (CONFIGURE INPUT DEVICES / GAME BINDINGS).
 * player is 1..4 to pulse that player's assigned gamepad at a regular interval, or 0 to stop and restore standing LEDs.
 * Window thread only. */
void IN_ConfigurePulsePlayer(int player);
/* The cadence that names a player on its pad: every NATIVE_CADENCE_PERIOD_FRAMES input frames, PLAYER N rumbles and blinks
 * its light N times, NATIVE_CADENCE_GAP_FRAMES apart (one beat for player 0 or 1). */
enum { NATIVE_CADENCE_PERIOD_FRAMES = 96, NATIVE_CADENCE_GAP_FRAMES = 14, NATIVE_CADENCE_RUMBLE_MS = 90,
       NATIVE_CADENCE_LED_FRAMES = 7 };
/* 1 when frame (0 up to NATIVE_CADENCE_PERIOD_FRAMES - 1 of the period) starts a beat of player's cadence. */
int IN_CadenceBeat(int frame, int player);
/* The cadence rumble and LED identification of the input Select Players shows for PLAYER player (1..4): the pad with this
 * id beats player's cadence. NULL, "" or "kbm" stops rumble and restores the standing light at once. Window thread only. */
void IN_FocusHeartbeat(const char *id, int player);
/* Select Players player first edits (IN_AssignPlayerPlug and IN_AssignPlayerGive). Player 1 is never unplugged. */
bool IN_InputAssignPlayerPlug(int player, bool on, char *error, size_t capacity);
bool IN_InputAssignPlayerGive(int player, const char *id, char *error, size_t capacity);
/* Select Players stages its edits: while staged an edit plays at once and the host keeps nothing. The
 * save on Go Back asks the host to keep the table as it is and ends the staging. Window thread only. */
void IN_AssignStage(bool staged);
bool IN_AssignSave(char *error, size_t capacity);
/* Rescan connected SDL3 gamepads cleanly: updates SDL gamepad state, drops disconnected pads, opens newly connected ones,
 * and refreshes port bindings, standing LEDs, and presence. Window thread only. */
bool IN_RefreshDevices(void);
/* PLUGGED IN of an input: ON takes the lowest free player (IN_AssignPlug). Refused inside a match or with no player free. */
bool IN_InputAssignPlug(const char *id, int on, char *error, size_t capacity);
/* SET DEFAULT BINDINGS of an input: the factory bindings of the player it plays for. Refused while it is not plugged in. */
bool IN_AssignDefaults(const char *id, char *error, size_t capacity);
/* A NULL window and a headless window (the host made it with no display) disable live
 * input. A headless window still loads the archived tuning the guest menus read. */
int IN_Start(SDL_Window *window, int headless);
void IN_Event(const SDL_Event *event);
void IN_Update(void);
void IN_BackgroundPause(void);
void IN_BackgroundResume(void);
void IN_Stop(void);
int IN_Axis(int raw, int deadzone);
/* Gamepad owning an N64 port (NULL name = none) and the port's presence as the guest sees it. */
const char *IN_PadName(int port);
int IN_PortPresent(int port);
/* Standardized button prompt family for a player port (0..3) from that player's assigned device,
 * and for menus (always follows Player 1's assigned device). Thread-safe. */
InputFamily input_player_family(int port);
InputFamily input_menu_family(void);
/* Acknowledge the live button levels used by a game input frame. */
void IN_ConsumeButtons(int port, uint16_t buttons);
/* The game frame number of a port: how many times the game has committed its input there (each consume call). It keys
 * the port's recorded command stream; 0 for a port that does not exist. Thread-safe. */
uint64_t IN_GameFrame(int port);
/* Rebinding: wait for the next input of one device (NATIVE_DEV_*). Escape cancels. While waiting the game sees
 * neutral pads. poll returns 0 waiting, 1 captured (*out set), -1 cancelled
 * or idle. */
int IN_CaptureBegin(int device);
/* Unified keyboard and mouse capture: accepts keys, mouse buttons, mouse wheel, and when allow_motion is nonzero
 * mouse look movement. F10 cancels; plain right click cancels unless Shift is held. */
int IN_CaptureBeginKbm(int allow_motion);
int IN_CapturePoll(NativeBind *out);
void IN_CaptureCancel(void);
int IN_Capturing(void);
/* Short label of a bind for Game Bindings ("X", "LB", "LS RIGHT", "MOUSE 1", "LOOK LEFT"). */
void IN_BindLabel(const NativeBind *bind, char *out, size_t cap);
/* Optional telemetry callback invoked on gamepad connect, disconnect, or assignment changes.
 * step_event is a short human-readable event description or NULL for a snapshot-only refresh. */
typedef void (*NativeInputEventHook)(const char *step_event);
void IN_SetEventHook(NativeInputEventHook hook);
/* The in game console takes key downs and typed text before the game sees them. The host installs it (NULL removes it);
 * it answers nonzero for an event it took, which the game then never sees. Window thread. */
typedef int (*NativeInputConsoleOffer)(const SDL_Event *event);
void IN_SetConsoleOffer(NativeInputConsoleOffer offer);
/* Offers an event to the console. Answers nonzero when the console took it. */
int IN_ConsoleOffer(const SDL_Event *event);
/* Whether the console is open, asked every update. While it answers nonzero the keyboard state the poll reads is never
 * sampled for the game or the menus: the pads publish neutral, and the keys held meanwhile stay blocked until released
 * after the console closes. The host installs it (NULL removes it). */
typedef int (*NativeInputConsoleOpen)(void);
void IN_SetConsoleOpen(NativeInputConsoleOpen query);
int IN_ConsoleOpen(void);
/* Format connected input peripherals (keyboard/mouse, gamepads with player/type/VID:PID). */
size_t IN_FormatPeripherals(char *out, size_t cap);
#ifdef __cplusplus
}
#endif
#endif
