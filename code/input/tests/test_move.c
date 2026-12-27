/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Movement from the keys to the stick the game reads. W, A, S and D are a full stick, straight and between two keys,
 * whatever a gamepad is set to or holds. Shift held walks and Shift let go runs again at once. A stick alone passes through its
 * own processing unchanged.
 */
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_scancode.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "in_life.h"
#include "in_look.h"
#include "in_pad.h"
#include "in_padproc.h"
#include "in_plugin.h"
#include "in_sdl.h"
#include "in_test_support.h"
#include "in_tune.h"

/* The share of the stick on each axis when two keys at a right angle are held: one over the square root of two. */
static constexpr float DIAGONAL = 0.70710678f;
/* The share of the run that Shift walks at. */
static constexpr float WALK = 0.5f;
static constexpr float SLACK = 1e-6f;
/* Game ticks of a long hold, over ten seconds at the fastest tick. */
enum { HOLD_TICKS = 1024 };

/** One set of held movement keys and the direction it gives. */
typedef struct Direction {
    int first, second; /* scancodes, 0 for no second key */
    float x, y;
} Direction;

static const Direction directions[] = {
    {SDL_SCANCODE_W, 0, 0.0f, 1.0f},
    {SDL_SCANCODE_S, 0, 0.0f, -1.0f},
    {SDL_SCANCODE_A, 0, -1.0f, 0.0f},
    {SDL_SCANCODE_D, 0, 1.0f, 0.0f},
    {SDL_SCANCODE_W, SDL_SCANCODE_D, DIAGONAL, DIAGONAL},
    {SDL_SCANCODE_W, SDL_SCANCODE_A, -DIAGONAL, DIAGONAL},
    {SDL_SCANCODE_S, SDL_SCANCODE_D, DIAGONAL, -DIAGONAL},
    {SDL_SCANCODE_S, SDL_SCANCODE_A, -DIAGONAL, -DIAGONAL},
};
enum { DIRECTIONS = sizeof directions / sizeof directions[0] };

/**
 * Presses or releases the keys of a direction.
 * @param direction The direction.
 * @param down True for a press.
 */
static void hold(const Direction *direction, bool down)
{
    InTest_Key(direction->first, down);
    if (direction->second)
        InTest_Key(direction->second, down);
}

/**
 * Moves an axis of the first gamepad.
 * @param axis The SDL axis.
 * @param value -1 to 1.
 */
static void move_stick(SDL_GamepadAxis axis, float value)
{
    const MoTechInputEvent event = {.type = MOTECH_INPUT_AXIS,
                                    .device = MOTECH_DEVICE_GAMEPAD,
                                    .code = IN_CODE_PAD(0, IN_PAD_ANALOG_BASE + axis),
                                    .value = value};
    TEST_CHECK(IN_SdlPush(&event) == MOTECH_OK);
}

/**
 * Sets a setting of the engine.
 * @param name Cvar name.
 * @param value Cvar text.
 */
static void set(const char *name, const char *value)
{
    TEST_CHECK(motech_cvar_set(motech_engine_cvars(InTest_Engine()), name, value) == MOTECH_OK);
}

/**
 * Reads the first player for one game tick and checks the movement the game gets, on the modern stick and in the bytes of the
 * cartridge's pad.
 * @param x Expected share to the right.
 * @param y Expected share forward.
 */
static void moves(float x, float y)
{
    IN_PadFrame frame;
    (void)InTest_Frame();
    TEST_CHECK(IN_PadRead(0, &frame) == MOTECH_OK);
    const IN_ModernInput input = IN_ModernInputRead(0);
    if (!(fabsf(input.move.x - x) <= SLACK && fabsf(input.move.y - y) <= SLACK))
        (void)fprintf(stderr, "moves %f %f, wanted %f %f\n", (double)input.move.x, (double)input.move.y, (double)x, (double)y);
    TEST_CHECK(input.has_sample && fabsf(input.move.x - x) <= SLACK && fabsf(input.move.y - y) <= SLACK);
    TEST_CHECK(frame.stick_x == lroundf(x * IN_STICK_MAX) && frame.stick_y == lroundf(y * IN_STICK_MAX));
}

/**
 * Every direction is a full stick and a diagonal is as long as a straight push. Letting go falls back at once.
 * @param rest_x What the player moves by with no key held, to the right.
 * @param rest_y The same, forward.
 */
static void keys_run_over(float rest_x, float rest_y)
{
    for (int i = 0; i < DIRECTIONS; ++i) {
        hold(&directions[i], true);
        moves(directions[i].x, directions[i].y);
        TEST_CHECK(fabsf(hypotf(directions[i].x, directions[i].y) - 1.0f) <= SLACK);
        hold(&directions[i], false);
        moves(rest_x, rest_y);
    }
}

/**
 * Every direction runs from a stand.
 */
static void keys_run_at_the_full_stick(void)
{
    keys_run_over(0.0f, 0.0f);
}

/**
 * Two opposite keys cancel, and a third one decides.
 */
static void opposite_keys_cancel(void)
{
    InTest_Key(SDL_SCANCODE_A, true);
    InTest_Key(SDL_SCANCODE_D, true);
    moves(0.0f, 0.0f);
    InTest_Key(SDL_SCANCODE_W, true);
    moves(0.0f, 1.0f);
    InTest_Key(SDL_SCANCODE_D, false);
    moves(-DIAGONAL, DIAGONAL);
    InTest_Key(SDL_SCANCODE_A, false);
    InTest_Key(SDL_SCANCODE_W, false);
    moves(0.0f, 0.0f);
}

/**
 * A key held for many ticks stays at the full stick on every one of them.
 */
static void a_long_hold_never_slows(void)
{
    InTest_Key(SDL_SCANCODE_W, true);
    for (int tick = 0; tick < HOLD_TICKS; ++tick)
        moves(0.0f, 1.0f);
    InTest_Key(SDL_SCANCODE_W, false);
    moves(0.0f, 0.0f);
}

/**
 * Shift walks while it is held, in every direction and in either order of the presses, and its release runs on the next tick.
 */
static void shift_walks_only_while_held(void)
{
    InTest_Key(SDL_SCANCODE_LSHIFT, true);
    moves(0.0f, 0.0f);
    InTest_Key(SDL_SCANCODE_LSHIFT, false);
    for (int i = 0; i < DIRECTIONS; ++i) {
        const float x = directions[i].x, y = directions[i].y;
        hold(&directions[i], true);
        moves(x, y);
        InTest_Key(SDL_SCANCODE_LSHIFT, true);
        moves(x * WALK, y * WALK);
        moves(x * WALK, y * WALK);
        InTest_Key(SDL_SCANCODE_LSHIFT, false);
        moves(x, y);
        hold(&directions[i], false);
        InTest_Key(SDL_SCANCODE_LSHIFT, true);
        hold(&directions[i], true);
        moves(x * WALK, y * WALK);
        InTest_Key(SDL_SCANCODE_LSHIFT, false);
        moves(x, y);
        hold(&directions[i], false);
        moves(0.0f, 0.0f);
    }
    /* A tap leaves nothing behind, however often it comes. */
    InTest_Key(SDL_SCANCODE_W, true);
    for (int tap = 0; tap < 3; ++tap) {
        InTest_Key(SDL_SCANCODE_LSHIFT, true);
        moves(0.0f, WALK);
        InTest_Key(SDL_SCANCODE_LSHIFT, false);
        moves(0.0f, 1.0f);
    }
    InTest_Key(SDL_SCANCODE_W, false);
    moves(0.0f, 0.0f);
    TEST_CHECK(motech_cvar_find(motech_engine_cvars(InTest_Engine()), "in_walkMode") == nullptr);
}

/**
 * No setting of the gamepad reaches the keys: neither its sensitivity, dead zones and inverts nor its southpaw layout.
 */
static void pad_settings_leave_the_keys_alone(void)
{
    static const struct {
        const char *name, *value, *factory;
    } settings[] = {{"in_pad1MoveSensitivity", "1", "16"}, {"in_pad1MoveDeadZone", "50", "24"},
                    {"in_pad1OuterDeadZone", "20", "0"},   {"in_pad1DeadZoneShape", "1", "0"},
                    {"in_pad1MoveInvertX", "1", "0"},      {"in_pad1MoveInvertY", "1", "0"},
                    {"in_pad1StickLayout", "1", "0"}};
    enum { SETTINGS = sizeof settings / sizeof settings[0] };
    for (int i = 0; i < SETTINGS; ++i) {
        set(settings[i].name, settings[i].value);
        keys_run_at_the_full_stick();
        set(settings[i].name, settings[i].factory);
    }
    for (int i = 0; i < SETTINGS; ++i)
        set(settings[i].name, settings[i].value);
    keys_run_at_the_full_stick();
    shift_walks_only_while_held();
    for (int i = 0; i < SETTINGS; ++i)
        set(settings[i].name, settings[i].factory);
}

/**
 * A stick that is pushed or rests off its centre takes nothing from a held key, and moves again once the key is let go.
 */
static void a_deflected_stick_leaves_the_keys_alone(void)
{
    move_stick(SDL_GAMEPAD_AXIS_LEFTY, 1.0f);
    moves(0.0f, -1.0f);
    keys_run_over(0.0f, -1.0f);
    move_stick(SDL_GAMEPAD_AXIS_LEFTY, 0.0f);
    moves(0.0f, 0.0f);
}

/**
 * A stick alone gives what its own processing gives, at rest, inside the dead zone, part of the way, full and at a slant.
 */
static void the_stick_passes_through(void)
{
    static const float pushes[][2] = {{0.0f, 0.0f},  {0.1f, 0.1f},   {0.5f, 0.0f},  {0.0f, -0.5f}, {-0.75f, 0.25f},
                                      {1.0f, 0.0f},  {0.0f, 1.0f},   {-1.0f, 0.0f}, {0.0f, -1.0f}, {1.0f, 1.0f},
                                      {-0.6f, -0.8f}};
    const IN_PadTuning tuning = IN_TunePad(0);
    for (size_t i = 0; i < sizeof pushes / sizeof pushes[0]; ++i) {
        /* SDL counts down as positive, the game counts forward as positive. */
        move_stick(SDL_GAMEPAD_AXIS_LEFTX, pushes[i][0]);
        move_stick(SDL_GAMEPAD_AXIS_LEFTY, -pushes[i][1]);
        const IN_PadVec want = IN_PadprocMove(&tuning, pushes[i][0], pushes[i][1]);
        moves(want.x, want.y);
    }
    /* A full push is the full stick, and part of the way walks with no key. */
    move_stick(SDL_GAMEPAD_AXIS_LEFTX, 0.0f);
    move_stick(SDL_GAMEPAD_AXIS_LEFTY, -1.0f);
    moves(0.0f, 1.0f);
    const float dead = IN_PadprocDeadFraction(IN_PAD_FACTORY_DEAD_ZONE);
    move_stick(SDL_GAMEPAD_AXIS_LEFTY, -(dead + (1.0f - dead) * WALK));
    moves(0.0f, WALK);
    move_stick(SDL_GAMEPAD_AXIS_LEFTY, 0.0f);
    moves(0.0f, 0.0f);
}

/**
 * Runs the movement checks on one plugin.
 * @return Zero when every check held.
 */
int main(void)
{
    TEST_CHECK(InTest_Engine() != nullptr);
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(motech_engine_register_plugin(InTest_Engine(), &info) == MOTECH_OK);
    keys_run_at_the_full_stick();
    opposite_keys_cancel();
    a_long_hold_never_slows();
    shift_walks_only_while_held();
    pad_settings_leave_the_keys_alone();
    a_deflected_stick_leaves_the_keys_alone();
    the_stick_passes_through();
    IN_Shutdown();
    InTest_Destroy();
    (void)printf("input move passed\n");
    return 0;
}
