/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Per-player controller bindings: the data model behind Game Bindings. Pure C, no SDL calls: a bind names a
 * host input by number, n64c_input.c samples it. Each N64 input holds two slots per device (keyboard, gamepad,
 * mouse) for each of the four N64 ports. The text form is what the host archives in its config (n64c_input.h: the controls seam). */
#ifndef N64C_BINDS_H
#define N64C_BINDS_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum {
    N64C_ACT_A, N64C_ACT_B, N64C_ACT_Z, N64C_ACT_L, N64C_ACT_R, N64C_ACT_START,
    N64C_ACT_CUP, N64C_ACT_CDOWN, N64C_ACT_CLEFT, N64C_ACT_CRIGHT,
    N64C_ACT_DUP, N64C_ACT_DDOWN, N64C_ACT_DLEFT, N64C_ACT_DRIGHT,
    N64C_ACT_STICK_UP, N64C_ACT_STICK_DOWN, N64C_ACT_STICK_LEFT, N64C_ACT_STICK_RIGHT,
    N64C_ACT_LOOK_UP, N64C_ACT_LOOK_DOWN, N64C_ACT_LOOK_LEFT, N64C_ACT_LOOK_RIGHT, N64C_ACT_WALK,
    N64C_ACT_COUNT,
#if RAGE_NATIVE_SETTINGS
    N64C_ACT_MENU_UP = N64C_ACT_COUNT, N64C_ACT_MENU_DOWN, N64C_ACT_MENU_LEFT, N64C_ACT_MENU_RIGHT,
    N64C_ACT_MENU_CONFIRM, N64C_ACT_MENU_BACK, N64C_ACT_MENU_PAUSE,
    N64C_ALL_ACT_COUNT
#else
    N64C_ALL_ACT_COUNT = N64C_ACT_COUNT
#endif
} N64cAction;
#if RAGE_NATIVE_SETTINGS
static inline int n64c_action_is_menu(int action) { return action >= N64C_ACT_MENU_UP; }
#endif
typedef enum {
    N64C_BIND_NONE, N64C_BIND_KEY /* code = scancode */, N64C_BIND_PAD_BUTTON /* code = button */,
    N64C_BIND_PAD_AXIS /* code = axis, dir = side */, N64C_BIND_MOUSE_BUTTON /* code = button 1.. */,
    N64C_BIND_MOUSE_LOOK /* code = 0 x or 1 y, dir = side */
} N64cBindKind;
/* Wheel directions share the mouse slots, outside SDL's button-number range. */
enum { N64C_MOUSE_WHEEL_UP = 256, N64C_MOUSE_WHEEL_DOWN };
enum { N64C_DEV_KEYBOARD, N64C_DEV_GAMEPAD, N64C_DEV_MOUSE, N64C_DEV_COUNT };
enum { N64C_SLOTS_PER_DEVICE = 2, N64C_SLOT_COUNT = N64C_DEV_COUNT * N64C_SLOTS_PER_DEVICE, N64C_PLAYERS = 4 };
typedef struct {
    unsigned char kind;
    signed char dir; /* -1 or 1 for axes and look, else 0 */
    short code;
} N64cBind;
typedef struct { N64cBind slot[N64C_ALL_ACT_COUNT][N64C_SLOT_COUNT]; } N64cPlayerBinds;
/* One gamepad's scheme: two gamepad slots per action. A pad with no entry plays the position defaults. */
enum { N64C_BIND_PADS = 16, N64C_BIND_ID_MAX = 96 };
/* The control schemes a player plays, by number: 0 NORMAL, 1 ARCADE, 2 PC. */
enum { N64C_SCHEMES = 3 };
typedef struct { N64cBind slot[N64C_ALL_ACT_COUNT][N64C_SLOTS_PER_DEVICE]; } N64cPadMap;
typedef struct {
    char id[N64C_BIND_ID_MAX]; /* "pad:<GUID>:<n>" (n64c_assign.h), empty: unused entry */
    N64cPadMap map;
} N64cPadScheme;
typedef struct {
    N64cPlayerBinds player[N64C_PLAYERS];
    unsigned device_override[N64C_PLAYERS]; /* explicitly edited devices, including an empty map */
    int deadzone, button_threshold; /* raw SDL axis units */
    int mouse_sensitivity;          /* look units per pixel of motion */
    int mouse_invert, look_sensitivity, walk_toggle, rumble;
    /* Per gamepad schemes. The gamepad slots of player[] are the legacy per port table and stay for the build without
     * native settings. The keyboard and mouse scheme is the keyboard and mouse slots of player[0]. */
    int pad_count;
    N64cPadScheme pad[N64C_BIND_PADS];
    /* What a pad with no scheme of its own starts from when the file held an edited gamepad template (the store's
     * pad_template, written by the settings of an older build). */
    int has_template;
    N64cPadMap pad_template;
} N64cBinds;
typedef enum {
    N64C_TUNE_MOUSE_SENSITIVITY, N64C_TUNE_MOUSE_INVERT, N64C_TUNE_DEADZONE,
    N64C_TUNE_LOOK_SENSITIVITY, N64C_TUNE_WALK_TOGGLE, N64C_TUNE_RUMBLE, N64C_TUNE_COUNT
} N64cInputTuning;
typedef struct {
    const char *cvar;
    int minimum, maximum, initial;
} N64cTuningRange;
extern const N64cTuningRange n64c_tuning_ranges[N64C_TUNE_COUNT];
/* Raw SDL axis units. The factory stick dead zone, the value of the factory setting of the dead zone slider. */
enum { N64C_DEADZONE_FACTORY_RAW = 8000 };
/* The raw value past which a pad axis counts as a pressed button: a little under half of the 32767 full range, as it has
 * always been. The store keeps it (button_threshold); the code reads it from there. */
enum { N64C_BUTTON_THRESHOLD_FACTORY_RAW = 16000 };
int n64c_deadzone_from_percent(int percent);
int n64c_deadzone_to_percent(int raw);
int n64c_binds_tuning_get(const N64cBinds *binds, N64cInputTuning setting);
int n64c_binds_tuning_set(N64cBinds *binds, N64cInputTuning setting, int value);

/* Slots 0-1 are keyboard, 2-3 gamepad, 4-5 mouse. */
static inline int n64c_bind_slot_device(int slot) { return slot / N64C_SLOTS_PER_DEVICE; }
int n64c_bind_fits(int device, const N64cBind *bind); /* a bind may only sit in a slot of its own device (or be none) */
int n64c_mouse_bind_supported(const N64cBind *bind); /* SDL mouse mask, wheel pulses and look axes */
int n64c_bind_equal(const N64cBind *a, const N64cBind *b);
const char *n64c_action_name(int action);
/* Factory bindings (n64c_input_config.c): player 1 owns the keyboard, players 1-4 their gamepad. */
void n64c_binds_defaults(N64cBinds *binds);
void n64c_binds_player_defaults(N64cBinds *binds, int player);
void n64c_binds_player_scheme_defaults(N64cBinds *binds, int player, int scheme);
/* The store of the host carries a version (N64C_BINDS_VERSION). A store of no version marked no device as edited, so what the
 * player had changed was told by comparing it to the factory tables of the releases then. This does that comparison once:
 * every device whose slots equal no such table gets its device_override flag. It never clears a flag. After it the flag is
 * the only truth and the factory tables may change. The host calls it when the store it read has a version below
 * N64C_BINDS_VERSION and writes the store again. */
enum { N64C_BINDS_VERSION = 1 };
void n64c_binds_migrate_unversioned(N64cBinds *binds);
/* The table a player plays: the stored slots of a device flagged in device_override, the factory table of the scheme for
 * every other device. */
void n64c_binds_player_effective(const N64cBinds *binds, int player, int scheme, N64cPlayerBinds *out);
int n64c_binds_has_mouse(const N64cBinds *binds);
#if RAGE_NATIVE_SETTINGS
/* Back takes precedence over pause on a control they share (the rule n64c_binds_conflict states), so pause leaves that
 * control in the table a player is sampled from. */
void n64c_binds_back_takes_pause(N64cPlayerBinds *table);
#endif
/* Whether the pad of this id has the Nintendo layout (SDL labels its east button A), asked of the input layer. It only
 * decides the factory menu confirm and back of a pad that has no scheme the player made. */
int n64c_input_pad_label_swap(const char *pad_id);
/* Gamepad schemes. The default of a pad is by button position (Control Options design 2, section 6): L1 and South jump
 * (the N64 R button), R1 fire (Z), R2 alt fire (B), L2 weapon wheel / select (A), West and D-Pad Left previous weapon
 * (D-Left), East and D-Pad Right next weapon (D-Right), sticks, remaining d-pad and Start as before. The map names
 * every action, menu actions included. */
void n64c_binds_pad_defaults(N64cPadMap *out);
/* True when map equals the unedited factory gamepad defaults of the prior release (standard or Nintendo-swapped menu
 * face buttons), so loading an old reset scheme upgrades to the current defaults while any custom edit stays intact. */
int n64c_binds_pad_is_previous_defaults(const N64cPadMap *map);
const N64cPadScheme *n64c_binds_pad_find(const N64cBinds *binds, const char *id);
/* Player's legacy gamepad slots, when they were edited (the device_override flag). Fills out with them and returns 1, else
 * returns 0. */
int n64c_binds_legacy_pad(const N64cBinds *binds, int player, N64cPadMap *out);
/* What a pad with no scheme of its own plays on port (0..3, -1 when unknown): the edited legacy gamepad slots of that
 * port's player, else the edited template of the file, else the defaults. A pad with a scheme never reads this. */
void n64c_binds_pad_base(const N64cBinds *binds, int port, N64cPadMap *out);
/* The map a pad plays on port: its stored scheme, else the base above. */
void n64c_binds_pad_map(const N64cBinds *binds, const char *id, int port, N64cPadMap *out);
/* Edit one slot (0 or 1) of one pad's scheme. A pad with no scheme starts from its base. Touches no other pad, no
 * other player and no keyboard or mouse slot. The 17th scheme drops the oldest. Returns 0 and changes nothing when the id,
 * action, slot or bind does not fit. */
int n64c_binds_pad_set(N64cBinds *binds, const char *id, int port, int action, int slot, N64cBind bind);
/* The gamepad slots of one port's table: the map of the pad that plays it (pad_id, "" for none, which leaves the slots
 * empty). layout 2 is the PC layout, which looks with the look actions: a right stick axis held by a C button moves to the
 * matching look action. */
void n64c_binds_compose_pad(const N64cBinds *binds, const char *pad_id, int port, int layout, N64cPlayerBinds *out);
/* SET DEFAULT BINDINGS of one pad: its scheme becomes the position defaults, whatever the base was. Returns 0 for an id
 * that does not fit. */
int n64c_binds_pad_reset(N64cBinds *binds, const char *id);
/* Reset only the keyboard and mouse scheme (player 0's keyboard and mouse slots and override bits), leaving every pad
 * scheme and every other player untouched. */
void n64c_binds_kbm_reset(N64cBinds *binds);
/* A bind conflicts when another action of the same scheme holds it. Menu and game actions are told apart as for players.
 * Reports the first such holder. */
int n64c_binds_pad_conflict(const N64cPadMap *map, int action, int slot, int *other_action);
int n64c_binds_kbm_conflict(const N64cPlayerBinds *kbm, int action, int slot, int *other_action);
/* Returns 0 and changes nothing if the arguments are out of range or the bind does not fit the slot. */
int n64c_binds_set(N64cBinds *binds, int player, int action, int slot, N64cBind bind);
/* A bind is in conflict when another action on the same port, or on any port for the shared keyboard and mouse,
 * holds the same bind. Reports the first such holder; returns 0 for none. */
int n64c_binds_conflict(const N64cBinds *binds, int player, int action, int slot, int *other_player,
                        int *other_action);
int n64c_binds_conflict_count(const N64cBinds *binds);
int n64c_binds_player_has_device(const N64cBinds *binds, int player, int device);
int n64c_binds_has_mouse_look(const N64cBinds *binds);
/* Text file form. parse starts from the contents of *binds and overrides what the text names; on a refusal it
 * returns 0, writes "line N: reason" to err and leaves *binds unchanged. */
size_t n64c_binds_format(const N64cBinds *binds, char *buf, size_t cap); /* bytes needed without the NUL */
int n64c_binds_parse(N64cBinds *binds, const char *text, char *err, size_t errcap);
#ifdef __cplusplus
}
#endif
#endif
