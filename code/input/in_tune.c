/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The archived input tuning cvars: mouse, keyboard, touch and the per seat gamepad rows of the control options.
 */
#include "in_tune.h"

#include <ctype.h>
#include <stdio.h>

#include "in_log.h"
#include "in_ranges.h"
#include "in_runner.h"
#include "in_sdl.h"
#include "qcommon/com_format.h"

#define SEAT_NAME_BYTES 40
#define MIGRATED_CVAR "in_seatTuneMigrated"

/* A row named in_<row>. From IN_TUNE_LOOK_SENSITIVITY on the name is the global cvar of the old config, which the one
 * time migration reads, and each seat owns in_pad<seat><Row>. */
static const struct {
    const char *name;
    int initial, minimum, maximum;
} rows[IN_TUNE_COUNT] = {
    [IN_TUNE_MOUSE_SENSITIVITY] = {"in_mouseSensitivity", IN_MOUSE_SENSITIVITY_DEFAULT, IN_RANGE_MOUSE_SENSITIVITY_MIN, IN_RANGE_MOUSE_SENSITIVITY_MAX},
    [IN_TUNE_MOUSE_VERTICAL] = {"in_mouseVertical", 100, IN_RANGE_RATIO_MIN, IN_RANGE_RATIO_MAX},
    [IN_TUNE_MOUSE_INVERT] = {"in_mouseInvert", 0, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_MOUSE_RAW] = {"in_mouseRaw", 1, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_MOUSE_ACCEL] = {"in_mouseAccel", 0, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_MOUSE_ACCEL_STRENGTH] = {"in_mouseAccelStrength", IN_MOUSE_ACCEL_STRENGTH_DEFAULT, 0, IN_RANGE_PERCENT_MAX},
    [IN_TUNE_MOUSE_SMOOTHING] = {"in_mouseSmoothing", 0, 0, IN_RANGE_PERCENT_MAX},
    [IN_TUNE_WALK_SPEED] = {"in_walkSpeed", 50, IN_RANGE_WALK_SPEED_MIN, IN_RANGE_WALK_SPEED_MAX},
    [IN_TUNE_WHEEL_KEY] = {"in_wheelKey", IN_WHEEL_KEY_HOLD, 0, IN_WHEEL_KEY_MAX},
    [IN_TUNE_WHEEL_PICK] = {"in_wheelPick", IN_WHEEL_PICK_MOUSE, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_WHEEL_CURSOR_SPEED] = {"in_wheelCursorSpeed", 8, IN_RANGE_SENSITIVITY_MIN, IN_RANGE_SENSITIVITY_MAX},
    [IN_TUNE_WHEEL_SELECT] = {"in_wheelSelect", IN_WHEEL_SELECT_RELEASE, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_NUMBER_KEYS] = {"in_numberKeys", 1, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_TOUCH] = {"in_touch", 0, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_LOOK_SENSITIVITY] = {"in_lookSensitivity", 16, IN_RANGE_SENSITIVITY_MIN, IN_RANGE_SENSITIVITY_MAX},
    [IN_TUNE_LOOK_VERTICAL] = {"in_lookVertical", 100, IN_RANGE_RATIO_MIN, IN_RANGE_RATIO_MAX},
    [IN_TUNE_LOOK_INVERT_Y] = {"in_lookInvertY", 0, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_LOOK_INVERT_X] = {"in_lookInvertX", 0, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_LOOK_CURVE] = {"in_lookCurve", IN_PAD_CURVE_LINEAR, 0, IN_LOOK_CURVE_MAX},
    [IN_TUNE_MOVE_DEAD_ZONE] = {"in_moveDeadZone", IN_PAD_FACTORY_DEAD_ZONE, 0, IN_RANGE_DEAD_ZONE_MAX},
    [IN_TUNE_MOVE_SENSITIVITY] = {"in_moveSensitivity", 16, IN_RANGE_SENSITIVITY_MIN, IN_RANGE_SENSITIVITY_MAX},
    [IN_TUNE_MOVE_INVERT_X] = {"in_moveInvertX", 0, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_MOVE_INVERT_Y] = {"in_moveInvertY", 0, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_LOOK_DEAD_ZONE] = {"in_lookDeadZone", IN_PAD_FACTORY_DEAD_ZONE, 0, IN_RANGE_DEAD_ZONE_MAX},
    [IN_TUNE_OUTER_DEAD_ZONE] = {"in_outerDeadZone", 0, 0, IN_RANGE_OUTER_DEAD_ZONE_MAX},
    [IN_TUNE_DEAD_ZONE_SHAPE] = {"in_deadZoneShape", IN_PAD_SHAPE_RADIAL, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_TRIGGER_THRESHOLD] = {"in_triggerThreshold", IN_PAD_FACTORY_TRIGGER_THRESHOLD, IN_RANGE_TRIGGER_MIN, IN_RANGE_TRIGGER_MAX},
    [IN_TUNE_STICK_LAYOUT] = {"in_stickLayout", 0, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_VIBRATION] = {"in_vibration", 1, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_VIBRATION_STRENGTH] = {"in_vibrationStrength", 100, 0, IN_RANGE_PERCENT_MAX},
    [IN_TUNE_CONFIRM_BUTTON] = {"in_confirmButton", IN_CONFIRM_PAD, IN_CONFIRM_PAD, IN_CONFIRM_EAST},
};

static char seat_names[IN_PLAYERS][IN_TUNE_COUNT][SEAT_NAME_BYTES];
static const MoTechCvar *cvars[IN_PLAYERS][IN_TUNE_COUNT];
static bool reported[IN_PLAYERS][IN_TUNE_COUNT];

/**
 * Tells whether a row has one cvar per seat.
 * @param row An IN_Tune value.
 * @return True for a gamepad row, false for a global row or a row out of range.
 */
bool IN_TuneIsSeatRow(int row)
{
    return row >= IN_TUNE_LOOK_SENSITIVITY && row < IN_TUNE_COUNT;
}

/**
 * Gives the cell of a row for a seat. A global row lives in seat 0.
 * @param seat Zero based seat.
 * @param row An IN_Tune value.
 * @return The seat to index, or -1 for a seat or a row out of range.
 */
static int cell_seat(int seat, int row)
{
    if (row < 0 || row >= IN_TUNE_COUNT)
        return -1;
    if (!IN_TuneIsSeatRow(row))
        return 0;
    return seat >= 0 && seat < IN_PLAYERS ? seat : -1;
}

/**
 * Registers one cvar of the table.
 * @param registry The cvar registry.
 * @param held Receives the cvar.
 * @param row An IN_Tune value.
 * @param name The cvar name.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when the registry refuses it.
 */
static int register_row(MoTechCvarRegistry *registry, const MoTechCvar **held, int row, const char *name)
{
    char initial[16];
    *held = Com_Format(initial, sizeof initial, "%d", rows[row].initial)
                ? motech_cvar_register(registry, name, initial, MOTECH_CVAR_ARCHIVE)
                : nullptr;
    if (!*held) {
        IN_Log(MOTECH_LOG_ERROR, "the cvar %s is refused", name);
        return MOTECH_ERR_CONTRACT;
    }
    return MOTECH_OK;
}

/**
 * Registers every row, each seat included, and writes the seat names.
 * @param registry The cvar registry.
 * @param held Receives the cvar of every cell.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when the registry refuses a row.
 */
static int register_rows(MoTechCvarRegistry *registry, const MoTechCvar *held[IN_PLAYERS][IN_TUNE_COUNT])
{
    for (int row = 0; row < IN_TUNE_LOOK_SENSITIVITY; ++row)
        if (register_row(registry, &held[0][row], row, rows[row].name) != MOTECH_OK)
            return MOTECH_ERR_CONTRACT;
    for (int row = IN_TUNE_LOOK_SENSITIVITY; row < IN_TUNE_COUNT; ++row) {
        for (int seat = 0; seat < IN_PLAYERS; ++seat) {
            if (!Com_Format(seat_names[seat][row], SEAT_NAME_BYTES, "in_pad%d%c%s", seat + 1,
                            toupper((unsigned char)rows[row].name[3]), rows[row].name + 4))
                return MOTECH_ERR_CONTRACT;
            if (register_row(registry, &held[seat][row], row, seat_names[seat][row]) != MOTECH_OK)
                return MOTECH_ERR_CONTRACT;
        }
    }
    return MOTECH_OK;
}

/**
 * Names every tuning cvar on a registry and neither reads them nor migrates, so the run line can set one before
 * config.cfg is read and before IN_TuneRegister.
 * @param registry The cvar registry.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when the registry refuses a row.
 */
int IN_TuneDeclare(MoTechCvarRegistry *registry)
{
    const MoTechCvar *unused[IN_PLAYERS][IN_TUNE_COUNT] = {0};
    return register_rows(registry, unused);
}

/**
 * Registers every tuning cvar on the registry, the table of every seat included, and binds the rows IN_TuneGet reads. Runs
 * after config.cfg was read: when the migration marker is still 0, a global gamepad cvar the old config holds is copied
 * once into the table of every seat and the marker becomes 1.
 * @param registry The cvar registry of the engine.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when the registry refuses a row.
 */
int IN_TuneRegister(MoTechCvarRegistry *registry)
{
    if (register_rows(registry, cvars) != MOTECH_OK)
        return MOTECH_ERR_CONTRACT;
    const MoTechCvar *marker = motech_cvar_register(registry, MIGRATED_CVAR, "0", MOTECH_CVAR_ARCHIVE);
    if (!marker) {
        IN_Log(MOTECH_LOG_ERROR, "the cvar %s is refused", MIGRATED_CVAR);
        return MOTECH_ERR_CONTRACT;
    }
    if (marker->integer)
        return MOTECH_OK;
    for (int row = IN_TUNE_LOOK_SENSITIVITY; row < IN_TUNE_COUNT; ++row) {
        const MoTechCvar *old = motech_cvar_find(registry, rows[row].name);
        if (!old)
            continue;
        for (int seat = 0; seat < IN_PLAYERS; ++seat) {
            if (motech_cvar_set(registry, seat_names[seat][row], old->string) != MOTECH_OK) {
                IN_Log(MOTECH_LOG_ERROR, "the value %s of %s does not move to %s", old->string, rows[row].name, seat_names[seat][row]);
                return MOTECH_ERR_CONTRACT;
            }
        }
    }
    if (motech_cvar_set(registry, MIGRATED_CVAR, "1") != MOTECH_OK) {
        IN_Log(MOTECH_LOG_ERROR, "the cvar %s refuses its marker", MIGRATED_CVAR);
        return MOTECH_ERR_CONTRACT;
    }
    return MOTECH_OK;
}

/**
 * Reads one tuning row.
 * @param seat Zero based seat below IN_PLAYERS. A global row ignores it.
 * @param row An IN_Tune value.
 * @return The cvar value. A value outside the range of the row is reported once on the host log and clamped. A seat or
 * row out of range gives 0. In an automatic run the vibration switch is not the cvar: it is on for the named virtual pad
 * alone.
 */
int IN_TuneGet(int seat, int row)
{
    const int slot = cell_seat(seat, row);
    if (slot < 0 || !cvars[slot][row])
        return 0;
    if (row == IN_TUNE_VIBRATION && IN_RunnerActive())
        return IN_SdlRunnerVibrates(slot) ? 1 : 0;
    int value = cvars[slot][row]->integer;
    if (value < rows[row].minimum || value > rows[row].maximum) {
        if (!reported[slot][row]) {
            reported[slot][row] = true;
            IN_Log(MOTECH_LOG_ERROR, "%s is %d, outside %d to %d, and is clamped", IN_TuneName(seat, row), value, rows[row].minimum,
                   rows[row].maximum);
        }
        value = value < rows[row].minimum ? rows[row].minimum : rows[row].maximum;
    }
    return value;
}

/**
 * Gives the limits of one tuning row.
 * @param row An IN_Tune value.
 * @param minimum Receives the smallest value.
 * @param maximum Receives the largest value.
 * @return True for a valid row, false for a row out of range or a null output.
 */
bool IN_TuneRange(int row, int *minimum, int *maximum)
{
    if (row < 0 || row >= IN_TUNE_COUNT)
        return false;
    if (!minimum || !maximum)
        return false;
    *minimum = rows[row].minimum;
    *maximum = rows[row].maximum;
    return true;
}

/**
 * Gives the cvar name of one tuning row.
 * @param seat Zero based seat below IN_PLAYERS. A global row ignores it.
 * @param row An IN_Tune value.
 * @return The cvar name, or nullptr for a row or a seat out of range.
 */
const char *IN_TuneName(int seat, int row)
{
    const int slot = cell_seat(seat, row);
    if (slot < 0)
        return nullptr;
    return IN_TuneIsSeatRow(row) ? seat_names[slot][row] : rows[row].name;
}

/**
 * Collects the gamepad rows of one seat.
 * @param seat Zero based seat below IN_PLAYERS.
 * @return The gamepad tuning from the cvars of the seat.
 */
IN_PadTuning IN_TunePad(int seat)
{
    return (IN_PadTuning){
        .look_sensitivity = IN_TuneGet(seat, IN_TUNE_LOOK_SENSITIVITY),
        .look_vertical_ratio = IN_TuneGet(seat, IN_TUNE_LOOK_VERTICAL),
        .invert_y = IN_TuneGet(seat, IN_TUNE_LOOK_INVERT_Y),
        .look_invert_x = IN_TuneGet(seat, IN_TUNE_LOOK_INVERT_X),
        .look_curve = IN_TuneGet(seat, IN_TUNE_LOOK_CURVE),
        .move_dead_zone = IN_TuneGet(seat, IN_TUNE_MOVE_DEAD_ZONE),
        .move_sensitivity = IN_TuneGet(seat, IN_TUNE_MOVE_SENSITIVITY),
        .move_invert_x = IN_TuneGet(seat, IN_TUNE_MOVE_INVERT_X),
        .move_invert_y = IN_TuneGet(seat, IN_TUNE_MOVE_INVERT_Y),
        .look_dead_zone = IN_TuneGet(seat, IN_TUNE_LOOK_DEAD_ZONE),
        .outer_dead_zone = IN_TuneGet(seat, IN_TUNE_OUTER_DEAD_ZONE),
        .dead_zone_shape = IN_TuneGet(seat, IN_TUNE_DEAD_ZONE_SHAPE),
        .trigger_threshold = IN_TuneGet(seat, IN_TUNE_TRIGGER_THRESHOLD),
        .stick_layout = IN_TuneGet(seat, IN_TUNE_STICK_LAYOUT),
        .vibration = IN_TuneGet(seat, IN_TUNE_VIBRATION),
        .vibration_strength = IN_TuneGet(seat, IN_TUNE_VIBRATION_STRENGTH),
    };
}

/**
 * Collects the keyboard rows.
 * @return The keyboard tuning from the cvars.
 */
IN_KeyboardTuning IN_TuneKeyboard(void)
{
    return (IN_KeyboardTuning){
        .walk_speed = IN_TuneGet(0, IN_TUNE_WALK_SPEED),
        .wheel_key = IN_TuneGet(0, IN_TUNE_WHEEL_KEY),
        .wheel_pick = IN_TuneGet(0, IN_TUNE_WHEEL_PICK),
        .wheel_cursor_speed = IN_TuneGet(0, IN_TUNE_WHEEL_CURSOR_SPEED),
        .wheel_select = IN_TuneGet(0, IN_TUNE_WHEEL_SELECT),
        .number_keys = IN_TuneGet(0, IN_TUNE_NUMBER_KEYS),
    };
}

/**
 * Collects the mouse rows.
 * @return The mouse tuning from the cvars.
 */
IN_MouseTune IN_TuneMouse(void)
{
    return (IN_MouseTune){
        .vertical_ratio = IN_TuneGet(0, IN_TUNE_MOUSE_VERTICAL),
        .acceleration = IN_TuneGet(0, IN_TUNE_MOUSE_ACCEL),
        .accel_strength = IN_TuneGet(0, IN_TUNE_MOUSE_ACCEL_STRENGTH),
        .smoothing = IN_TuneGet(0, IN_TUNE_MOUSE_SMOOTHING),
    };
}
