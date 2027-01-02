/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The archived input tuning cvars: mouse, keyboard, touch and the per seat gamepad rows of the control options.
 */
#ifndef IN_TUNE_H
#define IN_TUNE_H

#include "in_keyboard.h"
#include "in_mouse.h"
#include "in_padproc.h"
#include "in_players.h"
#include "motech/cvar.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * One tuning row. A global row is one archived cvar named in_<row>. A seat row from IN_TUNE_LOOK_SENSITIVITY on has one
 * archived cvar for each of the IN_PLAYERS seats, named in_pad<seat from 1><Row>, for example in_pad2LookSensitivity. The mouse invert row
 * (IN_TUNE_MOUSE_INVERT) and the stick invert rows (IN_TUNE_LOOK_INVERT_Y, IN_TUNE_LOOK_INVERT_X, IN_TUNE_MOVE_INVERT_X,
 * IN_TUNE_MOVE_INVERT_Y) never share a cvar.
 */
typedef enum IN_Tune {
    IN_TUNE_MOUSE_SENSITIVITY,
    IN_TUNE_MOUSE_VERTICAL,
    IN_TUNE_MOUSE_INVERT,
    IN_TUNE_MOUSE_RAW,
    IN_TUNE_MOUSE_ACCEL,
    IN_TUNE_MOUSE_ACCEL_STRENGTH,
    IN_TUNE_MOUSE_SMOOTHING,
    IN_TUNE_WALK_SPEED,
    IN_TUNE_WHEEL_KEY,
    IN_TUNE_WHEEL_PICK,
    IN_TUNE_WHEEL_CURSOR_SPEED,
    IN_TUNE_WHEEL_SELECT,
    IN_TUNE_NUMBER_KEYS,
    IN_TUNE_TOUCH, /* console only: 0 on every platform, never a row of a desktop Options page */
    IN_TUNE_LOOK_SENSITIVITY,
    IN_TUNE_LOOK_VERTICAL,
    IN_TUNE_LOOK_INVERT_Y,
    IN_TUNE_LOOK_INVERT_X,
    IN_TUNE_LOOK_CURVE,
    IN_TUNE_MOVE_DEAD_ZONE,
    IN_TUNE_MOVE_SENSITIVITY,
    IN_TUNE_MOVE_INVERT_X,
    IN_TUNE_MOVE_INVERT_Y,
    IN_TUNE_LOOK_DEAD_ZONE,
    IN_TUNE_OUTER_DEAD_ZONE,
    IN_TUNE_DEAD_ZONE_SHAPE,
    IN_TUNE_TRIGGER_THRESHOLD,
    IN_TUNE_STICK_LAYOUT,
    IN_TUNE_VIBRATION,
    IN_TUNE_VIBRATION_STRENGTH,
    IN_TUNE_CONFIRM_BUTTON, /* an IN_ConfirmButton value */
    IN_TUNE_COUNT
} IN_Tune;

/** The values of the confirm button row. */
typedef enum IN_ConfirmButton {
    IN_CONFIRM_PAD,   /* no choice made: the pad of the seat decides, east for a Nintendo family pad, else south */
    IN_CONFIRM_SOUTH,
    IN_CONFIRM_EAST
} IN_ConfirmButton;

/**
 * Names every tuning cvar on the registry, the table of every seat included, without reading or migrating any. The run
 * line is checked against these names before IN_TuneRegister runs.
 * @param registry The cvar registry.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when the registry refuses a row.
 */
int IN_TuneDeclare(MoTechCvarRegistry *registry);

/**
 * Registers every tuning cvar on the registry, the table of every seat included. Runs after config.cfg was read: when the
 * migration marker is still 0, a global gamepad cvar the old config holds is copied once into the table of every seat
 * and the marker becomes 1.
 * @param registry The cvar registry of the engine.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when the registry refuses a row.
 */
int IN_TuneRegister(MoTechCvarRegistry *registry);

/**
 * Tells whether a row has one cvar per seat.
 * @param row An IN_Tune value.
 * @return True for a gamepad row, false for a global row or a row out of range.
 */
bool IN_TuneIsSeatRow(int row);

/**
 * Reads one tuning row.
 * @param seat Zero based seat below IN_PLAYERS. A global row ignores it.
 * @param row An IN_Tune value.
 * @return The cvar value. A value outside the range of the row is reported once on the host log and clamped. A seat or
 * row out of range gives 0.
 */
int IN_TuneGet(int seat, int row);

/**
 * Gives the limits of one tuning row.
 * @param row An IN_Tune value.
 * @param minimum Receives the smallest value.
 * @param maximum Receives the largest value.
 * @return True for a valid row, false for a row out of range.
 */
bool IN_TuneRange(int row, int *minimum, int *maximum);

/**
 * Gives the cvar name of one tuning row.
 * @param seat Zero based seat below IN_PLAYERS. A global row ignores it.
 * @param row An IN_Tune value.
 * @return The cvar name, or nullptr for a row or a seat out of range.
 */
const char *IN_TuneName(int seat, int row);

/**
 * Collects the gamepad rows of one seat.
 * @param seat Zero based seat below IN_PLAYERS.
 * @return The gamepad tuning from the cvars of the seat.
 */
IN_PadTuning IN_TunePad(int seat);

/**
 * Collects the keyboard rows.
 * @return The keyboard tuning from the cvars.
 */
IN_KeyboardTuning IN_TuneKeyboard(void);

/**
 * Collects the mouse rows.
 * @return The mouse tuning from the cvars.
 */
IN_MouseTune IN_TuneMouse(void);

#ifdef __cplusplus
}
#endif

#endif
