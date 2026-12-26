/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Stress of the input test rig: hostile script lines, table capacity, load and stop cycles,
 * several virtual pads at odd tick rates, rapid button and axis transitions and the key script.
 */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "debug/dbg_switches.h"
#include "in_actions.h"
#include "in_keymap.h"
#include "in_rig.h"
#include "in_sdl.h"
#include "in_test_support.h"
#include "in_tune.h"
#include "../test_text.h"

enum { BUTTONS = 15, DRAIN_MAX = 1023, PAD_LINES = 512, KEY_LINES = 64 };

static const char *const pad_path = "input_stress_rig_pad.txt";
static const char *const key_path = "input_stress_rig_key.txt";

/* The script names of the buttons, in the order of the pad key numbers the plugin gives them. */
static const char *const buttons[BUTTONS] = {"a",
                                             "b",
                                             "x",
                                             "y",
                                             "back",
                                             "start",
                                             "leftstick",
                                             "rightstick",
                                             "leftshoulder",
                                             "rightshoulder",
                                             "dpup",
                                             "dpdown",
                                             "dpleft",
                                             "dpright",
                                             "guide"};

typedef struct Drained {
    MoTechInputEvent items[DRAIN_MAX];
    size_t count;
} Drained;

static Drained seen;

/**
 * Replaces a script file.
 * @param path File to write.
 * @param text Bytes.
 * @param size Number of bytes.
 */
static void write_file(const char *path, const char *text, size_t size) {
    FILE *f = fopen(path, "wb");
    TEST_CHECK(f);
    TEST_CHECK(fwrite(text, 1, size, f) == size);
    TEST_CHECK(fclose(f) == 0);
}

/**
 * Loads one pad script given as text.
 * @param text The script.
 * @return The status of the load.
 */
static int load_pad(const char *text) {
    write_file(pad_path, text, strlen(text));
    return IN_RigLoad(pad_path, nullptr);
}

/**
 * Loads one key script given as text.
 * @param text The script.
 * @return The status of the load.
 */
static int load_key(const char *text) {
    write_file(key_path, text, strlen(text));
    return IN_RigLoad(nullptr, key_path);
}

/**
 * Moves every SDL event into the plugin ring and takes the ring into seen.
 */
static void pump(void) {
    SDL_Event event;
    SDL_UpdateJoysticks();
    while (SDL_PollEvent(&event))
        IN_SdlEvent(&event);
    seen.count = 0;
    while (seen.count < DRAIN_MAX && IN_SdlPop(&seen.items[seen.count]))
        ++seen.count;
}

/**
 * Counts the drained events of one code with one value.
 * @param code Event code.
 * @param value Value to match.
 * @return The number of events.
 */
static int count_of(uint32_t code, float value) {
    int n = 0;
    for (size_t i = 0; i < seen.count; ++i)
        n += seen.items[i].code == code && seen.items[i].value == value;
    return n;
}

/**
 * Counts the attached gamepads.
 * @return The number SDL lists.
 */
static int attached(void) {
    int count = -1;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    TEST_CHECK(ids);
    SDL_free(ids);
    return count;
}

/**
 * Every malformed line is refused alone, and comments, blank lines and CR LF endings are taken.
 */
static void hostile_lines(void) {
    static const char *const bad_pad[] = {"1",
                                          "1 1",
                                          "1 1 a",
                                          "-1 1 a down",
                                          "1 0 a down",
                                          "1 5 a down",
                                          "1 1 a held",
                                          "1 1 nope up",
                                          "1 1 a down now",
                                          "1 1 unplug now",
                                          "x 1 a down",
                                          "1x 1 a down",
                                          "1 y a down",
                                          "1 1 plug ps5 again",
                                          "99999999999999999999 1 a down",
                                          "1 -2147483649 a down"};
    static const char *const bad_key[] = {"1",     "1 4",    "1 0 1",   "1 -4 1", "1 512 1",
                                          "1 4 2", "1 4 -1", "1 4 1 1", "a 4 1"};
    for (size_t i = 0; i < sizeof bad_pad / sizeof *bad_pad; ++i)
        TEST_CHECK(load_pad(bad_pad[i]) == MOTECH_ERR_INVALID);
    for (size_t i = 0; i < sizeof bad_key / sizeof *bad_key; ++i)
        TEST_CHECK(load_key(bad_key[i]) == MOTECH_ERR_INVALID);
    char longest[4096];
    memset(longest, '1', sizeof longest - 1);
    longest[sizeof longest - 1] = '\0';
    TEST_CHECK(load_pad(longest) == MOTECH_ERR_INVALID && load_key(longest) == MOTECH_ERR_INVALID);
    static const char nul_line[] = "1 1 a\0 down\n";
    write_file(pad_path, nul_line, sizeof nul_line - 1);
    TEST_CHECK(IN_RigLoad(pad_path, nullptr) == MOTECH_ERR_INVALID);
    TEST_CHECK(load_pad("") == MOTECH_OK && load_key("\n\n  \t\n# note\n") == MOTECH_OK);
    TEST_CHECK(load_pad("# c\r\n\r\n  7\t1  a   down\r\n7 4 plug dualshock-nine") == MOTECH_OK);
    TEST_CHECK(IN_RigLoad(nullptr, nullptr) == MOTECH_OK);
    TEST_CHECK(IN_RigLoad("input_stress_rig_no_such_file", nullptr) == MOTECH_ERR_IO);
    TEST_CHECK(IN_RigLoad(nullptr, "input_stress_rig_no_such_file") == MOTECH_ERR_IO);
    /* The pad status wins over the key status. */
    write_file(key_path, "bad", 3);
    TEST_CHECK(IN_RigLoad("input_stress_rig_no_such_file", key_path) == MOTECH_ERR_IO);
    IN_RigStop();
}

/**
 * Both tables hold exactly their capacity, across loads, and a stop empties them.
 */
static void capacity_and_cycles(void) {
    static char pads[PAD_LINES * 24];
    static char keys[KEY_LINES * 16];
    size_t at = 0;
    for (int i = 0; i < PAD_LINES; ++i)
        at += (size_t)snprintf(pads + at, sizeof pads - at, "%d %d a down\n", 1000000 + i,
                               i % IN_PLAYERS + 1);
    size_t key_at = 0;
    for (int i = 0; i < KEY_LINES; ++i)
        key_at +=
            (size_t)snprintf(keys + key_at, sizeof keys - key_at, "%d 4 %d\n", 1000000 + i, i % 2);
    for (int cycle = 0; cycle < 8; ++cycle) {
        TEST_CHECK(load_pad(pads) == MOTECH_OK && load_key(keys) == MOTECH_OK);
        TEST_CHECK(load_pad("1 1 a down") == MOTECH_ERR_INVALID &&
                   load_key("1 4 1") == MOTECH_ERR_INVALID);
        IN_RigTick();
        IN_RigStop();
        IN_RigStop();
        TEST_CHECK(load_pad("1 1 a down") == MOTECH_OK && load_key("1 4 1") == MOTECH_OK);
        IN_RigStop();
    }
    IN_RigTick();
    pump();
    TEST_CHECK(seen.count == 0 && attached() == 0);
    IN_RigStop();
}

/**
 * Four pads plug, press, release and unplug on the exact frame the script names, at one tick rate.
 * @param hz Ticks per second.
 */
static void at_rate(long hz) {
    const long plug = 1;
    const long press = hz / 4 + 2;
    const long release = press + hz / 2 + 1;
    const long unplug = release + 1;
    static const char *const makes[IN_PLAYERS] = {"xbox", "ps5", "switch", "other"};
    char script[1024];
    size_t at = 0;
    for (int p = 1; p <= IN_PLAYERS; ++p)
        at += (size_t)snprintf(script + at, sizeof script - at, "%ld %d plug %s\n%ld %d plug\n",
                               plug, p, makes[p - 1], plug, p);
    for (int p = 1; p <= IN_PLAYERS; ++p)
        at += (size_t)snprintf(script + at, sizeof script - at, "%ld %d start down\n", press, p);
    for (int p = 1; p <= IN_PLAYERS; ++p)
        at += (size_t)snprintf(script + at, sizeof script - at, "%ld %d start up\n", release, p);
    for (int p = 1; p <= IN_PLAYERS; ++p)
        at += (size_t)snprintf(script + at, sizeof script - at, "%ld %d unplug\n%ld %d unplug\n",
                               unplug, p, unplug, p);
    TEST_CHECK(load_pad(script) == MOTECH_OK);
    for (long frame = 1; frame <= unplug + 1; ++frame) {
        IN_RigTick();
        /* The quiet frames between two marks need no event pass: an early event shows up at the
         * next mark. */
        if (frame != plug && frame != press - 1 && frame != press && frame != release - 1 &&
            frame != release && frame != unplug)
            continue;
        pump();
        for (int p = 0; p < IN_PLAYERS; ++p) {
            const uint32_t start = IN_CODE_PAD(p, 5);
            TEST_CHECK(count_of(start, 1.0f) == (frame == press));
            TEST_CHECK(count_of(start, 0.0f) == (frame == release));
        }
        TEST_CHECK(attached() == (frame >= unplug ? 0 : IN_PLAYERS));
        if (frame == plug)
            TEST_CHECK(IN_SdlPadConnected(0) && IN_SdlPadConnected(IN_PLAYERS - 1));
    }
    IN_RigStop();
    pump();
}

/**
 * Every button of four pads flips on consecutive frames and each edge arrives once. The guide
 * button, the last one, stays out: SDL itself holds back its release for a short time.
 */
static void rapid_buttons(void) {
    enum { ROUNDS = 2, RAPID = BUTTONS - 1 };
    static char script[16384];
    size_t at = 0;
    for (int p = 1; p <= IN_PLAYERS; ++p)
        at += (size_t)snprintf(script + at, sizeof script - at, "1 %d plug\n", p);
    long frame = 2;
    for (int round = 0; round < ROUNDS; ++round)
        for (int down = 1; down >= 0; --down, ++frame)
            for (int b = 0; b < RAPID; ++b)
                for (int p = 1; p <= IN_PLAYERS; ++p)
                    at += (size_t)snprintf(script + at, sizeof script - at, "%ld %d %s %s\n", frame,
                                           p, buttons[b], down ? "down" : "up");
    TEST_CHECK(load_pad(script) == MOTECH_OK);
    IN_RigTick();
    pump();
    for (long f = 2; f < frame; ++f) {
        IN_RigTick();
        pump();
        const float value = f % 2 == 0 ? 1.0f : 0.0f;
        for (int p = 0; p < IN_PLAYERS; ++p)
            for (int b = 0; b < RAPID; ++b)
                TEST_CHECK(count_of(IN_CODE_PAD(p, b), value) == 1 &&
                           count_of(IN_CODE_PAD(p, b), 1.0f - value) == 0);
    }
    TEST_CHECK(IN_SdlHeld(seen.items, DRAIN_MAX) == 0);
    IN_RigStop();
    pump();
}

/**
 * A stick of a rig pad swung between its ends gives analog values and half axis edges, and an
 * unplug releases what the pad still holds.
 */
static void axes_and_unplug(void) {
    TEST_CHECK(load_pad("1 1 plug\n2 1 a down\n4 1 unplug") == MOTECH_OK);
    IN_RigTick();
    pump();
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    TEST_CHECK(ids && count == 1);
    SDL_Joystick *stick = SDL_GetJoystickFromID(ids[0]);
    SDL_free(ids);
    TEST_CHECK(stick);
    const uint32_t analog = IN_CODE_PAD(0, IN_PAD_ANALOG_BASE);
    const uint32_t left = IN_CODE_PAD(0, 16), right = IN_CODE_PAD(0, 17);
    /* SDL reports the first movement of a new pad twice, so the counting starts after one swing. */
    TEST_CHECK(SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFTX, SDL_JOYSTICK_AXIS_MAX));
    pump();
    TEST_CHECK(SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFTX, 0));
    pump();
    for (int i = 0; i < 16; ++i) {
        TEST_CHECK(
            SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFTX, SDL_JOYSTICK_AXIS_MAX));
        pump();
        TEST_CHECK(count_of(analog, 1.0f) == 1 && count_of(right, 1.0f) == 1);
        TEST_CHECK(
            SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFTX, SDL_JOYSTICK_AXIS_MIN));
        pump();
        TEST_CHECK(count_of(analog, -1.0f) == 1 && count_of(right, 0.0f) == 1 &&
                   count_of(left, 1.0f) == 1);
        TEST_CHECK(SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFTX, 0));
        pump();
        TEST_CHECK(count_of(analog, 0.0f) == 1 && count_of(left, 0.0f) == 1);
    }
    TEST_CHECK(SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFTX, SDL_JOYSTICK_AXIS_MAX));
    IN_RigTick();
    pump();
    TEST_CHECK(count_of(IN_CODE_PAD(0, 0), 1.0f) == 1);
    IN_RigTick();
    pump();
    IN_RigTick();
    pump();
    TEST_CHECK(count_of(IN_CODE_PAD(0, 0), 0.0f) == 1 && count_of(right, 0.0f) == 1 &&
               count_of(analog, 0.0f) == 1);
    TEST_CHECK(!IN_SdlPadConnected(0) && IN_SdlHeld(seen.items, DRAIN_MAX) == 0);
    IN_RigStop();
    pump();
}

/**
 * The key script presses on its frame, skips a scancode without a name and loses a key to a full
 * ring without harm.
 */
static void key_script(void) {
    char script[256];
    Test_Text(script, sizeof script, "37 %d 1\n60 %d 1\n60 %d 0\n984 %d 0\n985 %d 1\n",
                   SDL_SCANCODE_A, SDL_SCANCODE_LGUI, SDL_SCANCODE_A, SDL_SCANCODE_A,
                   SDL_SCANCODE_A);
    TEST_CHECK(load_key(script) == MOTECH_OK);
    const uint32_t a = IN_KeymapKeyCode(SDL_SCANCODE_A);
    TEST_CHECK(a != 0 && IN_KeymapKeyCode(SDL_SCANCODE_LGUI) == 0);
    for (long frame = 1; frame <= 984; ++frame) {
        IN_RigTick();
        MoTechInputEvent event;
        int events = 0;
        while (IN_SdlPop(&event)) {
            TEST_CHECK(event.device == MOTECH_DEVICE_KEYBOARD && event.code == a);
            TEST_CHECK(event.value == (frame == 37 ? 1.0f : 0.0f));
            ++events;
        }
        TEST_CHECK(events == (frame == 37 || frame == 60 || frame == 984));
    }
    const MoTechInputEvent filler = {
        .type = MOTECH_INPUT_MOTION, .device = MOTECH_DEVICE_MOUSE, .dx = 1.0f};
    while (IN_SdlPush(&filler) == MOTECH_OK)
        ;
    const unsigned dropped = IN_SdlDropped();
    IN_RigTick();
    TEST_CHECK(IN_SdlDropped() == dropped + 1);
    TEST_CHECK(IN_SdlHeld(seen.items, DRAIN_MAX) == 0);
    pump();
    IN_RigStop();
}

/**
 * The environment attaches pads only while the debug switches are on, and never more than one per
 * player.
 */
static void start_from_environment(void) {
    TEST_CHECK(SDL_setenv_unsafe("RAGE_DEBUG_SWITCHES", "1", 1) == 0);
    static const char *const counts[] = {"999999999", "-1", "many", "2", "0"};
    static const int pads[] = {IN_PLAYERS, 0, 0, 2, 0};
    for (size_t i = 0; i < sizeof counts / sizeof *counts; ++i) {
        TEST_CHECK(SDL_setenv_unsafe("IN_VIRTUAL_PADS", counts[i], 1) == 0);
        IN_RigStart();
        IN_RigStart();
        pump();
        TEST_CHECK(attached() == (Dbg_SwitchesOn() ? pads[i] : 0));
        IN_RigStop();
        pump();
        TEST_CHECK(attached() == 0);
    }
}

/**
 * Runs the rig stress tests.
 * @return Zero when every check held.
 */
int main(void) {
    TEST_CHECK(SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0"));
    TEST_CHECK(SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1"));
    TEST_CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    TEST_CHECK(registry && IN_TuneRegister(registry) == MOTECH_OK && IN_KeymapInit() == MOTECH_OK);
    pump();
    TEST_CHECK(attached() == 0);

    hostile_lines();
    capacity_and_cycles();
    static const long rates[] = {1, 37, 60, 984};
    for (size_t i = 0; i < sizeof rates / sizeof *rates; ++i)
        at_rate(rates[i]);
    rapid_buttons();
    axes_and_unplug();
    key_script();
    start_from_environment();

    IN_SdlShutdown();
    motech_cvar_registry_destroy(registry);
    SDL_Quit();
    Test_Remove(pad_path);
    Test_Remove(key_path);
    puts("input_stress_rig ok");
    return 0;
}
