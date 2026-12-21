/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The archived input tuning cvars: mouse, keyboard and gamepad rows of the control options.
 */
#include "in_tune.h"

#include <stdio.h>

#include "in_log.h"
#include "in_ranges.h"

static const struct {
    const char *name;
    int initial, minimum, maximum;
} rows[IN_TUNE_COUNT] = {
    [IN_TUNE_MOUSE_SENSITIVITY] = {"in_mouseSensitivity", IN_MOUSE_SENSITIVITY_DEFAULT, IN_RANGE_MOUSE_SENSITIVITY_MIN, IN_RANGE_MOUSE_SENSITIVITY_MAX},
    [IN_TUNE_MOUSE_VERTICAL] = {"in_mouseVertical", 100, IN_RANGE_RATIO_MIN, IN_RANGE_RATIO_MAX},
    [IN_TUNE_MOUSE_INVERT] = {"in_mouseInvert", 0, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_MOUSE_ACCEL] = {"in_mouseAccel", 0, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_MOUSE_ACCEL_STRENGTH] = {"in_mouseAccelStrength", 30, 0, IN_RANGE_PERCENT_MAX},
    [IN_TUNE_MOUSE_SMOOTHING] = {"in_mouseSmoothing", 0, 0, IN_RANGE_PERCENT_MAX},
    [IN_TUNE_WALK_MODE] = {"in_walkMode", IN_WALK_HOLD, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_WALK_SPEED] = {"in_walkSpeed", 50, IN_RANGE_WALK_SPEED_MIN, IN_RANGE_WALK_SPEED_MAX},
    [IN_TUNE_WHEEL_KEY] = {"in_wheelKey", IN_WHEEL_KEY_HOLD, 0, IN_WHEEL_KEY_MAX},
    [IN_TUNE_WHEEL_PICK] = {"in_wheelPick", IN_WHEEL_PICK_MOUSE, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_WHEEL_CURSOR_SPEED] = {"in_wheelCursorSpeed", 8, IN_RANGE_SENSITIVITY_MIN, IN_RANGE_SENSITIVITY_MAX},
    [IN_TUNE_WHEEL_SELECT] = {"in_wheelSelect", IN_WHEEL_SELECT_RELEASE, 0, IN_RANGE_SWITCH_MAX},
    [IN_TUNE_NUMBER_KEYS] = {"in_numberKeys", 1, 0, IN_RANGE_SWITCH_MAX},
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
};

static const MoTechCvar *cvars[IN_TUNE_COUNT];
static bool reported[IN_TUNE_COUNT];

/**
 * Registers every tuning cvar on the registry.
 * @param registry The cvar registry of the engine.
 * @return MOTECH_OK, or MOTECH_ERR_CONTRACT when the registry refuses a row.
 */
int IN_TuneRegister(MoTechCvarRegistry *registry)
{
    for (int row = 0; row < IN_TUNE_COUNT; ++row) {
        char initial[16];
        snprintf(initial, sizeof initial, "%d", rows[row].initial);
        cvars[row] = motech_cvar_register(registry, rows[row].name, initial, MOTECH_CVAR_ARCHIVE);
        if (!cvars[row]) {
            IN_Log(MOTECH_LOG_ERROR, "the cvar %s is refused", rows[row].name);
            return MOTECH_ERR_CONTRACT;
        }
    }
    return MOTECH_OK;
}

/**
 * Reads one tuning row.
 * @param row An IN_Tune value.
 * @return The cvar value. A value outside the range of the row is reported once on the host log and clamped.
 */
int IN_TuneGet(int row)
{
    if (row < 0 || row >= IN_TUNE_COUNT || !cvars[row])
        return 0;
    int value = cvars[row]->integer;
    if (value < rows[row].minimum || value > rows[row].maximum) {
        if (!reported[row]) {
            reported[row] = true;
            IN_Log(MOTECH_LOG_ERROR, "%s is %d, outside %d to %d, and is clamped", rows[row].name, value, rows[row].minimum,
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
 * @return True for a valid row, false for a row out of range.
 */
bool IN_TuneRange(int row, int *minimum, int *maximum)
{
    if (row < 0 || row >= IN_TUNE_COUNT)
        return false;
    *minimum = rows[row].minimum;
    *maximum = rows[row].maximum;
    return true;
}

/**
 * Gives the cvar name of one tuning row.
 * @param row An IN_Tune value.
 * @return The cvar name, or nullptr for a row out of range.
 */
const char *IN_TuneName(int row)
{
    return row >= 0 && row < IN_TUNE_COUNT ? rows[row].name : nullptr;
}

/**
 * Collects the gamepad rows.
 * @return The gamepad tuning from the cvars.
 */
IN_PadTuning IN_TunePad(void)
{
    return (IN_PadTuning){
        .look_sensitivity = IN_TuneGet(IN_TUNE_LOOK_SENSITIVITY),
        .look_vertical_ratio = IN_TuneGet(IN_TUNE_LOOK_VERTICAL),
        .invert_y = IN_TuneGet(IN_TUNE_LOOK_INVERT_Y),
        .look_invert_x = IN_TuneGet(IN_TUNE_LOOK_INVERT_X),
        .look_curve = IN_TuneGet(IN_TUNE_LOOK_CURVE),
        .move_dead_zone = IN_TuneGet(IN_TUNE_MOVE_DEAD_ZONE),
        .move_sensitivity = IN_TuneGet(IN_TUNE_MOVE_SENSITIVITY),
        .move_invert_x = IN_TuneGet(IN_TUNE_MOVE_INVERT_X),
        .move_invert_y = IN_TuneGet(IN_TUNE_MOVE_INVERT_Y),
        .look_dead_zone = IN_TuneGet(IN_TUNE_LOOK_DEAD_ZONE),
        .outer_dead_zone = IN_TuneGet(IN_TUNE_OUTER_DEAD_ZONE),
        .dead_zone_shape = IN_TuneGet(IN_TUNE_DEAD_ZONE_SHAPE),
        .trigger_threshold = IN_TuneGet(IN_TUNE_TRIGGER_THRESHOLD),
        .stick_layout = IN_TuneGet(IN_TUNE_STICK_LAYOUT),
        .vibration = IN_TuneGet(IN_TUNE_VIBRATION),
        .vibration_strength = IN_TuneGet(IN_TUNE_VIBRATION_STRENGTH),
    };
}

/**
 * Collects the keyboard rows.
 * @return The keyboard tuning from the cvars.
 */
IN_KeyboardTuning IN_TuneKeyboard(void)
{
    return (IN_KeyboardTuning){
        .walk_mode = IN_TuneGet(IN_TUNE_WALK_MODE),
        .walk_speed = IN_TuneGet(IN_TUNE_WALK_SPEED),
        .wheel_key = IN_TuneGet(IN_TUNE_WHEEL_KEY),
        .wheel_pick = IN_TuneGet(IN_TUNE_WHEEL_PICK),
        .wheel_cursor_speed = IN_TuneGet(IN_TUNE_WHEEL_CURSOR_SPEED),
        .wheel_select = IN_TuneGet(IN_TUNE_WHEEL_SELECT),
        .number_keys = IN_TuneGet(IN_TUNE_NUMBER_KEYS),
    };
}

/**
 * Collects the mouse rows.
 * @return The mouse tuning from the cvars.
 */
IN_MouseTune IN_TuneMouse(void)
{
    return (IN_MouseTune){
        .vertical_ratio = IN_TuneGet(IN_TUNE_MOUSE_VERTICAL),
        .acceleration = IN_TuneGet(IN_TUNE_MOUSE_ACCEL),
        .accel_strength = IN_TuneGet(IN_TUNE_MOUSE_ACCEL_STRENGTH),
        .smoothing = IN_TuneGet(IN_TUNE_MOUSE_SMOOTHING),
    };
}
