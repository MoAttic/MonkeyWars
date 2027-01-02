/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Seat and rig determinism: the scripts of the input rig plug faked virtual pads of several makes,
 * their buttons and axes are routed to their seats, and the dead zones, curves and layouts of each
 * seat shape the pad read, over poisoned fresh processes and odd tick rates. */
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_scancode.h>
#include <SDL3/SDL_stdinc.h>
#include <string.h>
#include <unistd.h>

#include "../test_text.h"
#include "det_support.h"
#include "in_actions.h"
#include "in_pad.h"
#include "in_plugin.h"
#include "in_rig.h"
#include "in_sdl.h"
#include "in_seat.h"

enum { PADS = 8, FIRST_ID = 21, DURATION_MS = 600, SWEEP_STEP = 1024 };

/** One faked device, seen by the rig as a joystick and by the seats as a gamepad. SDL keeps both
 * types opaque. */
struct SDL_Joystick {
    SDL_JoystickID id;
};
struct SDL_Gamepad {
    bool attached;
    char name[48];
    Uint16 vendor;
    Uint16 product;
};

static struct SDL_Joystick joysticks[PADS];
static struct SDL_Gamepad fakes[PADS];
static int attached_total;

/* The linker option --wrap sends each SDL call to the symbol in the quotes, so every fake takes
 * that symbol. */
SDL_InitFlags Fake_WasInit(SDL_InitFlags flags) __asm__("__wrap_SDL_WasInit");
SDL_JoystickID *Fake_GetGamepads(int *count) __asm__("__wrap_SDL_GetGamepads");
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
bool Fake_GamepadConnected(SDL_Gamepad *pad) __asm__("__wrap_SDL_GamepadConnected");
SDL_PropertiesID
Fake_GetGamepadProperties(SDL_Gamepad *pad) __asm__("__wrap_SDL_GetGamepadProperties");
SDL_JoystickID
Fake_Attach(const SDL_VirtualJoystickDesc *desc) __asm__("__wrap_SDL_AttachVirtualJoystick");
bool Fake_Detach(SDL_JoystickID id) __asm__("__wrap_SDL_DetachVirtualJoystick");
SDL_Joystick *Fake_OpenJoystick(SDL_JoystickID id) __asm__("__wrap_SDL_OpenJoystick");
void Fake_CloseJoystick(SDL_Joystick *joystick) __asm__("__wrap_SDL_CloseJoystick");
SDL_JoystickID Fake_GetJoystickID(SDL_Joystick *joystick) __asm__("__wrap_SDL_GetJoystickID");
bool Fake_SetButton(SDL_Joystick *joystick, int button,
                    bool down) __asm__("__wrap_SDL_SetJoystickVirtualButton");

/**
 * Sends a device event to the plugin, as the SDL pump would.
 * @param type SDL_EVENT_GAMEPAD_ADDED or SDL_EVENT_GAMEPAD_REMOVED.
 * @param id The device.
 */
static void device_event(Uint32 type, SDL_JoystickID id) {
    SDL_Event event = {0};
    event.gdevice.type = (SDL_EventType)type;
    event.gdevice.which = id;
    IN_SdlEvent(&event);
}

SDL_InitFlags Fake_WasInit(SDL_InitFlags flags) {
    return flags & SDL_INIT_GAMEPAD;
}

SDL_JoystickID *Fake_GetGamepads(int *count) {
    SDL_JoystickID *ids = SDL_calloc(PADS + 1, sizeof *ids);
    TEST_CHECK(ids != nullptr);
    int found = 0;
    for (int i = 0; i < PADS; ++i)
        if (fakes[i].attached)
            ids[found++] = (SDL_JoystickID)(FIRST_ID + i);
    *count = found;
    return ids;
}

SDL_Gamepad *Fake_OpenGamepad(SDL_JoystickID id) {
    TEST_CHECK(id >= FIRST_ID && id < FIRST_ID + PADS);
    return &fakes[id - FIRST_ID];
}

void Fake_CloseGamepad(SDL_Gamepad *pad) {
    TEST_CHECK(pad != nullptr);
}

bool Fake_SetGamepadPlayerIndex(SDL_Gamepad *pad, int player) {
    return pad != nullptr && player >= 0;
}

const char *Fake_GetGamepadName(SDL_Gamepad *pad) {
    return pad->name;
}

SDL_GamepadType Fake_GetGamepadType(SDL_Gamepad *pad) {
    switch (pad->vendor) {
    case 0x045e:
        return SDL_GAMEPAD_TYPE_XBOX360;
    case 0x054c:
        return SDL_GAMEPAD_TYPE_PS5;
    case 0x057e:
        return SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO;
    default:
        return SDL_GAMEPAD_TYPE_STANDARD;
    }
}

Uint16 Fake_GetGamepadVendor(SDL_Gamepad *pad) {
    return pad->vendor;
}

Uint16 Fake_GetGamepadProduct(SDL_Gamepad *pad) {
    return pad->product;
}

SDL_GamepadButtonLabel Fake_GetGamepadButtonLabel(SDL_Gamepad *pad, SDL_GamepadButton button) {
    TEST_CHECK(button == SDL_GAMEPAD_BUTTON_EAST);
    return pad->vendor == 0x057e ? SDL_GAMEPAD_BUTTON_LABEL_A : SDL_GAMEPAD_BUTTON_LABEL_B;
}

bool Fake_GamepadConnected(SDL_Gamepad *pad) {
    return pad->attached;
}

SDL_PropertiesID Fake_GetGamepadProperties(SDL_Gamepad *pad) {
    (void)pad;
    return 0;
}

SDL_JoystickID Fake_Attach(const SDL_VirtualJoystickDesc *desc) {
    TEST_CHECK(attached_total < PADS);
    const int at = attached_total++;
    fakes[at] = (struct SDL_Gamepad){
        .attached = true, .vendor = desc->vendor_id, .product = desc->product_id};
    Test_Text(fakes[at].name, sizeof fakes[at].name, "%s", desc->name);
    const SDL_JoystickID id = (SDL_JoystickID)(FIRST_ID + at);
    device_event(SDL_EVENT_GAMEPAD_ADDED, id);
    return id;
}

bool Fake_Detach(SDL_JoystickID id) {
    TEST_CHECK(id >= FIRST_ID && id < FIRST_ID + PADS);
    if (!fakes[id - FIRST_ID].attached)
        return false; /* the timeline pulled this pad before the rig stops */
    fakes[id - FIRST_ID].attached = false;
    device_event(SDL_EVENT_GAMEPAD_REMOVED, id);
    return true;
}

SDL_Joystick *Fake_OpenJoystick(SDL_JoystickID id) {
    TEST_CHECK(id >= FIRST_ID && id < FIRST_ID + PADS);
    joysticks[id - FIRST_ID].id = id;
    return &joysticks[id - FIRST_ID];
}

void Fake_CloseJoystick(SDL_Joystick *joystick) {
    TEST_CHECK(joystick != nullptr);
}

SDL_JoystickID Fake_GetJoystickID(SDL_Joystick *joystick) {
    return joystick->id;
}

bool Fake_SetButton(SDL_Joystick *joystick, int button, bool down) {
    SDL_Event event = {0};
    event.gbutton.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
    event.gbutton.which = joystick->id;
    event.gbutton.button = (Uint8)button;
    event.gbutton.down = down;
    IN_SdlEvent(&event);
    return true;
}

/**
 * Moves an axis of the pad a player holds, found by the order the pads were plugged in.
 * @param pad Number of the faked device.
 * @param axis SDL axis number.
 * @param value Raw value.
 */
static void move_axis(int pad, int axis, int value) {
    SDL_Event event = {0};
    event.gaxis.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    event.gaxis.which = (SDL_JoystickID)(FIRST_ID + pad);
    event.gaxis.axis = (Uint8)axis;
    event.gaxis.value = (Sint16)value;
    IN_SdlEvent(&event);
}

/**
 * Loads a pad script and a key script into the rig through files that are removed again.
 * @param pads Pad script text.
 * @param keys Key script text.
 * @return What IN_RigLoad returned.
 */
static int load_rig(const char *pads, const char *keys) {
    const char *texts[2] = {pads, keys};
    char paths[2][32] = {"/tmp/in_det_pad.XXXXXX", "/tmp/in_det_key.XXXXXX"};
    for (int i = 0; i < 2; ++i) {
        const int fd = mkstemp(paths[i]);
        TEST_CHECK(fd >= 0);
        const size_t size = strlen(texts[i]);
        TEST_CHECK(write(fd, texts[i], size) == (ssize_t)size && close(fd) == 0);
    }
    const int status = IN_RigLoad(paths[0], paths[1]);
    TEST_CHECK(unlink(paths[0]) == 0 && unlink(paths[1]) == 0);
    return status;
}

/**
 * Polls frames until the rig has run the lines of the next frames.
 * @param hash The digest.
 * @param count Number of frames.
 */
static void frames(DetHash *hash, unsigned count) {
    for (unsigned i = 0; i < count; ++i)
        (void)Det_Frame(hash);
}

/**
 * Reads the pad of a player.
 * @param player Zero based player.
 * @return The frame.
 */
static IN_PadFrame read_pad(int player) {
    IN_PadFrame frame;
    TEST_CHECK(IN_PadRead(player, &frame) == MOTECH_OK);
    return frame;
}

/**
 * Sweeps the move stick of one seat from one end to the other and back to rest.
 * @param hash The digest.
 * @param player Player and faked device.
 * @param dead_raw Largest raw travel that must read as rest, on either side.
 */
static void sweep(DetHash *hash, int player, int dead_raw) {
    int8_t last = -IN_STICK_MAX;
    for (int raw = -32768; raw <= 32767 + SWEEP_STEP; raw += SWEEP_STEP) {
        const int value = raw > 32767 ? 32767 : raw;
        move_axis(player, SDL_GAMEPAD_AXIS_LEFTX, value);
        (void)Det_Frame(hash);
        const IN_PadFrame frame = read_pad(player);
        TEST_CHECK(frame.stick_x >= last && frame.stick_x >= -IN_STICK_MAX &&
                   frame.stick_x <= IN_STICK_MAX);
        if (value >= -dead_raw && value <= dead_raw)
            TEST_CHECK(frame.stick_x == 0);
        TEST_CHECK(value != -32768 || frame.stick_x == -IN_STICK_MAX);
        TEST_CHECK(value != 32767 || frame.stick_x == IN_STICK_MAX);
        last = frame.stick_x;
        Det_U64(hash, (uint8_t)frame.stick_x);
    }
    for (int x = -32768; x <= 32767; x += 16384)
        for (int y = -32768; y <= 32767; y += 16384) {
            move_axis(player, SDL_GAMEPAD_AXIS_LEFTX, x);
            move_axis(player, SDL_GAMEPAD_AXIS_LEFTY, y);
            (void)Det_Frame(hash);
            const IN_PadFrame frame = read_pad(player);
            /* The axial shape of the third seat works on each axis alone, so it reaches corners. */
            TEST_CHECK(player == 2 ||
                       frame.stick_x * frame.stick_x + frame.stick_y * frame.stick_y <=
                           (IN_STICK_MAX + 1) * (IN_STICK_MAX + 1));
            Det_U64(hash, (uint8_t)frame.stick_x);
            Det_U64(hash, (uint8_t)frame.stick_y);
        }
    move_axis(player, SDL_GAMEPAD_AXIS_LEFTX, 0);
    move_axis(player, SDL_GAMEPAD_AXIS_LEFTY, 0);
    (void)Det_Frame(hash);
}

/**
 * The rig refuses bad lines, plugs one pad per player and types keys.
 * @param hash The digest.
 * @param run The run.
 */
static void plug_in(DetHash *hash, const DetRun *run) {
    const char *third = run->variant == 1 ? "1 3 plug xbox\n" : "1 3 plug switch\n";
    char script[256];
    Test_Text(script, sizeof script, "# pads\n\n1 1 plug xbox\n1 2 plug ps5\n%s1 4 plug\n1 5 plug xbox\n1 6 plug ps5\n1 7 plug switch\n1 8 plug\n", third);
    char keys[64];
    Test_Text(keys, sizeof keys, "2 %d 1\n4 %d 0\n", SDL_SCANCODE_W, SDL_SCANCODE_W);
    TEST_CHECK(load_rig(script, keys) == MOTECH_OK);
    frames(hash, 2);
    TEST_CHECK(read_pad(0).stick_y == IN_STICK_MAX);
    frames(hash, 2);
    TEST_CHECK(read_pad(0).stick_y == 0);
    for (int player = 0; player < IN_PLAYERS; ++player) {
        TEST_CHECK(IN_SdlPadConnected(player) && read_pad(player).connected);
        Det_Text(hash, IN_SdlPadName(player));
        Det_U64(hash, (uint64_t)IN_SeatFamily(player));
        Det_U64(hash, (uint64_t)IN_SeatLayout(player));
    }
    TEST_CHECK(
        load_rig("1 9 a down\n1 1 nothing down\n1 1 a sideways\n-1 1 a down\n1 1 unplug now\n",
                 "1 0 1\n1 4 2\nword\n") == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_RigLoad("/nonexistent/pads", nullptr) == MOTECH_ERR_IO);
}

/**
 * The button of one pad reaches its own seat only, on the face its make confirms with.
 * @param hash The digest.
 */
static void buttons_route(DetHash *hash) {
    for (int player = 0; player < IN_PLAYERS; ++player) {
        const bool east = IN_SeatLayout(player) == MOTECH_SEAT_EAST_CONFIRM;
        (void)Fake_SetButton(&joysticks[player],
                             east ? SDL_GAMEPAD_BUTTON_EAST : SDL_GAMEPAD_BUTTON_SOUTH, true);
        (void)Det_Frame(hash);
        for (int other = 0; other < IN_PLAYERS; ++other) {
            TEST_CHECK(((IN_MenuHeld(other) & (1u << (unsigned)IN_MENU_CONFIRM)) != 0u) == (other == player));
            TEST_CHECK(IN_ActionDown(other, east ? IN_ACT_DRIGHT : IN_ACT_R) == (other == player));
        }
        Det_Pads(hash, 0);
        (void)Fake_SetButton(&joysticks[player],
                             east ? SDL_GAMEPAD_BUTTON_EAST : SDL_GAMEPAD_BUTTON_SOUTH, false);
        (void)Det_Frame(hash);
        TEST_CHECK((IN_MenuHeld(player) & (1u << (unsigned)IN_MENU_CONFIRM)) == 0u);
        Det_Pads(hash, 0);
    }
}

/**
 * Each seat shapes its stick by its own rows. Variant 2 widens the dead zone of the second seat.
 * @param hash The digest.
 * @param run The run.
 */
static void curves(DetHash *hash, const DetRun *run) {
    Det_Cvar("in_pad2MoveDeadZone", run->variant == 2 ? "40" : "10");
    Det_Cvar("in_pad3DeadZoneShape", "1");
    Det_Cvar("in_pad3OuterDeadZone", "20");
    Det_Cvar("in_pad4MoveSensitivity", "32");
    /* The factory dead zone is 8000 raw units, and the others follow the same line. */
    sweep(hash, 0, 8000);
    sweep(hash, 1, run->variant == 2 ? 13000 : 3000);
    sweep(hash, 2, 8000);
    sweep(hash, 3, 8000);

    move_axis(0, SDL_GAMEPAD_AXIS_LEFTX, 32767);
    (void)Det_Frame(hash);
    Det_Cvar("in_pad1MoveInvertX", "1");
    TEST_CHECK(read_pad(0).stick_x == -IN_STICK_MAX && read_pad(1).stick_x == 0);
    Det_Cvar("in_pad1MoveInvertX", "0");
    Det_Cvar("in_pad1StickLayout", "1");
    TEST_CHECK(read_pad(0).stick_x == 0);
    move_axis(0, SDL_GAMEPAD_AXIS_RIGHTY, -32768);
    (void)Det_Frame(hash);
    TEST_CHECK(read_pad(0).stick_y == IN_STICK_MAX);
    Det_Cvar("in_pad1StickLayout", "0");
    move_axis(0, SDL_GAMEPAD_AXIS_LEFTX, 0);
    move_axis(0, SDL_GAMEPAD_AXIS_RIGHTY, 0);
    (void)Det_Frame(hash);
}

/**
 * Buttons and sticks of four seats by time, then a pad pulled with its button and stick held.
 * @param hash The digest.
 * @param run The run.
 */
static void timeline(DetHash *hash, const DetRun *run) {
    const DetStep steps[] = {
        {20, 0, 0, SDL_GAMEPAD_BUTTON_WEST},
        {40, 0, 1, SDL_GAMEPAD_BUTTON_START},
        {60, 1, 2, 30000},
        {80, 0, 3, SDL_GAMEPAD_BUTTON_DPAD_UP},
        {150, 2, 0, SDL_GAMEPAD_BUTTON_WEST},
        {200, 1, 2, -20000},
        {260, 2, 1, SDL_GAMEPAD_BUTTON_START},
        {300, 1, 2, 0},
        {350, 0, 3, SDL_GAMEPAD_BUTTON_SOUTH},
        {360, 1, 3, 32767},
        {450, 3, 3, 0},
    };
    size_t next = 0;
    for (unsigned frame = 0; frame < Det_Frames(run->hz, DURATION_MS); ++frame) {
        const DetStep *step;
        while ((step = Det_Due(steps, sizeof steps / sizeof steps[0], &next, run->hz, frame)) !=
               nullptr) {
            if (step->kind == 1)
                move_axis(step->a, SDL_GAMEPAD_AXIS_LEFTX, step->b);
            else if (step->kind == 3)
                TEST_CHECK(Fake_Detach((SDL_JoystickID)(FIRST_ID + step->a)));
            else
                (void)Fake_SetButton(&joysticks[step->a], step->b, step->kind == 0);
        }
        (void)Det_Frame(hash);
        Det_Pads(hash, run->poison);
    }
    TEST_CHECK(next == sizeof steps / sizeof steps[0]);
    const IN_PadFrame gone = read_pad(3);
    TEST_CHECK(!IN_SdlPadConnected(3) && !gone.connected && gone.buttons == 0 && gone.stick_x == 0);
}

/**
 * One fresh run.
 * @param run The run.
 * @return Its digests.
 */
static DetResult scenario(const DetRun *run) {
    DetHash trace = Det_Start();
    DetHash state = Det_Start();
    Det_PluginStart();
    plug_in(&trace, run);
    buttons_route(&trace);
    curves(&trace, run);
    timeline(&trace, run);
    Det_Pads(&state, run->poison);
    TEST_CHECK(IN_SdlDropped() == 0);
    Det_PluginStop();
    return (DetResult){trace.value, state.value};
}

const DetSuite det_suite = {scenario, 3};
