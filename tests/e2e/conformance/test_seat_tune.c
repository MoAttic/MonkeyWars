/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Headless conformance of the MonkeyWars seat tuning tables against the MoTech seat ranges. The real cvar registry
 * holds one table per seat, every row range must match the MoTech limit it feeds, a distinct value set on one seat must never
 * show on another, and each seat table must pass the MoTech validation.
 */
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "e2e_check.h"
#include "input/in_tune.h"
#include "motech/cvar.h"
#include "motech/seat.h"
#include "qcommon/com_format.h"

/**
 * Turns the gamepad rows of a seat into the MoTech tuning.
 * @param seat Zero based seat.
 * @return The tuning.
 */
static MoTechSeatTuning to_seat_tuning(int seat)
{
    const IN_PadTuning p = IN_TunePad(seat);
    return (MoTechSeatTuning){.move_dead_zone = p.move_dead_zone,
                              .look_dead_zone = p.look_dead_zone,
                              .outer_dead_zone = p.outer_dead_zone,
                              .shape = p.dead_zone_shape,
                              .curve = p.look_curve,
                              .trigger_threshold = p.trigger_threshold,
                              .move_sensitivity = p.move_sensitivity,
                              .look_sensitivity = p.look_sensitivity,
                              .look_vertical_ratio = p.look_vertical_ratio,
                              .stick_invert_x = p.look_invert_x,
                              .stick_invert_y = p.invert_y,
                              .move_invert_x = p.move_invert_x,
                              .move_invert_y = p.move_invert_y,
                              .stick_layout = p.stick_layout,
                              .vibration = p.vibration,
                              .vibration_strength = p.vibration_strength};
}

/**
 * Compares two tunings field by field.
 * @param a First tuning.
 * @param b Second tuning.
 * @return True when every row is equal.
 */
static bool same_tuning(const MoTechSeatTuning *a, const MoTechSeatTuning *b)
{
    return a->move_dead_zone == b->move_dead_zone && a->look_dead_zone == b->look_dead_zone &&
           a->outer_dead_zone == b->outer_dead_zone && a->shape == b->shape && a->curve == b->curve &&
           a->trigger_threshold == b->trigger_threshold && a->move_sensitivity == b->move_sensitivity &&
           a->look_sensitivity == b->look_sensitivity && a->look_vertical_ratio == b->look_vertical_ratio &&
           a->stick_invert_x == b->stick_invert_x && a->stick_invert_y == b->stick_invert_y &&
           a->move_invert_x == b->move_invert_x && a->move_invert_y == b->move_invert_y &&
           a->stick_layout == b->stick_layout && a->vibration == b->vibration &&
           a->vibration_strength == b->vibration_strength;
}

/**
 * Checks that one row range equals the MoTech limits.
 * @param row Tuning row.
 * @param minimum The MoTech smallest value.
 * @param maximum The MoTech largest value.
 */
static void check_range(int row, int minimum, int maximum)
{
    int lo = -1;
    int hi = -1;
    E2E_CHECK(IN_TuneRange(row, &lo, &hi) && lo == minimum && hi == maximum, "row %d range %d to %d, wanted %d to %d", row, lo, hi,
              minimum, maximum);
}

/**
 * Checks every seat row range against the MoTech seat limits.
 */
static void check_ranges(void)
{
    check_range(IN_TUNE_MOVE_DEAD_ZONE, 0, MOTECH_SEAT_MAX_DEAD_ZONE);
    check_range(IN_TUNE_LOOK_DEAD_ZONE, 0, MOTECH_SEAT_MAX_DEAD_ZONE);
    check_range(IN_TUNE_OUTER_DEAD_ZONE, 0, MOTECH_SEAT_MAX_OUTER_DEAD_ZONE);
    check_range(IN_TUNE_TRIGGER_THRESHOLD, MOTECH_SEAT_MIN_TRIGGER, MOTECH_SEAT_MAX_TRIGGER);
    check_range(IN_TUNE_MOVE_SENSITIVITY, MOTECH_SEAT_MIN_SENSITIVITY, MOTECH_SEAT_MAX_SENSITIVITY);
    check_range(IN_TUNE_LOOK_SENSITIVITY, MOTECH_SEAT_MIN_SENSITIVITY, MOTECH_SEAT_MAX_SENSITIVITY);
    check_range(IN_TUNE_LOOK_VERTICAL, MOTECH_SEAT_MIN_VERTICAL_RATIO, MOTECH_SEAT_MAX_VERTICAL_RATIO);
    check_range(IN_TUNE_VIBRATION_STRENGTH, 0, MOTECH_SEAT_MAX_VIBRATION);
    check_range(IN_TUNE_DEAD_ZONE_SHAPE, MOTECH_SEAT_SHAPE_RADIAL, MOTECH_SEAT_SHAPE_AXIAL);
    check_range(IN_TUNE_LOOK_CURVE, MOTECH_SEAT_CURVE_LINEAR, MOTECH_SEAT_CURVE_DYNAMIC);
    check_range(IN_TUNE_STICK_LAYOUT, MOTECH_SEAT_STICKS_DEFAULT, MOTECH_SEAT_STICKS_SOUTHPAW);
    check_range(IN_TUNE_VIBRATION, 0, 1);
    check_range(IN_TUNE_LOOK_INVERT_X, 0, 1);
    check_range(IN_TUNE_LOOK_INVERT_Y, 0, 1);
    check_range(IN_TUNE_MOVE_INVERT_X, 0, 1);
    check_range(IN_TUNE_MOVE_INVERT_Y, 0, 1);
    int lo;
    int hi;
    E2E_CHECK(!IN_TuneRange(-1, &lo, &hi) && !IN_TuneRange(IN_TUNE_COUNT, &lo, &hi), "a row out of range has no limits");
    E2E_CHECK(!IN_TuneRange(INT_MIN, &lo, &hi) && !IN_TuneRange(INT_MAX, &lo, &hi) && !IN_TuneRange(0, nullptr, &hi) &&
                  !IN_TuneRange(0, &lo, nullptr),
              "a row far out of range or a missing out has no limits");
    E2E_CHECK(!IN_TuneName(INT_MIN, IN_TUNE_LOOK_SENSITIVITY) && !IN_TuneName(INT_MAX, IN_TUNE_LOOK_SENSITIVITY) &&
                  !IN_TuneName(0, INT_MIN) && !IN_TuneName(0, INT_MAX),
              "a seat or a row far out of range has no name");
    E2E_CHECK(IN_TuneGet(INT_MIN, IN_TUNE_LOOK_SENSITIVITY) == 0 && IN_TuneGet(0, INT_MIN) == 0 &&
                  IN_TuneGet(0, INT_MAX) == 0,
              "a seat or a row far out of range reads 0");
}

/**
 * Checks the cvar names: one table per seat for a gamepad row, one shared cvar for a global row.
 */
static void check_names(void)
{
    E2E_CHECK(!strcmp(IN_TuneName(0, IN_TUNE_LOOK_SENSITIVITY), "in_pad1LookSensitivity") &&
                  !strcmp(IN_TuneName(3, IN_TUNE_TRIGGER_THRESHOLD), "in_pad4TriggerThreshold"),
              "the seat cvar names");
    for (int row = 0; row < IN_TUNE_COUNT; ++row) {
        const bool seat_row = IN_TuneIsSeatRow(row);
        for (int seat = 0; seat < IN_PLAYERS; ++seat) {
            const char *name = IN_TuneName(seat, row);
            E2E_CHECK(name && !strncmp(name, "in_", 3), "row %d seat %d has no name", row, seat);
            E2E_CHECK(seat_row == (!strncmp(name, "in_pad", 6) && name[6] == (char)('1' + seat)),
                      "row %d seat %d is named %s", row, seat, name);
            for (int other = 0; other < seat; ++other)
                E2E_CHECK(seat_row == (strcmp(name, IN_TuneName(other, row)) != 0), "row %d seats %d and %d share a name", row,
                          other, seat);
        }
        E2E_CHECK(!IN_TuneName(IN_PLAYERS, row) == seat_row && !IN_TuneName(-1, row) == seat_row,
                  "a seat out of range has a name only for a global row");
    }
}

/**
 * Computes the value one seat gets for one row: it differs from the value of every other seat where the range allows.
 * @param seat Zero based seat.
 * @param row Tuning row.
 * @return A value in the range of the row.
 */
static int seat_value(int seat, int row)
{
    int lo;
    int hi;
    E2E_CHECK(IN_TuneRange(row, &lo, &hi), "range of row %d", row);
    return lo + (seat * 5 + row * 3 + seat * seat) % (hi - lo + 1);
}

/**
 * Runs the check.
 * @return Zero when every check held.
 */
int main(void)
{
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    E2E_CHECK(registry && IN_TuneRegister(registry) == MOTECH_OK, "the tuning cvars register");
    check_ranges();
    check_names();
    const MoTechSeatTuning defaults = motech_seat_defaults();
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        const MoTechSeatTuning t = to_seat_tuning(seat);
        E2E_CHECK(same_tuning(&t, &defaults), "seat %d does not start at the MoTech factory tuning", seat);
    }
    for (int seat = 0; seat < IN_PLAYERS; ++seat)
        for (int row = IN_TUNE_LOOK_SENSITIVITY; row < IN_TUNE_COUNT; ++row) {
            char value[16];
            Com_Text(value, sizeof value, "%d", seat_value(seat, row));
            E2E_CHECK(motech_cvar_set(registry, IN_TuneName(seat, row), value) == MOTECH_OK, "set %s",
                      IN_TuneName(seat, row));
        }
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        for (int row = IN_TUNE_LOOK_SENSITIVITY; row < IN_TUNE_COUNT; ++row)
            E2E_CHECK(IN_TuneGet(seat, row) == seat_value(seat, row), "seat %d row %s reads %d, wanted %d", seat,
                      IN_TuneName(seat, row), IN_TuneGet(seat, row), seat_value(seat, row));
        const MoTechSeatTuning t = to_seat_tuning(seat);
        E2E_CHECK(motech_seat_validate(&t) == MOTECH_OK, "the table of seat %d passes the MoTech validation", seat);
    }
    /* One seat changed after the rest were set: the others keep their values. */
    E2E_CHECK(motech_cvar_set(registry, IN_TuneName(2, IN_TUNE_LOOK_SENSITIVITY), "1") == MOTECH_OK &&
                  motech_cvar_set(registry, IN_TuneName(2, IN_TUNE_VIBRATION_STRENGTH), "0") == MOTECH_OK,
              "set seat 2");
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        const bool changed = seat == 2;
        E2E_CHECK(IN_TuneGet(seat, IN_TUNE_LOOK_SENSITIVITY) == (changed ? 1 : seat_value(seat, IN_TUNE_LOOK_SENSITIVITY)) &&
                      IN_TuneGet(seat, IN_TUNE_VIBRATION_STRENGTH) ==
                          (changed ? 0 : seat_value(seat, IN_TUNE_VIBRATION_STRENGTH)),
                  "seat %d table was touched by a change on seat 2", seat);
    }
    E2E_CHECK(IN_TuneGet(IN_PLAYERS, IN_TUNE_LOOK_SENSITIVITY) == 0 && IN_TuneGet(0, IN_TUNE_COUNT) == 0,
              "a seat or a row out of range reads 0");
    motech_cvar_registry_destroy(registry);
    return 0;
}
