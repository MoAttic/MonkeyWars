/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The tuning cvars: the mouse starts raw and linear, in_touch is 0, each seat owns a gamepad table that the old global
 * values fill once, and the mouse invert never shares a cvar with a stick invert. */
#include <SDL3/SDL_hints.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_sdl.h"
#include "in_test_support.h"
#include "in_tune.h"
#include "qcommon/com_format.h"

/**
 * Reads the integer of a cvar by name.
 * @param registry The registry that holds it.
 * @param name Cvar name.
 * @return The integer value, or -999 when the cvar does not exist.
 */
static int value_of(MoTechCvarRegistry *registry, const char *name)
{
    const MoTechCvar *cvar = motech_cvar_find(registry, name);
    return cvar ? cvar->integer : -999;
}

/**
 * Checks the table of a fresh registry: a raw and linear mouse, touch off, four seat tables at their factory values.
 */
static void fresh_table(void)
{
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    TEST_CHECK(registry && IN_TuneRegister(registry) == MOTECH_OK);
    TEST_CHECK(value_of(registry, "in_mouseRaw") == 1 && value_of(registry, "in_mouseAccel") == 0 &&
               value_of(registry, "in_mouseAccelStrength") == 20 && value_of(registry, "in_mouseSmoothing") == 0);
    TEST_CHECK(motech_cvar_find(registry, "in_mouseRaw")->flags & MOTECH_CVAR_ARCHIVE);
    const IN_MouseTune mouse = IN_TuneMouse();
    TEST_CHECK(!mouse.acceleration && mouse.accel_strength == 20 && !mouse.smoothing && mouse.vertical_ratio == 100);
    TEST_CHECK(value_of(registry, "in_touch") == 0 && IN_TuneGet(0, IN_TUNE_TOUCH) == 0);
    TEST_CHECK(motech_cvar_find(registry, "in_touch")->flags & MOTECH_CVAR_ARCHIVE);
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        char name[48];
        Com_Text(name, sizeof name, "in_pad%dLookSensitivity", seat + 1);
        TEST_CHECK(!strcmp(IN_TuneName(seat, IN_TUNE_LOOK_SENSITIVITY), name));
        TEST_CHECK(value_of(registry, name) == 16 && IN_TunePad(seat).look_sensitivity == 16);
        TEST_CHECK(IN_TuneIsSeatRow(IN_TUNE_VIBRATION_STRENGTH) && IN_TunePad(seat).vibration_strength == 100);
    }
    TEST_CHECK(!IN_TuneName(IN_PLAYERS, IN_TUNE_LOOK_SENSITIVITY) && !IN_TuneName(-1, IN_TUNE_LOOK_SENSITIVITY));
    TEST_CHECK(!IN_TuneName(0, IN_TUNE_COUNT) && IN_TuneGet(IN_PLAYERS, IN_TUNE_LOOK_SENSITIVITY) == 0);
    TEST_CHECK(!IN_TuneIsSeatRow(IN_TUNE_MOUSE_INVERT) && !IN_TuneIsSeatRow(IN_TUNE_TOUCH));
    /* A seat edit stays on its seat. */
    TEST_CHECK(motech_cvar_set(registry, "in_pad3LookSensitivity", "30") == MOTECH_OK);
    TEST_CHECK(IN_TunePad(2).look_sensitivity == 30 && IN_TunePad(0).look_sensitivity == 16 &&
               IN_TunePad(3).look_sensitivity == 16);
    motech_cvar_registry_destroy(registry);
}

/**
 * Checks that the mouse invert is its own cvar and no stick invert row moves it or follows it.
 */
static void invert_is_separate(void)
{
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    TEST_CHECK(registry && IN_TuneRegister(registry) == MOTECH_OK);
    const int stick_rows[] = {IN_TUNE_LOOK_INVERT_Y, IN_TUNE_LOOK_INVERT_X, IN_TUNE_MOVE_INVERT_X, IN_TUNE_MOVE_INVERT_Y};
    for (size_t i = 0; i < sizeof stick_rows / sizeof *stick_rows; ++i)
        for (int seat = 0; seat < IN_PLAYERS; ++seat)
            TEST_CHECK(strcmp(IN_TuneName(0, IN_TUNE_MOUSE_INVERT), IN_TuneName(seat, stick_rows[i])) != 0);
    TEST_CHECK(motech_cvar_set(registry, "in_mouseInvert", "1") == MOTECH_OK);
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        const IN_PadTuning pad = IN_TunePad(seat);
        TEST_CHECK(!pad.invert_y && !pad.look_invert_x && !pad.move_invert_x && !pad.move_invert_y);
    }
    TEST_CHECK(motech_cvar_set(registry, "in_mouseInvert", "0") == MOTECH_OK);
    TEST_CHECK(motech_cvar_set(registry, "in_pad1LookInvertY", "1") == MOTECH_OK);
    TEST_CHECK(IN_TuneGet(0, IN_TUNE_MOUSE_INVERT) == 0 && IN_TunePad(0).invert_y == 1 && IN_TunePad(1).invert_y == 0);
    motech_cvar_registry_destroy(registry);
}

/**
 * Checks that the raw input row reaches the relative mouse of SDL: on asks for the counts of the device, off for the curve of
 * the system.
 */
static void raw_row_reaches_sdl(void)
{
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    TEST_CHECK(registry && IN_TuneRegister(registry) == MOTECH_OK);
    TEST_CHECK(IN_SdlMouseRaw() && !SDL_GetHintBoolean(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, true));
    TEST_CHECK(motech_cvar_set(registry, "in_mouseRaw", "0") == MOTECH_OK);
    TEST_CHECK(IN_SdlMouseRaw() && SDL_GetHintBoolean(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, false));
    TEST_CHECK(motech_cvar_set(registry, "in_mouseRaw", "1") == MOTECH_OK);
    TEST_CHECK(IN_SdlMouseRaw() && !SDL_GetHintBoolean(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, true));
    motech_cvar_registry_destroy(registry);
}

/**
 * Checks the one time copy of the old global gamepad values into the four seat tables.
 */
static void migration_runs_once(void)
{
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    TEST_CHECK(registry);
    TEST_CHECK(motech_cvar_register(registry, "in_lookSensitivity", "24", MOTECH_CVAR_ARCHIVE));
    TEST_CHECK(motech_cvar_register(registry, "in_vibration", "0", MOTECH_CVAR_ARCHIVE));
    TEST_CHECK(motech_cvar_register(registry, "in_lookInvertY", "1", MOTECH_CVAR_ARCHIVE));
    TEST_CHECK(motech_cvar_register(registry, "in_mouseInvert", "1", MOTECH_CVAR_ARCHIVE));
    TEST_CHECK(IN_TuneRegister(registry) == MOTECH_OK);
    TEST_CHECK(value_of(registry, "in_seatTuneMigrated") == 1);
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        const IN_PadTuning pad = IN_TunePad(seat);
        TEST_CHECK(pad.look_sensitivity == 24 && pad.vibration == 0 && pad.invert_y == 1);
        TEST_CHECK(pad.move_sensitivity == 16 && pad.vibration_strength == 100);
    }
    TEST_CHECK(IN_TuneGet(0, IN_TUNE_MOUSE_INVERT) == 1);
    /* A later change of the old global, or a second load, never overwrites a seat again. */
    TEST_CHECK(motech_cvar_set(registry, "in_pad2LookSensitivity", "9") == MOTECH_OK);
    TEST_CHECK(motech_cvar_set(registry, "in_lookSensitivity", "5") == MOTECH_OK);
    TEST_CHECK(IN_TuneRegister(registry) == MOTECH_OK);
    TEST_CHECK(IN_TunePad(1).look_sensitivity == 9 && IN_TunePad(0).look_sensitivity == 24);
    motech_cvar_registry_destroy(registry);
}

/**
 * Checks that a declared table takes a set before IN_TuneRegister, which keeps the value and binds it, and that the old
 * global names stay unknown.
 */
static void declared_rows_take_a_set_before_register(void)
{
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    TEST_CHECK(registry && IN_TuneDeclare(registry) == MOTECH_OK);
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        char name[48];
        Com_Text(name, sizeof name, "in_pad%dVibration", seat + 1);
        TEST_CHECK(motech_cvar_find(registry, name) && motech_cvar_set(registry, name, "0") == MOTECH_OK);
    }
    TEST_CHECK(motech_cvar_find(registry, "in_mouseRaw") != nullptr);
    TEST_CHECK(!motech_cvar_find(registry, "in_vibration") && !motech_cvar_find(registry, "in_seatTuneMigrated"));
    TEST_CHECK(IN_TuneRegister(registry) == MOTECH_OK);
    for (int seat = 0; seat < IN_PLAYERS; ++seat)
        TEST_CHECK(IN_TunePad(seat).vibration == 0 && IN_TunePad(seat).vibration_strength == 100);
    motech_cvar_registry_destroy(registry);
}

/**
 * Checks that a value outside its row is clamped and that rows, seats and outputs that do not exist are refused.
 */
static void bad_values_are_bounded(void)
{
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    TEST_CHECK(registry && IN_TuneRegister(registry) == MOTECH_OK);
    int minimum = 0;
    int maximum = 0;
    for (int row = 0; row < IN_TUNE_COUNT; ++row) {
        TEST_CHECK(IN_TuneRange(row, &minimum, &maximum) && minimum <= maximum);
        TEST_CHECK(motech_cvar_set(registry, IN_TuneName(0, row), "2000000000") == MOTECH_OK);
        TEST_CHECK(IN_TuneGet(0, row) == maximum);
        TEST_CHECK(motech_cvar_set(registry, IN_TuneName(0, row), "-2000000000") == MOTECH_OK);
        TEST_CHECK(IN_TuneGet(0, row) == minimum);
    }
    TEST_CHECK(!IN_TuneRange(-1, &minimum, &maximum) && !IN_TuneRange(IN_TUNE_COUNT, &minimum, &maximum));
    TEST_CHECK(!IN_TuneRange(0, nullptr, &maximum) && !IN_TuneRange(0, &minimum, nullptr));
    TEST_CHECK(IN_TuneGet(0, -1) == 0 && IN_TuneGet(-1, IN_TUNE_LOOK_CURVE) == 0);
    motech_cvar_registry_destroy(registry);
}

/**
 * Runs the tuning tests.
 * @return Zero when every check held.
 */
int main(void)
{
    fresh_table();
    invert_is_separate();
    raw_row_reaches_sdl();
    migration_runs_once();
    declared_rows_take_a_set_before_register();
    bad_values_are_bounded();
    puts("in_tune ok");
    return 0;
}
