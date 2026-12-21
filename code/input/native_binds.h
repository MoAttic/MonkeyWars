/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Per-player controller bindings: the data model behind Game Bindings. Pure C, no SDL calls: a bind names a
 * host input by number, native_input.c samples it. Each N64 input holds two slots per device (keyboard, gamepad,
 * mouse) for each of the four N64 ports. The text form is what the host archives in its config (native_input.h: the controls seam). */
#ifndef NATIVE_BINDS_H
#define NATIVE_BINDS_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef enum {
    NATIVE_ACT_A, NATIVE_ACT_B, NATIVE_ACT_Z, NATIVE_ACT_L, NATIVE_ACT_R, NATIVE_ACT_START,
    NATIVE_ACT_CUP, NATIVE_ACT_CDOWN, NATIVE_ACT_CLEFT, NATIVE_ACT_CRIGHT,
    NATIVE_ACT_DUP, NATIVE_ACT_DDOWN, NATIVE_ACT_DLEFT, NATIVE_ACT_DRIGHT,
    NATIVE_ACT_STICK_UP, NATIVE_ACT_STICK_DOWN, NATIVE_ACT_STICK_LEFT, NATIVE_ACT_STICK_RIGHT,
    NATIVE_ACT_LOOK_UP, NATIVE_ACT_LOOK_DOWN, NATIVE_ACT_LOOK_LEFT, NATIVE_ACT_LOOK_RIGHT, NATIVE_ACT_WALK,
    NATIVE_ACT_COUNT,
    NATIVE_ACT_MENU_UP = NATIVE_ACT_COUNT, NATIVE_ACT_MENU_DOWN, NATIVE_ACT_MENU_LEFT, NATIVE_ACT_MENU_RIGHT,
    NATIVE_ACT_MENU_CONFIRM, NATIVE_ACT_MENU_BACK, NATIVE_ACT_MENU_PAUSE,
    NATIVE_ALL_ACT_COUNT
} NativeAction;
static inline int native_action_is_menu(int action) { return action >= NATIVE_ACT_MENU_UP; }
typedef enum {
    NATIVE_BIND_NONE, NATIVE_BIND_KEY /* code = scancode */, NATIVE_BIND_PAD_BUTTON /* code = button */,
    NATIVE_BIND_PAD_AXIS /* code = axis, dir = side */, NATIVE_BIND_MOUSE_BUTTON /* code = button 1.. */,
    NATIVE_BIND_MOUSE_LOOK /* code = 0 x or 1 y, dir = side */
} NativeBindKind;
/* Wheel directions share the mouse slots, outside SDL's button-number range. */
enum { NATIVE_MOUSE_WHEEL_UP = 256, NATIVE_MOUSE_WHEEL_DOWN };
enum { NATIVE_DEV_KEYBOARD, NATIVE_DEV_GAMEPAD, NATIVE_DEV_MOUSE, NATIVE_DEV_COUNT };
enum { NATIVE_SLOTS_PER_DEVICE = 2, NATIVE_SLOT_COUNT = NATIVE_DEV_COUNT * NATIVE_SLOTS_PER_DEVICE, NATIVE_PLAYERS = 4 };
typedef struct {
    unsigned char kind;
    signed char dir; /* -1 or 1 for axes and look, else 0 */
    short code;
} NativeBind;
typedef struct { NativeBind slot[NATIVE_ALL_ACT_COUNT][NATIVE_SLOT_COUNT]; } NativePlayerBinds;
/* One gamepad's scheme: two gamepad slots per action. A pad with no entry plays the position defaults. */
enum { NATIVE_BIND_PADS = 16, NATIVE_BIND_ID_MAX = 96 };
/* The control schemes a player plays, by number: 0 NORMAL, 1 ARCADE, 2 PC. */
enum { NATIVE_SCHEMES = 3 };
typedef struct { NativeBind slot[NATIVE_ALL_ACT_COUNT][NATIVE_SLOTS_PER_DEVICE]; } NativePadMap;
typedef struct {
    char id[NATIVE_BIND_ID_MAX]; /* "pad:<GUID>:<n>" (native_assign.h), empty: unused entry */
    NativePadMap map;
} NativePadScheme;
typedef struct {
    NativePlayerBinds player[NATIVE_PLAYERS];
    unsigned device_override[NATIVE_PLAYERS]; /* explicitly edited devices, including an empty map */
    int deadzone, button_threshold; /* raw SDL axis units */
    int mouse_sensitivity;          /* look units per pixel of motion */
    int mouse_invert, look_sensitivity, walk_toggle, rumble;
    /* Per gamepad schemes. The gamepad slots of player[] are the legacy per port table and stay for the build without
     * native settings. The keyboard and mouse scheme is the keyboard and mouse slots of player[0]. */
    int pad_count;
    NativePadScheme pad[NATIVE_BIND_PADS];
    /* What a pad with no scheme of its own starts from when the file held an edited gamepad template (the store's
     * pad_template, written by the settings of an older build). */
    int has_template;
    NativePadMap pad_template;
} NativeBinds;
typedef enum {
    NATIVE_TUNE_MOUSE_SENSITIVITY, NATIVE_TUNE_MOUSE_INVERT, NATIVE_TUNE_DEADZONE,
    NATIVE_TUNE_LOOK_SENSITIVITY, NATIVE_TUNE_WALK_TOGGLE, NATIVE_TUNE_RUMBLE, NATIVE_TUNE_COUNT
} NativeInputTuning;
typedef struct {
    const char *cvar;
    int minimum, maximum, initial;
} NativeTuningRange;
extern const NativeTuningRange native_tuning_ranges[NATIVE_TUNE_COUNT];
/* Raw SDL axis units. The factory stick dead zone, the value of the factory setting of the dead zone slider. */
enum { NATIVE_DEADZONE_FACTORY_RAW = 8000 };
/* The raw value past which a pad axis counts as a pressed button: a little under half of the 32767 full range, as it has
 * always been. The store keeps it (button_threshold); the code reads it from there. */
enum { NATIVE_BUTTON_THRESHOLD_FACTORY_RAW = 16000 };
int native_deadzone_from_percent(int percent);
int native_deadzone_to_percent(int raw);
int native_binds_tuning_get(const NativeBinds *binds, NativeInputTuning setting);
int native_binds_tuning_set(NativeBinds *binds, NativeInputTuning setting, int value);

/* Slots 0-1 are keyboard, 2-3 gamepad, 4-5 mouse. */
static inline int native_bind_slot_device(int slot) { return slot / NATIVE_SLOTS_PER_DEVICE; }
int native_bind_fits(int device, const NativeBind *bind); /* a bind may only sit in a slot of its own device (or be none) */
int native_mouse_bind_supported(const NativeBind *bind); /* SDL mouse mask, wheel pulses and look axes */
int native_bind_equal(const NativeBind *a, const NativeBind *b);
const char *native_action_name(int action);
/* Factory bindings (native_input_config.c): player 1 owns the keyboard, players 1-4 their gamepad. */
void native_binds_defaults(NativeBinds *binds);
void native_binds_player_defaults(NativeBinds *binds, int player);
void native_binds_player_scheme_defaults(NativeBinds *binds, int player, int scheme);
/* The store of the host carries a version (NATIVE_BINDS_VERSION). A store of no version marked no device as edited, so what the
 * player had changed was told by comparing it to the factory tables of the releases then. This does that comparison once:
 * every device whose slots equal no such table gets its device_override flag. It never clears a flag. After it the flag is
 * the only truth and the factory tables may change. The host calls it when the store it read has a version below
 * NATIVE_BINDS_VERSION and writes the store again. */
enum { NATIVE_BINDS_VERSION = 1 };
void native_binds_migrate_unversioned(NativeBinds *binds);
/* The table a player plays: the stored slots of a device flagged in device_override, the factory table of the scheme for
 * every other device. */
void native_binds_player_effective(const NativeBinds *binds, int player, int scheme, NativePlayerBinds *out);
int native_binds_has_mouse(const NativeBinds *binds);
/* Back takes precedence over pause on a control they share (the rule native_binds_conflict states), so pause leaves that
 * control in the table a player is sampled from. */
void native_binds_back_takes_pause(NativePlayerBinds *table);
/* Whether the pad of this id has the Nintendo layout (SDL labels its east button A), asked of the input layer. It only
 * decides the factory menu confirm and back of a pad that has no scheme the player made. */
int native_input_pad_label_swap(const char *pad_id);
/* Gamepad schemes. The default of a pad is by button position (Control Options design 2, section 6): L1 and South jump
 * (the N64 R button), R1 fire (Z), R2 alt fire (B), L2 weapon wheel / select (A), West and D-Pad Left previous weapon
 * (D-Left), East and D-Pad Right next weapon (D-Right), sticks, remaining d-pad and Start as before. The map names
 * every action, menu actions included. */
void native_binds_pad_defaults(NativePadMap *out);
/* True when map equals the unedited factory gamepad defaults of the prior release (standard or Nintendo-swapped menu
 * face buttons), so loading an old reset scheme upgrades to the current defaults while any custom edit stays intact. */
int native_binds_pad_is_previous_defaults(const NativePadMap *map);
const NativePadScheme *native_binds_pad_find(const NativeBinds *binds, const char *id);
/* Player's legacy gamepad slots, when they were edited (the device_override flag). Fills out with them and returns 1, else
 * returns 0. */
int native_binds_legacy_pad(const NativeBinds *binds, int player, NativePadMap *out);
/* What a pad with no scheme of its own plays on port (0..3, -1 when unknown): the edited legacy gamepad slots of that
 * port's player, else the edited template of the file, else the defaults. A pad with a scheme never reads this. */
void native_binds_pad_base(const NativeBinds *binds, int port, NativePadMap *out);
/* The map a pad plays on port: its stored scheme, else the base above. */
void native_binds_pad_map(const NativeBinds *binds, const char *id, int port, NativePadMap *out);
/* Edit one slot (0 or 1) of one pad's scheme. A pad with no scheme starts from its base. Touches no other pad, no
 * other player and no keyboard or mouse slot. The 17th scheme drops the oldest. Returns 0 and changes nothing when the id,
 * action, slot or bind does not fit. */
int native_binds_pad_set(NativeBinds *binds, const char *id, int port, int action, int slot, NativeBind bind);
/* The gamepad slots of one port's table: the map of the pad that plays it (pad_id, "" for none, which leaves the slots
 * empty). layout 2 is the PC layout, which looks with the look actions: a right stick axis held by a C button moves to the
 * matching look action. */
void native_binds_compose_pad(const NativeBinds *binds, const char *pad_id, int port, int layout, NativePlayerBinds *out);
/* SET DEFAULT BINDINGS of one pad: its scheme becomes the position defaults, whatever the base was. Returns 0 for an id
 * that does not fit. */
int native_binds_pad_reset(NativeBinds *binds, const char *id);
/* Reset only the keyboard and mouse scheme (player 0's keyboard and mouse slots and override bits), leaving every pad
 * scheme and every other player untouched. */
void native_binds_kbm_reset(NativeBinds *binds);
/* A bind conflicts when another action of the same scheme holds it. Menu and game actions are told apart as for players.
 * Reports the first such holder. */
int native_binds_pad_conflict(const NativePadMap *map, int action, int slot, int *other_action);
int native_binds_kbm_conflict(const NativePlayerBinds *kbm, int action, int slot, int *other_action);
/* Returns 0 and changes nothing if the arguments are out of range or the bind does not fit the slot. */
int native_binds_set(NativeBinds *binds, int player, int action, int slot, NativeBind bind);
/* A bind is in conflict when another action on the same port, or on any port for the shared keyboard and mouse,
 * holds the same bind. Reports the first such holder; returns 0 for none. */
int native_binds_conflict(const NativeBinds *binds, int player, int action, int slot, int *other_player,
                        int *other_action);
int native_binds_conflict_count(const NativeBinds *binds);
int native_binds_player_has_device(const NativeBinds *binds, int player, int device);
int native_binds_has_mouse_look(const NativeBinds *binds);
/* Text file form. parse starts from the contents of *binds and overrides what the text names; on a refusal it
 * returns 0, writes "line N: reason" to err and leaves *binds unchanged. */
size_t native_binds_format(const NativeBinds *binds, char *buf, size_t cap); /* bytes needed without the NUL */
int native_binds_parse(NativeBinds *binds, const char *text, char *err, size_t errcap);
#ifdef __cplusplus
}
#endif
#endif
