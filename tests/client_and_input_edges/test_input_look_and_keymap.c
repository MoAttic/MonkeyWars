/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The edges of the look store, the tuning cvars, the keymap, the page labels and the bind grammar: values that are zero,
 * negative, not finite or subnormal, indices out of range, missing pointers, and mouse counts at 984 Hz and 37 Hz. */
#include <SDL3/SDL_scancode.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "in_actions.h"
#include "in_control_labels.h"
#include "in_keymap.h"
#include "in_look_host.h"
#include "in_ranges.h"
#include "in_tune.h"
#include "motech/console.h"
#include "motech/engine.h"
#include "qcommon/com_seat.h"
#include "test_check.h"

MoTechEngine *Sys_Engine(void);

/** No engine runs, so nothing takes the keyboard. */
MoTechEngine *Sys_Engine(void) {
    return nullptr;
}

/* The host table of the engine, which this test does not build: the plugin log falls back to stderr. */
const MoTechHost *Sys_Host(void);
const MoTechHost *Sys_Host(void)
{
    return NULL;
}

static bool near(double a, double b)
{
    return fabs(a - b) < 1e-9;
}

static double radians_of(double counts)
{
    return counts * IN_LOOK_MOUSE_DEGREES_PER_UNIT * IN_LOOK_RAD_PER_DEGREE;
}

/** Zero, subnormal and huge counts turn by the linear angle, and a count that is not finite turns nothing. */
static void angles_of_odd_counts(void)
{
    const NativeMouseLook still = IN_LookMouseAngles((NativeMouseLook){0.0, -0.0});
    Test_Check(still.x == 0.0 && still.y == 0.0, "no count, no turn");
    const NativeMouseLook tiny = IN_LookMouseAngles((NativeMouseLook){DBL_TRUE_MIN, -DBL_TRUE_MIN});
    Test_Check(isfinite(tiny.x) && isfinite(tiny.y) && fabs(tiny.x) < DBL_MIN && fabs(tiny.y) < DBL_MIN,
               "a subnormal count stays tiny");
    const NativeMouseLook huge = IN_LookMouseAngles((NativeMouseLook){DBL_MAX, -DBL_MAX});
    Test_Check(isfinite(huge.x) && huge.x > 0.0 && isfinite(huge.y) && huge.y > 0.0, "the largest count stays finite");
    const NativeMouseLook back = IN_LookMouseAngles((NativeMouseLook){-984.0, -37.0});
    Test_Check(near(back.x, radians_of(-984.0)) && near(back.y, radians_of(37.0)), "left and up");
    static const NativeMouseLook refused[] = {{INFINITY, 0.0}, {0.0, -INFINITY}, {NAN, NAN}, {1.0, NAN}};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i) {
        const NativeMouseLook turn = IN_LookMouseAngles(refused[i]);
        Test_Check(turn.x == 0.0 && turn.y == 0.0, "not finite turns nothing");
    }
}

/** A player or scheme that does not exist is refused and reads as empty. */
static void look_players_out_of_range(void)
{
    static const int players[] = {INT_MIN, -1, IN_PLAYERS, INT_MAX};
    for (size_t i = 0; i < sizeof players / sizeof players[0]; ++i) {
        const int player = players[i];
        IN_ModernInputSample(player, (IN_Stick){1.0f, 1.0f}, (IN_Stick){1.0f, 1.0f}, (NativeMouseLook){5.0, 5.0});
        IN_LookStage(player, (NativeMouseLook){1.0, 1.0}, (NativeMouseLook){1.0, 1.0});
        IN_LookClear(player);
        const IN_ModernInput input = IN_ModernInputRead(player);
        const NativeMouseLook step = IN_LookTakeStep(player);
        const NativeMouseLook late = IN_LookLateOffset(player);
        Test_Check(!input.has_sample && input.mouse.x == 0.0 && input.move.x == 0.0f, "no input");
        Test_Check(IN_LookStagedStick(player).x == 0.0, "no stick turn");
        Test_Check(step.x == 0.0 && step.y == 0.0 && late.x == 0.0 && late.y == 0.0, "no angles");
        Test_Check(!IN_LookScheme(player, 2) && IN_LookCurrentScheme(player) == 0, "no scheme");
    }
    static const int seats[] = {INT_MIN, -1, COM_SEAT_MAX, INT_MAX};
    for (size_t i = 0; i < sizeof seats / sizeof seats[0]; ++i) {
        IN_LookViewStepSet(seats[i], (NativeMouseLook){1.0, 1.0});
        Test_Check(IN_LookViewStep(seats[i]).x == 0.0, "no view step for a seat that is none");
    }
    static const int schemes[] = {INT_MIN, -1, IN_SCHEMES, INT_MAX};
    Test_Check(IN_LookScheme(0, 2), "the PC scheme");
    for (size_t i = 0; i < sizeof schemes / sizeof schemes[0]; ++i)
        Test_Check(!IN_LookScheme(0, schemes[i]) && IN_LookCurrentScheme(0) == 2, "a bad scheme changes nothing");
}

/** Only the PC scheme takes samples. A new scheme drops what was gathered, the same scheme keeps it. */
static void scheme_gates_samples(void)
{
    const IN_Stick stick = {NATIVE_LOOK_STICK_FULL, -NATIVE_LOOK_STICK_FULL};
    for (int scheme = 0; scheme < 2; ++scheme) {
        Test_Check(IN_LookScheme(1, scheme), "scheme");
        IN_ModernInputSample(1, stick, stick, (NativeMouseLook){3.0, 3.0});
        const IN_ModernInput input = IN_ModernInputRead(1);
        Test_Check(!input.has_sample && input.mouse.x == 0.0 && input.aim.x == 0.0f, "no sample off the PC scheme");
    }
    Test_Check(IN_LookScheme(1, 2), "PC");
    IN_ModernInputSample(1, stick, stick, (NativeMouseLook){3.0, 4.0});
    Test_Check(IN_LookScheme(1, 2), "PC again");
    IN_ModernInput input = IN_ModernInputRead(1);
    Test_Check(input.has_sample && input.mouse.x == 3.0 && input.mouse.y == 4.0, "the same scheme keeps the counts");
    input = IN_ModernInputRead(1);
    Test_Check(input.mouse.x == 0.0 && input.move.x == 80.0f && input.aim.y == -80.0f,
               "the counts are consumed and the levels stay");
    IN_ModernInputSample(1, stick, stick, (NativeMouseLook){3.0, 4.0});
    Test_Check(IN_LookScheme(1, 0) && IN_LookScheme(1, 2), "away and back");
    input = IN_ModernInputRead(1);
    Test_Check(!input.has_sample && input.mouse.x == 0.0 && input.move.x == 0.0f, "a new scheme starts empty");
}

/** Sticks and counts that are not finite never reach the store, and a sum past the largest number is refused. */
static void look_refuses_without_losing(void)
{
    Test_Check(IN_LookScheme(0, 2), "PC");
    IN_LookClear(0);
    IN_ModernInputSample(0, (IN_Stick){FLT_TRUE_MIN, -0.0f}, (IN_Stick){FLT_MAX, -FLT_MAX},
                         (NativeMouseLook){7.0, 0.0});
    IN_ModernInput input = IN_ModernInputRead(0);
    Test_Check(input.move.x == FLT_TRUE_MIN && input.aim.x == FLT_MAX && input.aim.y == -FLT_MAX,
               "finite levels pass as they are");

    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){7.0, 0.0});
    IN_ModernInputSample(0, (IN_Stick){-INFINITY, 1.0f}, (IN_Stick){1.0f, NAN}, (NativeMouseLook){-INFINITY, 1.0});
    input = IN_ModernInputRead(0);
    Test_Check(input.mouse.x == 7.0 && input.mouse.y == 0.0, "a refused count keeps the ones before it");
    Test_Check(input.move.x == 0.0f && input.move.y == 0.0f && input.aim.x == 0.0f && input.aim.y == 0.0f,
               "a stick that is not finite is at rest");

    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){DBL_MAX, 1.0});
    IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){DBL_MAX, 1.0});
    input = IN_ModernInputRead(0);
    Test_Check(input.mouse.x == DBL_MAX && input.mouse.y == 1.0 && isfinite(input.turn.x),
               "a sampled sum that overflows is refused");

    IN_LookStage(0, (NativeMouseLook){0.25, -0.5}, (NativeMouseLook){0.125, 0.0});
    IN_LookStage(0, (NativeMouseLook){NAN, 0.0}, (NativeMouseLook){0});
    IN_LookStage(0, (NativeMouseLook){0}, (NativeMouseLook){0.0, INFINITY});
    NativeMouseLook step = IN_LookTakeStep(0);
    Test_Check(IN_LookStagedStick(0).x == 0.125, "the part of the stick outlives the step");
    Test_Check(step.x == 0.25 && step.y == -0.5, "a refused stage keeps the step before it");
    step = IN_LookTakeStep(0);
    Test_Check(step.x == 0.0 && step.y == 0.0, "a step is taken once");
    IN_LookStage(0, (NativeMouseLook){1.0, 1.0}, (NativeMouseLook){1.0, 1.0});
    (void)IN_ModernInputRead(0);
    step = IN_LookTakeStep(0);
    Test_Check(step.x == 0.0 && step.y == 0.0, "the next tick drops a step nobody took");
    Test_Check(IN_LookStagedStick(0).x == 0.0, "and the part of the stick with it");
    IN_LookViewStepSet(0, (NativeMouseLook){0.5, -0.25});
    IN_LookViewStepSet(0, (NativeMouseLook){NAN, 0.0});
    step = IN_LookViewStep(0);
    Test_Check(step.x == 0.5 && step.y == -0.25, "a refused view step keeps the one before it");
    IN_LookViewStepSet(COM_SEAT_MAX - 1, (NativeMouseLook){-0.75, 0.125});
    Test_Check(IN_LookViewStep(COM_SEAT_MAX - 1).x == -0.75 && IN_LookViewStep(0).x == 0.5,
               "a seat past the pads has a view step of its own");
    IN_LookFrameBuilt();
    for (int seat = 0; seat < COM_SEAT_MAX; ++seat) {
        step = IN_LookViewStep(seat);
        Test_Check(step.x == 0.0 && step.y == 0.0, "a built frame ends the view step of every seat");
    }
}

/** The late offset is every count since the tick, of each player alone. */
static void late_offsets(void)
{
    for (int player = 0; player < IN_PLAYERS; ++player) {
        Test_Check(IN_LookScheme(player, 2), "PC");
        IN_LookClear(player);
    }
    for (int player = 0; player < IN_PLAYERS; ++player) {
        const NativeMouseLook offset = IN_LookLateOffset(player);
        Test_Check(offset.x == 0.0 && offset.y == 0.0, "nobody moved");
    }
    IN_ModernInputSample(3, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){30.0, 0.0});
    IN_ModernInputSample(2, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){20.0, 0.0});
    for (int picture = 0; picture < 3; ++picture) {
        const NativeMouseLook late = IN_LookLateOffset(2);
        Test_Check(near(late.x, radians_of(20.0)) && late.y == 0.0, "every count since the tick on each picture");
    }
    Test_Check(near(IN_LookLateOffset(3).x, radians_of(30.0)), "each player has its own counts");
    Test_Check(IN_LookLateOffset(0).x == 0.0 && IN_LookLateOffset(1).x == 0.0, "and gives none to a player who held still");
}

/** Mouse reports at one rate and game ticks at another: no count is lost or turned twice. */
static void rates(int mouse_hz, int tick_hz)
{
    Test_Check(IN_LookScheme(0, 2), "PC");
    IN_LookClear(0);
    double read = 0.0, turned = 0.0, pending = 0.0;
    int tick = 1;
    for (int sample = 0; sample < mouse_hz; ++sample) {
        while ((long)tick * mouse_hz <= (long)sample * tick_hz) {
            const IN_ModernInput input = IN_ModernInputRead(0);
            Test_Check(input.mouse.x == pending && input.mouse.y == -pending, "a tick reads the counts since the last");
            read += input.mouse.x;
            turned += input.turn.x;
            pending = 0.0;
            ++tick;
        }
        IN_ModernInputSample(0, (IN_Stick){0}, (IN_Stick){0}, (NativeMouseLook){1.0, -1.0});
        pending += 1.0;
    }
    const IN_ModernInput last = IN_ModernInputRead(0);
    read += last.mouse.x;
    turned += last.turn.x;
    Test_Check(read == (double)mouse_hz && near(turned, radians_of((double)mouse_hz)), "every count once");
    const NativeMouseLook late = IN_LookLateOffset(0);
    Test_Check(late.x == 0.0 && late.y == 0.0, "nothing is left over after the last tick");
}

static void capture_decision(void)
{
    for (unsigned bits = 0; bits < 128U; ++bits) {
        const bool mouse = bits & 1U, focused = bits & 2U, active = bits & 4U, menu = bits & 8U;
        const bool console = bits & 16U, paused = bits & 32U, touch = bits & 64U;
        IN_LookCaptureSet(console, paused, touch);
        const MoTechCaptureDecision got = IN_LookCaptureDecide(mouse, focused, active, menu);
        const bool capture = mouse && focused && active && !menu && !console && !paused && !touch;
        Test_Check(got.capture_relative == capture && got.show_system_cursor == (mouse && !capture), "capture");
    }
    IN_LookCaptureSet(false, false, false);
    Test_Check(IN_TurnSpringScaleNow() == 1.0f, "no damping");
}

/** Before registration every row reads 0, and a row or a seat out of range never has a value, a name or limits. */
static void tune_out_of_range(void)
{
    Test_Check(IN_TuneGet(0, IN_TUNE_LOOK_SENSITIVITY) == 0 && IN_TuneGet(0, IN_TUNE_MOUSE_SENSITIVITY) == 0,
               "nothing registered");
    Test_Check(IN_TuneRegister(NULL) == MOTECH_ERR_CONTRACT, "no registry");
    static const int bad[] = {INT_MIN, -1, IN_TUNE_COUNT, INT_MAX};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        int minimum = 111, maximum = 222;
        Test_Check(!IN_TuneIsSeatRow(bad[i]) && IN_TuneGet(0, bad[i]) == 0 && !IN_TuneName(0, bad[i]), "bad row");
        Test_Check(!IN_TuneRange(bad[i], &minimum, &maximum) && minimum == 111 && maximum == 222, "no limits");
    }
    static const int seats[] = {INT_MIN, -1, IN_PLAYERS, INT_MAX};
    for (size_t i = 0; i < sizeof seats / sizeof seats[0]; ++i) {
        Test_Check(IN_TuneGet(seats[i], IN_TUNE_LOOK_DEAD_ZONE) == 0 && !IN_TuneName(seats[i], IN_TUNE_LOOK_DEAD_ZONE),
                   "bad seat");
        Test_Check(IN_TuneName(seats[i], IN_TUNE_MOUSE_SENSITIVITY) != NULL, "a global row ignores the seat");
    }
    Test_Check(!IN_TuneRange(0, NULL, NULL), "no outputs");
}

/** Text that is zero, negative, not finite or subnormal reads as a number inside the limits of its row. */
static void tune_odd_values(void)
{
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    Test_Check(registry && IN_TuneRegister(registry) == MOTECH_OK, "registered");
    static const char *const values[] = {"0",    "-0",  "-1",     "nan", "-nan",  "inf",
                                         "-inf", "",    "1e-320", "0.9", "words", "-99999999999999999999",
                                         "99999999999999999999"};
    for (size_t i = 0; i < sizeof values / sizeof values[0]; ++i) {
        for (int row = 0; row < IN_TUNE_COUNT; ++row) {
            int minimum = 0, maximum = 0;
            Test_Check(IN_TuneRange(row, &minimum, &maximum), "limits");
            Test_Check(motech_cvar_set(registry, IN_TuneName(3, row), values[i]) == MOTECH_OK, "set");
            const int got = IN_TuneGet(3, row);
            Test_Check(got >= minimum && got <= maximum, values[i]);
        }
    }
    Test_Check(motech_cvar_set(registry, "in_mouseSensitivity", "nan") == MOTECH_OK &&
                   IN_TuneGet(0, IN_TUNE_MOUSE_SENSITIVITY) == IN_RANGE_MOUSE_SENSITIVITY_MIN,
               "a sensitivity that is no number is the smallest, never zero");
    Test_Check(motech_cvar_set(registry, "in_pad1LookDeadZone", "-24") == MOTECH_OK && IN_TunePad(0).look_dead_zone == 0,
               "a negative dead zone is none");
    Test_Check(motech_cvar_set(registry, "in_walkSpeed", "0") == MOTECH_OK &&
                   IN_TuneKeyboard().walk_speed == IN_RANGE_WALK_SPEED_MIN,
               "walk speed");
    Test_Check(motech_cvar_set(registry, "in_mouseVertical", "1000") == MOTECH_OK &&
                   IN_TuneMouse().vertical_ratio == IN_RANGE_RATIO_MAX,
               "mouse ratio");
    motech_cvar_registry_destroy(registry);
}

static void labels(void)
{
    static const int bad[] = {INT_MIN, -1, IN_BIND_CATEGORY_COUNT, INT_MAX};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!IN_CategoryLabel(bad[i]) && IN_CategoryRows(bad[i], NULL) == 0, "no page");
    static const int targets[] = {INT_MIN, -1, IN_ACT_GAME_COUNT, INT_MAX};
    for (size_t i = 0; i < sizeof targets / sizeof targets[0]; ++i)
        for (int kind = IN_BIND_KIND_GAME; kind <= IN_BIND_KIND_COMMAND; ++kind)
            Test_Check(!IN_BindRowLabel((IN_BindRow){(IN_BindKind)kind, targets[i]}) &&
                           !IN_BindRowCommand((IN_BindRow){(IN_BindKind)kind, targets[i]}),
                       "no label and no command");
    Test_Check(!IN_BindRowLabel((IN_BindRow){IN_BIND_KIND_MENU, IN_MENU_COUNT}) &&
                   !IN_BindRowLabel((IN_BindRow){IN_BIND_KIND_COMMAND, IN_COMMAND_COUNT}) &&
                   !IN_BindRowLabel((IN_BindRow){IN_BIND_KIND_GAME, IN_ACT_L}),
               "past the menu targets and the commands, and a button no page lists");

    int game[IN_ACT_GAME_COUNT] = {0}, menu[IN_MENU_COUNT] = {0}, command[IN_COMMAND_COUNT] = {0};
    int *const listed[] = {[IN_BIND_KIND_GAME] = game, [IN_BIND_KIND_MENU] = menu, [IN_BIND_KIND_COMMAND] = command};
    for (int category = 0; category < IN_BIND_CATEGORY_COUNT; ++category) {
        IN_BindRow rows[IN_BINDING_PAGE_ROWS];
        for (int i = 0; i < IN_BINDING_PAGE_ROWS; ++i)
            rows[i] = (IN_BindRow){IN_BIND_KIND_GAME, -7};
        const int count = IN_CategoryRows(category, rows);
        Test_Check(IN_CategoryLabel(category) && count > 0 && count <= IN_BINDING_PAGE_ROWS, "a page");
        for (int i = 0; i < count; ++i) {
            Test_Check(IN_BindRowLabel(rows[i]) != NULL, "every row has a name");
            Test_Check((IN_BindRowCommand(rows[i]) != NULL) == (rows[i].kind == IN_BIND_KIND_COMMAND),
                       "a command row alone has a command");
            ++listed[rows[i].kind][rows[i].target];
        }
        for (int i = count; i < IN_BINDING_PAGE_ROWS; ++i)
            Test_Check(rows[i].target == -7, "nothing is written past the count");
    }
    for (int i = 0; i < IN_MENU_COUNT; ++i)
        Test_Check(menu[i] == 1, "every menu target is on one row");
    for (int i = 0; i < IN_COMMAND_COUNT; ++i)
        Test_Check(command[i] == 1, "every offered command is on one row");
    IN_BindRow offered[IN_BINDING_PAGE_ROWS];
    Test_Check(IN_CategoryRows(IN_BIND_COMMANDS, offered) == 2 && !strcmp(IN_BindRowCommand(offered[0]), "view_next") &&
                   !strcmp(IN_BindRowCommand(offered[1]), "view_prev"),
               "the console page offers the two view commands and no other");
    for (int i = 0; i < IN_ACT_GAME_COUNT; ++i)
        Test_Check(game[i] <= 1, "no game target is listed twice");
}

/** Every command formats into an exact buffer, refuses a byte less, and parses back to where it came from. */
static void command_round_trips(void)
{
    char out[32], small[32];
    int player = 0, target = 0;
    for (int t = 0; t < IN_ACT_GAME_COUNT; ++t) {
        for (int p = 0; p < IN_PLAYERS; ++p) {
            Test_Check(IN_TargetCommand(p, t, out, sizeof out), "game command");
            Test_Check(IN_TargetCommand(p, t, small, strlen(out) + 1) && !IN_TargetCommand(p, t, small, strlen(out)),
                       "exact fit");
            Test_Check(IN_CommandParse(out, &player, &target) && player == p && target == t, "parsed back");
        }
        Test_Check(IN_PadTargetCommand(t, out, sizeof out) && !IN_PadTargetCommand(t, small, strlen(out)), "pad");
        Test_Check(IN_CommandParse(out, &player, &target) && player == IN_PLAYER_ANY && target == t, "any pad");
    }
    for (int t = 0; t < IN_MENU_COUNT; ++t) {
        Test_Check(IN_MenuCommand(t, out, sizeof out) && !IN_MenuCommand(t, small, strlen(out)), "menu command");
        Test_Check(IN_CommandParse(out, &player, &target) && player == IN_PLAYER_MENU && target == t, "menu");
    }
}

static void command_refusals(void)
{
    char out[32] = "kept";
    static const int bad[] = {INT_MIN, -1, IN_ACT_GAME_COUNT, INT_MAX};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        Test_Check(!IN_TargetName(bad[i]) && !IN_MenuTargetName(bad[i]), "no name");
        Test_Check(!IN_TargetCommand(0, bad[i], out, sizeof out) && !IN_PadTargetCommand(bad[i], out, sizeof out) &&
                       !IN_MenuCommand(bad[i], out, sizeof out),
                   "no command");
    }
    static const int players[] = {INT_MIN, IN_PLAYER_ANY, IN_PLAYER_MENU, IN_PLAYERS, INT_MAX};
    for (size_t i = 0; i < sizeof players / sizeof players[0]; ++i)
        Test_Check(!IN_TargetCommand(players[i], IN_ACT_A, out, sizeof out), "no such player");
    Test_Check(!strcmp(out, "kept"), "a refusal writes nothing");
    Test_Check(!IN_TargetCommand(0, IN_ACT_A, out, 0) && !IN_MenuCommand(IN_MENU_UP, out, 0), "no room");

    static const char *const text[] = {"",       "+",     "+p",    "+p1",     "+p1_",      "+p0_a",      "+p9_a",
                                       "+p1a",   "+menu", "+menu_", "+menu_a", "+menu_up ", "+p1_a ",     " +a",
                                       "+A",     "a",     "-a",    "+p1_menu_up"};
    for (size_t i = 0; i < sizeof text / sizeof text[0]; ++i) {
        /* An exact heap copy, so a read past the end is caught by the sanitizer. */
        char *copy = strdup(text[i]);
        int player = 77, target = 77;
        Test_Check(copy && !IN_CommandParse(copy, &player, &target) && player == 77 && target == 77, text[i]);
        free(copy);
    }
    int player = 0, target = 0;
    Test_Check(!IN_CommandParse(NULL, &player, &target), "no text");
}

/** The key tables: nothing before the init, then unique names MoTech parses and codes only inside the ranges. */
static void key_tables(void)
{
    Test_Check(IN_KeymapNameCount() == 0 && !IN_KeymapName(0) && !IN_KeymapKeyCode(SDL_SCANCODE_A) &&
                   !IN_KeymapMouseCode(1) && IN_KeymapApply(NULL, NULL, NULL) == MOTECH_ERR_CONTRACT,
               "nothing before the init");
    Test_Check(IN_KeymapInit() == MOTECH_OK && IN_KeymapInit() == MOTECH_OK, "init, twice");
    static const int codes[] = {INT_MIN, -1, 0, SDL_SCANCODE_COUNT, INT_MAX};
    for (size_t i = 0; i < sizeof codes / sizeof codes[0]; ++i)
        Test_Check(!IN_KeymapKeyCode(codes[i]), "no such scancode");
    static const int buttons[] = {INT_MIN, -1, 0, 9, INT_MAX};
    for (size_t i = 0; i < sizeof buttons / sizeof buttons[0]; ++i)
        Test_Check(!IN_KeymapMouseCode(buttons[i]), "no such button");
    for (int button = 1; button <= 8; ++button)
        Test_Check(IN_KeymapMouseCode(button) != 0, "eight buttons");
    const size_t count = IN_KeymapNameCount();
    Test_Check(count > 40 && !IN_KeymapName(count) && !IN_KeymapName(SIZE_MAX), "the name range");
    for (size_t i = 0; i < count; ++i) {
        MoTechInputSource source;
        Test_Check(motech_config_key_parse(IN_KeymapName(i), &source) == MOTECH_OK, "a name MoTech takes");
        for (size_t j = i + 1; j < count; ++j)
            Test_Check(strcmp(IN_KeymapName(i), IN_KeymapName(j)) != 0, "one name, one key");
    }
    static const int menus[] = {INT_MIN, -1, IN_MENU_COUNT, INT_MAX};
    for (size_t i = 0; i < sizeof menus / sizeof menus[0]; ++i)
        Test_Check(IN_KeymapMenuPadKeys(menus[i]) == 0, "no such menu target");
}

typedef struct {
    MoTechCvarRegistry *cvars;
    MoTechConsole *console;
    MoTechConfig *config;
    IN_Maps maps;
    IN_MapIds ids;
} Keys;

static void keys_open(Keys *keys)
{
    keys->cvars = motech_cvar_registry_create();
    keys->console = motech_console_create(keys->cvars);
    keys->config = motech_config_create(keys->console, keys->cvars, NULL);
    Test_Check(keys->config && IN_MapsCreate(&keys->maps, &keys->ids) == MOTECH_OK, "a config and the maps");
}

static void keys_close(Keys *keys)
{
    IN_MapsDestroy(&keys->maps);
    motech_config_destroy(keys->config);
    motech_console_destroy(keys->console);
    motech_cvar_registry_destroy(keys->cvars);
}

static void press(const IN_Maps *maps, uint32_t device, uint32_t code, float value)
{
    const MoTechInputEvent event = {.type = MOTECH_INPUT_BUTTON, .device = device, .code = code, .value = value};
    IN_MapsHandle(maps, &event);
}

/** A missing or damaged key, player or target binds nothing and leaves the key as it was. */
static void assign_refusals(void)
{
    Keys keys;
    keys_open(&keys);
    Test_Check(motech_config_bind(keys.config, "k", "+p1_a") == MOTECH_OK, "k");
    static const char *const bad_keys[] = {"", "kk", "f13", "mouse0", "mouse9", "pad32", "pad01", "a-very-long-name"};
    for (size_t i = 0; i < sizeof bad_keys / sizeof bad_keys[0]; ++i)
        Test_Check(IN_KeymapAssign(keys.config, bad_keys[i], 0, IN_ACT_A) == MOTECH_ERR_INVALID &&
                       IN_KeymapAssignMenu(keys.config, bad_keys[i], IN_MENU_UP) == MOTECH_ERR_INVALID,
                   "no such key");
    Test_Check(IN_KeymapAssign(keys.config, NULL, 0, IN_ACT_A) < 0 && IN_KeymapAssignMenu(keys.config, NULL, 0) < 0,
               "no key");
    static const int players[] = {INT_MIN, IN_PLAYER_ANY, IN_PLAYER_MENU, IN_PLAYERS, INT_MAX};
    for (size_t i = 0; i < sizeof players / sizeof players[0]; ++i)
        Test_Check(IN_KeymapAssign(keys.config, "k", players[i], IN_ACT_B) == MOTECH_ERR_INVALID, "player");
    static const int targets[] = {INT_MIN, -1, IN_ACT_GAME_COUNT, INT_MAX};
    for (size_t i = 0; i < sizeof targets / sizeof targets[0]; ++i)
        Test_Check(IN_KeymapAssign(keys.config, "k", 0, targets[i]) == MOTECH_ERR_INVALID &&
                       IN_KeymapAssignMenu(keys.config, "k", targets[i]) == MOTECH_ERR_INVALID &&
                       IN_KeymapRelease(keys.config, "k", 0, targets[i]) == MOTECH_ERR_NOT_FOUND,
                   "target");
    Test_Check(!strcmp(motech_config_binding(keys.config, "k"), "+p1_a"), "unchanged");
    Test_Check(IN_KeymapAssign(NULL, "k", 0, IN_ACT_A) < 0 &&
                   IN_KeymapRelease(NULL, "k", 0, IN_ACT_A) == MOTECH_ERR_NOT_FOUND,
               "no config");
    Test_Check(IN_KeymapRelease(keys.config, "nope", 0, IN_ACT_A) == MOTECH_ERR_NOT_FOUND, "release of no key");

    char longest[201];
    memset(longest, 'x', sizeof longest - 1);
    longest[sizeof longest - 1] = '\0';
    Test_Check(motech_config_bind(keys.config, "j", longest) == MOTECH_OK, "the longest command");
    Test_Check(IN_KeymapAssignMenu(keys.config, "j", IN_MENU_UP) < 0 &&
                   !strcmp(motech_config_binding(keys.config, "j"), longest),
               "a command that does not fit beside the menu target is not cut");
    Test_Check(IN_KeymapAssign(keys.config, "j", 0, IN_ACT_A) == MOTECH_OK &&
                   !strcmp(motech_config_binding(keys.config, "j"), "+p1_a"),
               "a game target takes the place of the command");
    keys_close(&keys);
}

/** The finders stop at their capacity, and release drops one statement, then the key. */
static void find_and_release(void)
{
    Keys keys;
    keys_open(&keys);
    const uint64_t empty = IN_KeymapSignature(keys.config);
    Test_Check(IN_KeymapSignature(NULL) == empty, "no config signs as no binds");
    Test_Check(IN_KeymapAssign(keys.config, "g", 1, IN_ACT_Z) == MOTECH_OK &&
                   IN_KeymapAssignMenu(keys.config, "g", IN_MENU_BACK) == MOTECH_OK &&
                   IN_KeymapAssign(keys.config, "h", 1, IN_ACT_Z) == MOTECH_OK &&
                   IN_KeymapAssign(keys.config, "pad4", IN_PLAYER_ANY, IN_ACT_Z) == MOTECH_OK,
               "binds");
    Test_Check(IN_KeymapSignature(keys.config) != empty, "the signature moves");
    const char *names[4] = {0};
    Test_Check(IN_KeymapKeysFor(keys.config, 1, IN_ACT_Z, NULL, 0) == 0, "no capacity, no write");
    Test_Check(IN_KeymapKeysFor(keys.config, 1, IN_ACT_Z, names, 1) == 1 && !names[1], "one");
    Test_Check(IN_KeymapKeysFor(keys.config, 1, IN_ACT_Z, names, 4) == 3, "two keys and the pad of every player");
    Test_Check(IN_KeymapKeysFor(keys.config, IN_PLAYERS, IN_ACT_Z, names, 4) == 1, "only the shared pad bind");
    Test_Check(IN_KeymapMenuKeysFor(keys.config, IN_MENU_BACK, names, 4) == 1 && !strcmp(names[0], "g"), "menu key");
    Test_Check(IN_KeymapMenuKeysFor(keys.config, -1, names, 4) == 0 &&
                   IN_KeymapMenuKeysFor(keys.config, IN_MENU_COUNT, names, 4) == 0,
               "no such menu target");
    Test_Check(IN_KeymapRelease(keys.config, "g", 0, IN_ACT_Z) == MOTECH_ERR_NOT_FOUND, "another player's key");
    Test_Check(IN_KeymapRelease(keys.config, "g", 1, IN_ACT_Z) == MOTECH_OK &&
                   !strcmp(motech_config_binding(keys.config, "g"), "+menu_back"),
               "the menu statement stays");
    Test_Check(IN_KeymapRelease(keys.config, "g", IN_PLAYER_MENU, IN_MENU_BACK) == MOTECH_OK &&
                   !motech_config_binding(keys.config, "g"),
               "a key with no statement is unbound");
    Test_Check(IN_KeymapRelease(keys.config, "h", 1, IN_ACT_Z) == MOTECH_OK &&
                   IN_KeymapRelease(keys.config, "pad4", 2, IN_ACT_Z) == MOTECH_OK &&
                   IN_KeymapSignature(keys.config) == empty,
               "all gone");
    keys_close(&keys);
}

/** The applied map moves with the keys, and a statement the key cannot carry refuses the apply. */
static void apply_binds(void)
{
    Keys keys;
    keys_open(&keys);
    Test_Check(IN_KeymapFactory(keys.config) == MOTECH_OK &&
                   IN_KeymapApply(keys.config, &keys.maps, &keys.ids) == MOTECH_OK,
               "factory binds");
    press(&keys.maps, MOTECH_DEVICE_KEYBOARD, IN_KeymapKeyCode(SDL_SCANCODE_W), 1.0f);
    Test_Check(motech_input_axis_value(keys.maps.seat[0], keys.ids.axis[IN_AXIS_KEY_Y]) == 1.0f &&
                   motech_input_action_down(keys.maps.shared, keys.ids.menu[IN_MENU_UP]),
               "W walks and moves the menu");
    press(&keys.maps, MOTECH_DEVICE_KEYBOARD, IN_KeymapKeyCode(SDL_SCANCODE_S), 1.0f);
    Test_Check(motech_input_axis_value(keys.maps.seat[0], keys.ids.axis[IN_AXIS_KEY_Y]) == 0.0f, "W and S cancel");
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        press(&keys.maps, MOTECH_DEVICE_GAMEPAD, IN_CODE_PAD(seat, 0), 1.0f);
        for (int other = 0; other < IN_PLAYERS; ++other)
            Test_Check(motech_input_action_down(keys.maps.seat[other], keys.ids.action[IN_ACT_R]) == (other <= seat),
                       "each pad jumps its player alone");
    }
    Test_Check(IN_KeymapMenuPadKeys(IN_MENU_CONFIRM) == 1U, "pad0 confirms");

    motech_config_unbind_all(keys.config);
    Test_Check(IN_KeymapApply(keys.config, &keys.maps, &keys.ids) == MOTECH_OK &&
                   IN_KeymapMenuPadKeys(IN_MENU_CONFIRM) == 0,
               "a new apply drops the old binds");

    static const char *const keys_of_one_action[] = {"g", "h", "i", "j", "k", "l", "m"};
    for (size_t i = 0; i < sizeof keys_of_one_action / sizeof keys_of_one_action[0]; ++i)
        Test_Check(IN_KeymapAssign(keys.config, keys_of_one_action[i], 0, IN_ACT_A) == MOTECH_OK, "assign");
    Test_Check(IN_KeymapApply(keys.config, &keys.maps, &keys.ids) == MOTECH_OK, "seven keys on one action");

    motech_config_unbind_all(keys.config);
    Test_Check(motech_config_bind(keys.config, "g", "say hello; ;+nothing") == MOTECH_OK &&
                   IN_KeymapApply(keys.config, &keys.maps, &keys.ids) == MOTECH_OK,
               "a command of no target is left alone");
    Test_Check(motech_config_bind(keys.config, "g", "+a") == MOTECH_OK &&
                   IN_KeymapApply(keys.config, &keys.maps, &keys.ids) == MOTECH_ERR_INVALID,
               "a keyboard key has no pad of every player");
    Test_Check(motech_config_bind(keys.config, "g", "+p1_a") == MOTECH_OK &&
                   motech_config_bind(keys.config, "pad26", "+menu_up") == MOTECH_OK &&
                   IN_KeymapApply(keys.config, &keys.maps, &keys.ids) == MOTECH_ERR_INVALID,
               "a pad key past the half axes is no menu key");
    keys_close(&keys);
}

/**
 * Runs the input edge checks.
 *
 * @return 0 when every check passed.
 */
int main(void)
{
    angles_of_odd_counts();
    look_players_out_of_range();
    scheme_gates_samples();
    look_refuses_without_losing();
    late_offsets();
    rates(984, 37);
    rates(37, 984);
    rates(984, 984);
    rates(37, 37);
    capture_decision();
    tune_out_of_range();
    tune_odd_values();
    labels();
    command_round_trips();
    command_refusals();
    key_tables();
    assign_refusals();
    find_and_release();
    apply_binds();
    return 0;
}
