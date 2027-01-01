/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Hostile touch, mouse, pad, seat and script input: positions that are not finite or leave
 * the surface, odd surfaces and rates, every finger slot taken, raw axes at the ends of int16,
 * seats out of range and bad commands. The SDL gamepad calls are faked through the linker.
 */
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/src/ENGINE/CONTPAD/weapon_select.h"
#include "in_actions.h"
#include "in_mouse.h"
#include "in_pad.h"
#include "in_padproc.h"
#include "in_ranges.h"
#include "in_script.h"
#include "in_sdl.h"
#include "in_seat.h"
#include "in_test_support.h"
#include "in_touch.h"
#include "in_tune.h"
#include "motech/touch.h"
#include "touch_zones.h"

enum { DRAIN_MAX = 64, FAKE_PADS = IN_PLAYERS + 1 };

typedef struct Drained {
    MoTechInputEvent items[DRAIN_MAX];
    size_t count;
} Drained;

static char fake_pads[FAKE_PADS];
static SDL_GamepadType fake_type = SDL_GAMEPAD_TYPE_XBOXONE;
static int opened;
static int closed;

SDL_Gamepad *Fake_OpenGamepad(SDL_JoystickID id) __asm__("__wrap_SDL_OpenGamepad");
void Fake_CloseGamepad(SDL_Gamepad *pad) __asm__("__wrap_SDL_CloseGamepad");
bool Fake_SetGamepadPlayerIndex(SDL_Gamepad *pad,
                                int player) __asm__("__wrap_SDL_SetGamepadPlayerIndex");
const char *Fake_GetGamepadName(SDL_Gamepad *pad) __asm__("__wrap_SDL_GetGamepadName");
SDL_GamepadType Fake_GetGamepadType(SDL_Gamepad *pad) __asm__("__wrap_SDL_GetGamepadType");
Uint16 Fake_GetGamepadVendor(SDL_Gamepad *pad) __asm__("__wrap_SDL_GetGamepadVendor");
Uint16 Fake_GetGamepadProduct(SDL_Gamepad *pad) __asm__("__wrap_SDL_GetGamepadProduct");
SDL_GamepadButtonLabel
Fake_GetGamepadButtonLabel(SDL_Gamepad *pad,
                           SDL_GamepadButton button) __asm__("__wrap_SDL_GetGamepadButtonLabel");

/**
 * Opens a faked pad.
 * @param id Joystick id, 1 to FAKE_PADS.
 * @return The handle.
 */
SDL_Gamepad *Fake_OpenGamepad(SDL_JoystickID id) {
    TEST_CHECK(id >= 1 && id <= FAKE_PADS);
    ++opened;
    return (SDL_Gamepad *)(void *)&fake_pads[id - 1];
}

/**
 * Counts a close.
 * @param pad Unused.
 */
void Fake_CloseGamepad(SDL_Gamepad *pad) {
    (void)pad;
    ++closed;
}

/**
 * Takes the player index.
 * @param pad Unused.
 * @param player Unused.
 * @return True.
 */
bool Fake_SetGamepadPlayerIndex(SDL_Gamepad *pad, int player) {
    (void)pad;
    (void)player;
    return true;
}

/**
 * Names the faked pad.
 * @param pad Unused.
 * @return The name.
 */
const char *Fake_GetGamepadName(SDL_Gamepad *pad) {
    (void)pad;
    return "fake pad";
}

/**
 * Gives the type the test chose.
 * @param pad Unused.
 * @return The type.
 */
SDL_GamepadType Fake_GetGamepadType(SDL_Gamepad *pad) {
    (void)pad;
    return fake_type;
}

/**
 * Gives no vendor.
 * @param pad Unused.
 * @return Zero.
 */
Uint16 Fake_GetGamepadVendor(SDL_Gamepad *pad) {
    (void)pad;
    return 0;
}

/**
 * Gives no product.
 * @param pad Unused.
 * @return Zero.
 */
Uint16 Fake_GetGamepadProduct(SDL_Gamepad *pad) {
    (void)pad;
    return 0;
}

/**
 * Labels the east button by the chosen type.
 * @param pad Unused.
 * @param button Unused.
 * @return A on a Nintendo pad, else B.
 */
SDL_GamepadButtonLabel Fake_GetGamepadButtonLabel(SDL_Gamepad *pad, SDL_GamepadButton button) {
    (void)pad;
    (void)button;
    return fake_type == SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO ? SDL_GAMEPAD_BUTTON_LABEL_A
                                                             : SDL_GAMEPAD_BUTTON_LABEL_B;
}

/**
 * Takes every queued event out of the ring.
 * @param out Receives the first DRAIN_MAX events.
 */
static void drain(Drained *out) {
    out->count = 0;
    while (out->count < DRAIN_MAX && IN_SdlPop(&out->items[out->count]))
        ++out->count;
    TEST_CHECK(!IN_SdlPop(&(MoTechInputEvent){0}));
}

/**
 * Finds the first drained event of a type and code.
 * @param events The drained events.
 * @param type Event type.
 * @param code Event code.
 * @return The event, or nullptr.
 */
static const MoTechInputEvent *find(const Drained *events, uint32_t type, uint32_t code) {
    for (size_t i = 0; i < events->count; ++i)
        if (events->items[i].type == type && events->items[i].code == code)
            return &events->items[i];
    return nullptr;
}

/**
 * Positions and surfaces that are not finite or not positive are refused and queue nothing.
 */
static void hostile_positions(void) {
    static const float bad[] = {NAN, INFINITY, -INFINITY, -0.001f, 1.001f};
    Drained events;
    TEST_CHECK(IN_TouchSurface(1337.0f, 777.0f) == MOTECH_OK);
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        TEST_CHECK(IN_TouchFinger(1, bad[i], 0.5f, true) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_TouchFinger(1, 0.5f, bad[i], true) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_TouchFinger(1, bad[i], bad[i], false) ==
                   MOTECH_OK); /* a lift of a finger never down */
    }
    TEST_CHECK(IN_TouchSurface(NAN, NAN) == MOTECH_ERR_INVALID &&
               IN_TouchSurface(-INFINITY, 1.0f) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_TouchSurface(0.0f, 0.0f) == MOTECH_ERR_INVALID &&
               IN_TouchSurface(1.0f, -0.0f) == MOTECH_ERR_INVALID);
    drain(&events);
    TEST_CHECK(events.count == 0);
}

/**
 * Takes every finger slot on one surface: the eleventh finger is refused, an unknown lift changes
 * nothing and every lift leaves the stick at rest and no button down.
 * @param width Surface width.
 * @param height Surface height.
 */
static void saturation(float width, float height) {
    MoTechViewportOrientation orientation;
    MoTechTouchLayout layout;
    TEST_CHECK(motech_viewport_orientation(width, height, &orientation) == MOTECH_OK);
    TEST_CHECK(motech_touch_layout(width, height, orientation, &layout) == MOTECH_OK);
    TEST_CHECK(IN_TouchSurface(width, height) == MOTECH_OK);
    const float sx = (Touch_Stick(&layout).x + Touch_Stick(&layout).w / 2) / width;
    const float sy = (Touch_Stick(&layout).y + Touch_Stick(&layout).h / 2) / height;
    Drained events;

    TEST_CHECK(IN_TouchFinger(0, sx, sy, true) == MOTECH_OK);
    for (uint32_t i = 0; i < MOTECH_TOUCH_BUTTONS; ++i) {
        const MoTechViewportRect b = Touch_Button(&layout, i);
        TEST_CHECK(IN_TouchFinger(i + 1, (b.x + b.w / 2) / width, (b.y + b.h / 2) / height, true) ==
                   MOTECH_OK);
    }
    for (uint32_t i = MOTECH_TOUCH_BUTTONS + 1; i < MOTECH_TOUCH_MAX_FINGERS - 1; ++i)
        TEST_CHECK(IN_TouchFinger(i, 0.5f, 0.0f, true) == MOTECH_OK);
    TEST_CHECK(IN_TouchFinger(UINT32_MAX, 1.0f, 0.0f, true) == MOTECH_OK);
    drain(&events);
    TEST_CHECK(IN_TouchFinger(1000, 0.5f, 0.5f, true) == MOTECH_ERR_FULL);
    TEST_CHECK(IN_TouchFinger(1000, 0.5f, 0.5f, false) == MOTECH_OK);
    drain(&events);
    TEST_CHECK(!find(&events, MOTECH_INPUT_BUTTON, IN_CODE_PAD(0, 0)));
    TEST_CHECK(IN_TouchFinger(0, 0.0f, 1.0f, true) ==
               MOTECH_OK); /* a held finger still moves when all are taken */
    drain(&events);
    const MoTechInputEvent *x =
        find(&events, MOTECH_INPUT_AXIS, IN_CODE_PAD(0, IN_PAD_ANALOG_BASE));
    TEST_CHECK(x && x->value >= -1.0f && x->value < 0.0f);

    IN_TouchReset();
    drain(&events);
    for (uint32_t i = 0; i < MOTECH_TOUCH_BUTTONS; ++i) {
        const MoTechInputEvent *up = find(&events, MOTECH_INPUT_BUTTON, IN_CODE_PAD(0, i));
        TEST_CHECK(up && up->value == 0.0f);
    }
    x = find(&events, MOTECH_INPUT_AXIS, IN_CODE_PAD(0, IN_PAD_ANALOG_BASE));
    TEST_CHECK(x && x->value == 0.0f);
    IN_TouchReset();
    drain(&events);
    TEST_CHECK(events.count == 0);
}

/**
 * A look drag and a mouse drag cover the same distance at any rate.
 */
static void rates(void) {
    static const int hz[] = {1, 37, 984};
    const float width = 419.0f;
    TEST_CHECK(IN_TouchSurface(width, 1999.0f) == MOTECH_OK);
    const IN_MouseTune tune = {.vertical_ratio = 100};
    for (size_t r = 0; r < sizeof hz / sizeof *hz; ++r) {
        Drained events;
        float touched = 0.0f;
        double turned = 0.0;
        TEST_CHECK(IN_TouchFinger(9, 0.1f, 0.1f, true) == MOTECH_OK);
        for (int i = 1; i <= hz[r]; ++i) {
            TEST_CHECK(IN_TouchFinger(9, 0.1f + 0.5f * (float)i / (float)hz[r], 0.1f, true) ==
                       MOTECH_OK);
            drain(&events);
            const MoTechInputEvent *look = find(&events, MOTECH_INPUT_MOTION, 0);
            TEST_CHECK(look != nullptr);
            touched += look->dx;
            turned +=
                IN_MouseUnits(&tune, IN_RANGE_MOUSE_SENSITIVITY_SCALE, false, 500.0 / hz[r], 0.0).x;
        }
        TEST_CHECK(IN_TouchFinger(9, 0.6f, 0.1f, false) == MOTECH_OK);
        TEST_CHECK(fabsf(touched - 0.5f * width) < 0.1f && fabs(turned - 500.0) < 1e-6);
    }
}

/**
 * Mouse counts that are not finite or overflow turn nothing, and a sensitivity out of range is
 * clamped.
 */
static void hostile_mouse(void) {
    const IN_MouseTune tune = {.vertical_ratio = 200};
    static const double bad[] = {NAN, INFINITY, -INFINITY, 1e308};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        const NativeMouseLook a = IN_MouseUnits(&tune, INT_MAX, false, bad[i], 1.0);
        const NativeMouseLook b = IN_MouseUnits(&tune, INT_MAX, true, 1.0, bad[i]);
        TEST_CHECK(a.x == 0.0 && a.y == 0.0 && b.x == 0.0 && b.y == 0.0);
    }
    TEST_CHECK(IN_MouseSensitivityScale(INT_MIN) ==
               IN_MouseSensitivityScale(IN_RANGE_MOUSE_SENSITIVITY_MIN));
    TEST_CHECK(IN_MouseSensitivityScale(INT_MAX) ==
               IN_MouseSensitivityScale(IN_RANGE_MOUSE_SENSITIVITY_MAX));
    TEST_CHECK(IN_MouseUnits(nullptr, 10, false, 5.0, 5.0).x == 0.0);
    const NativeMouseLook back = IN_MouseUnits(&tune, 10, true, -3.0, -4.0);
    TEST_CHECK(back.x == -3.0 && back.y == 8.0);
}

/**
 * Raw axis values at the ends of int16 stay inside one through both dead zone shapes.
 */
static void saturated_sticks(void) {
    const float low = (float)INT16_MIN / 32767.0f;
    const float high = (float)INT16_MAX / 32767.0f;
    const float dead = IN_PadprocDeadFraction(IN_RANGE_DEAD_ZONE_MAX);
    const float outer = (float)IN_RANGE_OUTER_DEAD_ZONE_MAX / 100.0f;
    for (int curve = IN_PAD_CURVE_LINEAR; curve <= IN_PAD_CURVE_DYNAMIC; ++curve) {
        const IN_PadVec radial = IN_PadprocStick(low, low, dead, outer, IN_PAD_SHAPE_RADIAL, curve);
        TEST_CHECK(radial.x < 0.0f && radial.y < 0.0f &&
                   fabsf(hypotf(radial.x, radial.y) - 1.0f) < 1e-5f);
        const IN_PadVec axial = IN_PadprocStick(low, high, dead, outer, IN_PAD_SHAPE_AXIAL, curve);
        TEST_CHECK(axial.x == -1.0f && axial.y == 1.0f);
        const IN_PadVec rest = IN_PadprocStick(dead, -dead, dead, outer, IN_PAD_SHAPE_AXIAL, curve);
        TEST_CHECK(rest.x == 0.0f && rest.y == 0.0f);
    }
    IN_PadTuning tuning = IN_PadprocDefaults();
    tuning.move_sensitivity = IN_RANGE_SENSITIVITY_MAX;
    const IN_PadVec moved = IN_PadprocMove(&tuning, low, high);
    TEST_CHECK(hypotf(moved.x, moved.y) <= 1.0f + 1e-5f);
}

/**
 * Sends one axis event of a faked pad.
 * @param id Joystick id.
 * @param axis SDL axis number.
 * @param value Raw value.
 */
static void axis_event(SDL_JoystickID id, uint8_t axis, int16_t value) {
    SDL_Event event = {0};
    event.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    event.gaxis.which = id;
    event.gaxis.axis = axis;
    event.gaxis.value = value;
    IN_SdlEvent(&event);
}

/**
 * Sends a pad arrival or removal.
 * @param type SDL_EVENT_GAMEPAD_ADDED or SDL_EVENT_GAMEPAD_REMOVED.
 * @param id Joystick id.
 */
static void device_event(uint32_t type, SDL_JoystickID id) {
    SDL_Event event = {0};
    event.type = type;
    event.gdevice.which = id;
    IN_SdlEvent(&event);
}

/**
 * Eight pads take the eight seats. Axes at the ends of int16 give exactly minus one and one and press
 * their half axis, stray axes, buttons and ids queue nothing, and a removal releases what the pad
 * held.
 */
static void pad_events(void) {
    Drained events;
    for (SDL_JoystickID id = 1; id <= FAKE_PADS; ++id)
        device_event(SDL_EVENT_GAMEPAD_ADDED, id);
    device_event(SDL_EVENT_GAMEPAD_ADDED, 1);
    TEST_CHECK(opened == FAKE_PADS && closed == 0); /* the pad past the last seat is open for the menus */
    drain(&events);

    const uint32_t analog = IN_CODE_PAD(0, IN_PAD_ANALOG_BASE + SDL_GAMEPAD_AXIS_LEFTX);
    axis_event(1, SDL_GAMEPAD_AXIS_LEFTX, INT16_MIN);
    drain(&events);
    const MoTechInputEvent *value = find(&events, MOTECH_INPUT_AXIS, analog);
    const MoTechInputEvent *half = find(&events, MOTECH_INPUT_BUTTON, IN_CODE_PAD(0, 16));
    TEST_CHECK(value && value->value == -1.0f && half && half->value == 1.0f);
    axis_event(1, SDL_GAMEPAD_AXIS_LEFTX, INT16_MAX);
    drain(&events);
    value = find(&events, MOTECH_INPUT_AXIS, analog);
    half = find(&events, MOTECH_INPUT_BUTTON, IN_CODE_PAD(0, 16));
    TEST_CHECK(value && value->value == 1.0f && half && half->value == 0.0f);
    half = find(&events, MOTECH_INPUT_BUTTON, IN_CODE_PAD(0, 17));
    TEST_CHECK(half && half->value == 1.0f);

    const uint32_t trigger = IN_CODE_PAD(0, 24);
    axis_event(1, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, INT16_MAX);
    drain(&events);
    half = find(&events, MOTECH_INPUT_BUTTON, trigger);
    TEST_CHECK(half && half->value == 1.0f);
    axis_event(1, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, INT16_MIN);
    drain(&events);
    half = find(&events, MOTECH_INPUT_BUTTON, trigger);
    TEST_CHECK(half && half->value == 0.0f);

    axis_event(1, SDL_GAMEPAD_AXIS_COUNT, INT16_MAX);
    axis_event(1, UINT8_MAX, INT16_MIN);
    axis_event(99, SDL_GAMEPAD_AXIS_LEFTX, INT16_MIN);
    SDL_Event button = {0};
    button.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    button.gbutton.which = 1;
    button.gbutton.button = UINT8_MAX;
    button.gbutton.down = true;
    IN_SdlEvent(&button);
    drain(&events);
    TEST_CHECK(events.count == 0);

    device_event(SDL_EVENT_GAMEPAD_REMOVED, 99);
    device_event(SDL_EVENT_GAMEPAD_REMOVED, 1);
    drain(&events);
    TEST_CHECK(closed == 1);
    half = find(&events, MOTECH_INPUT_BUTTON, IN_CODE_PAD(0, 17));
    value = find(&events, MOTECH_INPUT_AXIS, analog);
    TEST_CHECK(half && half->value == 0.0f && value && value->value == 0.0f);
    for (SDL_JoystickID id = 2; id <= IN_PLAYERS; ++id)
        device_event(SDL_EVENT_GAMEPAD_REMOVED, id);
    drain(&events);
    TEST_CHECK(closed == IN_PLAYERS);
    device_event(SDL_EVENT_GAMEPAD_REMOVED, FAKE_PADS);
    TEST_CHECK(closed == FAKE_PADS);
}

/**
 * Seats out of range change nothing, a rebind takes the layout of the new pad and an unbind goes
 * back to the keyboard.
 */
static void seat_boundaries(void) {
    SDL_Gamepad *pad = (SDL_Gamepad *)(void *)&fake_pads[0];
    static const int bad[] = {INT_MIN, -1, IN_PLAYERS, INT_MAX};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        uint16_t motor = 7;
        MoTechSeatTuning tuning;
        TEST_CHECK(IN_SeatBind(bad[i], pad) == MOTECH_ERR_INVALID);
        IN_SeatUnbind(bad[i]);
        IN_SeatInputKeyboard(bad[i]);
        IN_SeatInputPad(bad[i]);
        TEST_CHECK(IN_SeatFamily(bad[i]) == MOTECH_PROMPT_FAMILY_COUNT);
        TEST_CHECK(IN_SeatPadFamily(bad[i]) == MOTECH_PROMPT_FAMILY_COUNT);
        TEST_CHECK(IN_SeatFamilySet(bad[i], MOTECH_PROMPT_XBOX) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_SeatLayout(bad[i]) == MOTECH_SEAT_SOUTH_CONFIRM);
        TEST_CHECK(IN_SeatTuningRead(bad[i], &tuning) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_SeatMotor(bad[i], 1.0f, &motor) == MOTECH_ERR_INVALID && motor == 7);
        TEST_CHECK(!IN_SeatTriggerDown(bad[i], 1.0f, true));
    }
    TEST_CHECK(IN_SeatBind(3, nullptr) == MOTECH_ERR_INVALID &&
               IN_SeatTuningRead(3, nullptr) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_SeatFamilySet(3, MOTECH_PROMPT_FAMILY_COUNT) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_SeatFamilySet(3, (MoTechPromptFamily)-1) == MOTECH_ERR_INVALID);

    fake_type = SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO;
    TEST_CHECK(IN_SeatBind(3, pad) == MOTECH_OK && IN_SeatLayout(3) == MOTECH_SEAT_EAST_CONFIRM);
    TEST_CHECK(IN_SeatMenuIndex(IN_SeatLayout(3), 0) == 1 &&
               IN_SeatMenuIndex(IN_SeatLayout(3), 1) == 0);
    MoTechCvarRegistry *registry = motech_engine_cvars(InTest_Engine());
    TEST_CHECK(motech_cvar_set(registry, IN_TuneName(3, IN_TUNE_CONFIRM_BUTTON), "1") == MOTECH_OK);
    IN_SeatUnbind(3);
    TEST_CHECK(IN_SeatBind(3, pad) == MOTECH_OK && IN_SeatLayout(3) == MOTECH_SEAT_SOUTH_CONFIRM);
    TEST_CHECK(motech_cvar_set(registry, IN_TuneName(3, IN_TUNE_CONFIRM_BUTTON), "0") == MOTECH_OK);
    fake_type = SDL_GAMEPAD_TYPE_PS5;
    TEST_CHECK(IN_SeatBind(3, pad) == MOTECH_OK && IN_SeatLayout(3) == MOTECH_SEAT_SOUTH_CONFIRM);
    TEST_CHECK(IN_SeatFamily(3) == MOTECH_PROMPT_PLAYSTATION);
    IN_SeatInputKeyboard(3);
    TEST_CHECK(IN_SeatFamily(3) == MOTECH_PROMPT_KEYBOARD &&
               IN_SeatPadFamily(3) == MOTECH_PROMPT_PLAYSTATION);
    IN_SeatInputPad(3);
    TEST_CHECK(IN_SeatFamily(3) == MOTECH_PROMPT_PLAYSTATION);
    IN_SeatUnbind(3);
    TEST_CHECK(IN_SeatFamily(3) == MOTECH_PROMPT_KEYBOARD &&
               IN_SeatPadFamily(3) == MOTECH_PROMPT_KEYBOARD);
    static const int keys[] = {INT_MIN, -1, 4, INT_MAX};
    for (size_t i = 0; i < sizeof keys / sizeof *keys; ++i)
        TEST_CHECK(IN_SeatMenuIndex(MOTECH_SEAT_EAST_CONFIRM, keys[i]) == keys[i]);

    uint16_t motor = 7;
    TEST_CHECK(IN_SeatMotor(0, NAN, &motor) == MOTECH_ERR_INVALID &&
               IN_SeatMotor(0, -0.1f, &motor) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_SeatMotor(0, 1.1f, &motor) == MOTECH_ERR_INVALID &&
               IN_SeatMotor(0, 1.0f, nullptr) == MOTECH_ERR_INVALID);
    TEST_CHECK(motor == 7 && IN_SeatMotor(0, 1.0f, &motor) == MOTECH_OK && motor == UINT16_MAX);
    TEST_CHECK(IN_SeatRumbleLevel(nullptr, 1.0f) == 0.0f);
}

/**
 * Scripted pads refuse players and sticks out of range and take every button bit, and truncated or
 * stray bind commands name nothing.
 */
static void scripts(void) {
    static const int players[] = {INT_MIN, -1, IN_PLAYERS, INT_MAX};
    for (size_t i = 0; i < sizeof players / sizeof *players; ++i)
        TEST_CHECK(IN_ScriptPad(players[i], 0, 0, 0) == MOTECH_ERR_INVALID &&
                   !IN_ScriptPresent(players[i]));
    static const int sticks[] = {INT_MIN, -IN_STICK_MAX - 1, IN_STICK_MAX + 1, INT_MAX};
    for (size_t i = 0; i < sizeof sticks / sizeof *sticks; ++i) {
        TEST_CHECK(IN_ScriptPad(1, 0, sticks[i], 0) == MOTECH_ERR_INVALID);
        TEST_CHECK(IN_ScriptPad(1, 0, 0, sticks[i]) == MOTECH_ERR_INVALID);
    }
    TEST_CHECK(!IN_ScriptPresent(1));
    Drained events;
    drain(&events);
    TEST_CHECK(IN_ScriptPad(1, UINT16_MAX, -IN_STICK_MAX, IN_STICK_MAX) == MOTECH_OK &&
               IN_ScriptPresent(1));
    drain(&events);
    TEST_CHECK(events.count ==
               16); /* fourteen buttons and two axes, the two unused bits make nothing */
    TEST_CHECK(IN_ScriptPad(1, 0, 0, 0) == MOTECH_OK);
    drain(&events);
    TEST_CHECK(events.count == 16);

    static const char *const lines[] = {
        "",          "+",           "a",      "-a",     "+p",    "+p1",       "+p1_",  "+p0_a",
        "+p9_a",     "+p1a",        "+p11_a", "+p1_a ", "+p1_A", "+p1_aa",    "+menu", "+menu_",
        "+menu_bac", "+menu_backx", "++a",    "+a;+b",  " +a",   "+p1_stick_"};
    int player = 77;
    int target = 77;
    for (size_t i = 0; i < sizeof lines / sizeof *lines; ++i)
        TEST_CHECK(!IN_CommandParse(lines[i], &player, &target));
    TEST_CHECK(!IN_CommandParse(nullptr, &player, &target) &&
               !IN_CommandParse("+a", nullptr, &target));
    TEST_CHECK(!IN_CommandParse("+a", &player, nullptr) && player == 77 && target == 77);
    char out[4] = {0};
    TEST_CHECK(!IN_TargetCommand(0, IN_ACT_A, out, sizeof out) &&
               !IN_TargetCommand(0, IN_ACT_A, out, 0));
    TEST_CHECK(!IN_TargetName(-1) && !IN_TargetName(IN_ACT_GAME_COUNT) &&
               !IN_MenuTargetName(IN_MENU_COUNT));
}

/**
 * The pad readers refuse bad players and null records before the plugin was built.
 */
static void pad_readers(void) {
    IN_PadFrame frame;
    TEST_CHECK(IN_PadRead(-1, &frame) == MOTECH_ERR_INVALID &&
               IN_PadRead(IN_PLAYERS, &frame) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_PadRead(0, nullptr) == MOTECH_ERR_INVALID &&
               IN_PadRead(0, &frame) == MOTECH_ERR_CONTRACT);
    TEST_CHECK(!IN_ActionDown(-1, IN_ACT_A) && !IN_ActionDown(0, -1) &&
               !IN_ActionDown(0, IN_ACT_BUTTON_COUNT));
    TEST_CHECK(IN_TakeWeaponInput(-1).held == 0 && IN_TakeWeaponInput(IN_PLAYERS).direct == 0);
    IN_PadReadAll(nullptr);
    IN_PadStatusAll(nullptr);
    IN_PadSnapshot(nullptr);
    IN_PadLatch(nullptr);
}

/**
 * Runs the tests.
 * @return Zero when every check held.
 */
int main(void) {
    TEST_CHECK(InTest_Engine() != nullptr);
    MoTechCvarRegistry *registry = motech_engine_cvars(InTest_Engine());
    TEST_CHECK(IN_TuneRegister(registry) == MOTECH_OK);
    TEST_CHECK(motech_cvar_set(registry, "in_touch", "1") == MOTECH_OK);
    TEST_CHECK(IN_TouchFinger(1, 0.5f, 0.5f, true) == MOTECH_ERR_INVALID); /* no surface yet */
    hostile_positions();
    saturation(1.0f, 1.0f);
    saturation(1337.0f, 777.0f);
    saturation(419.0f, 1999.0f);
    rates();
    hostile_mouse();
    saturated_sticks();
    pad_events();
    seat_boundaries();
    scripts();
    pad_readers();
    InTest_Destroy();
    puts("input_touch_mouse_and_pad_edges ok");
    return 0;
}
