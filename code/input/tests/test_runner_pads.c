/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The gamepad rules of an automatic run over faked SDL pads: a real controller is never opened, at the scan, at hotplug or
 * from Controllers, no seat vibrates whatever the saved rows say, and a vibration test names one virtual pad. */
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_stdinc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_actions.h"
#include "in_runner.h"
#include "in_sdl.h"
#include "in_test_support.h"
#include "in_tune.h"
#include "motech/status.h"

/* Pad 0 is a real controller, the others are virtual pads of the Xbox, DualSense and DualSense make. */
enum { PADS = 4, FIRST_ID = 21, REAL = 0 };

/** One faked pad. SDL keeps the type opaque, so the test gives it its content. */
struct SDL_Gamepad {
    Uint16 vendor;
    Uint16 product;
    int opens;
    int opened_ever;
    int rumbles;
    Uint16 motor;
};

static SDL_Gamepad fakes[PADS] = {
    {.vendor = 0x045e, .product = 0x028e},
    {.vendor = 0x045e, .product = 0x028e},
    {.vendor = 0x054c, .product = 0x0ce6},
    {.vendor = 0x054c, .product = 0x0ce6},
};

/* The linker option --wrap sends each SDL call to the symbol in the quotes, so every fake takes that symbol. */
SDL_InitFlags Fake_WasInit(SDL_InitFlags flags) __asm__("__wrap_SDL_WasInit");
SDL_JoystickID *Fake_GetGamepads(int *count) __asm__("__wrap_SDL_GetGamepads");
bool Fake_IsJoystickVirtual(SDL_JoystickID id) __asm__("__wrap_SDL_IsJoystickVirtual");
SDL_Gamepad *Fake_OpenGamepad(SDL_JoystickID id) __asm__("__wrap_SDL_OpenGamepad");
void Fake_CloseGamepad(SDL_Gamepad *pad) __asm__("__wrap_SDL_CloseGamepad");
bool Fake_SetGamepadPlayerIndex(SDL_Gamepad *pad, int player) __asm__("__wrap_SDL_SetGamepadPlayerIndex");
const char *Fake_GetGamepadName(SDL_Gamepad *pad) __asm__("__wrap_SDL_GetGamepadName");
SDL_GamepadType Fake_GetGamepadType(SDL_Gamepad *pad) __asm__("__wrap_SDL_GetGamepadType");
Uint16 Fake_GetGamepadVendor(SDL_Gamepad *pad) __asm__("__wrap_SDL_GetGamepadVendor");
Uint16 Fake_GetGamepadProduct(SDL_Gamepad *pad) __asm__("__wrap_SDL_GetGamepadProduct");
SDL_GamepadButtonLabel Fake_GetGamepadButtonLabel(SDL_Gamepad *pad, SDL_GamepadButton button)
    __asm__("__wrap_SDL_GetGamepadButtonLabel");
bool Fake_GamepadConnected(SDL_Gamepad *pad) __asm__("__wrap_SDL_GamepadConnected");
SDL_PropertiesID Fake_GetGamepadProperties(SDL_Gamepad *pad) __asm__("__wrap_SDL_GetGamepadProperties");
bool Fake_GetBooleanProperty(SDL_PropertiesID props, const char *name, bool fallback) __asm__("__wrap_SDL_GetBooleanProperty");
bool Fake_RumbleGamepad(SDL_Gamepad *pad, Uint16 low, Uint16 high, Uint32 ms) __asm__("__wrap_SDL_RumbleGamepad");

/**
 * The faked gamepad subsystem runs.
 * @param flags Subsystems asked for.
 * @return The same flags.
 */
SDL_InitFlags Fake_WasInit(SDL_InitFlags flags)
{
    return flags;
}

/**
 * Lists the faked pads.
 * @param count Receives the number of pads.
 * @return The ids with a 0 after the last, which the caller frees with SDL_free.
 */
SDL_JoystickID *Fake_GetGamepads(int *count)
{
    SDL_JoystickID *ids = SDL_calloc(PADS + 1, sizeof *ids);
    TEST_CHECK(ids != nullptr);
    for (int i = 0; i < PADS; ++i)
        ids[i] = (SDL_JoystickID)(FIRST_ID + i);
    *count = PADS;
    return ids;
}

/**
 * Tells a virtual pad from the real one.
 * @param id Id of the pad.
 * @return True for every pad but the real one.
 */
bool Fake_IsJoystickVirtual(SDL_JoystickID id)
{
    return id != FIRST_ID + REAL;
}

/**
 * Opens a faked pad and remembers it was opened.
 * @param id Id of the pad.
 * @return The pad.
 */
SDL_Gamepad *Fake_OpenGamepad(SDL_JoystickID id)
{
    TEST_CHECK(id >= FIRST_ID && id < FIRST_ID + PADS);
    SDL_Gamepad *pad = &fakes[id - FIRST_ID];
    ++pad->opens;
    ++pad->opened_ever;
    return pad;
}

/**
 * Closes a faked pad, which must be open.
 * @param pad The pad.
 */
void Fake_CloseGamepad(SDL_Gamepad *pad)
{
    TEST_CHECK(pad != nullptr && pad->opens > 0);
    --pad->opens;
}

/**
 * Takes the player lights.
 * @param pad Unused.
 * @param player Unused.
 * @return True.
 */
bool Fake_SetGamepadPlayerIndex(SDL_Gamepad *pad, int player)
{
    (void)pad;
    (void)player;
    return true;
}

/**
 * Names a faked pad.
 * @param pad Unused.
 * @return One name for all.
 */
const char *Fake_GetGamepadName(SDL_Gamepad *pad)
{
    (void)pad;
    return "faked pad";
}

/**
 * Gives the type of a faked pad.
 * @param pad Unused.
 * @return The standard type.
 */
SDL_GamepadType Fake_GetGamepadType(SDL_Gamepad *pad)
{
    (void)pad;
    return SDL_GAMEPAD_TYPE_STANDARD;
}

/**
 * Gives the USB vendor of a faked pad.
 * @param pad The pad.
 * @return Its vendor id.
 */
Uint16 Fake_GetGamepadVendor(SDL_Gamepad *pad)
{
    return pad->vendor;
}

/**
 * Gives the USB product of a faked pad.
 * @param pad The pad.
 * @return Its product id.
 */
Uint16 Fake_GetGamepadProduct(SDL_Gamepad *pad)
{
    return pad->product;
}

/**
 * Gives the letter on a button of a faked pad.
 * @param pad Unused.
 * @param button Unused.
 * @return The letter B.
 */
SDL_GamepadButtonLabel Fake_GetGamepadButtonLabel(SDL_Gamepad *pad, SDL_GamepadButton button)
{
    (void)pad;
    (void)button;
    return SDL_GAMEPAD_BUTTON_LABEL_B;
}

/**
 * Every faked pad stays connected.
 * @param pad The pad.
 * @return True while it is open.
 */
bool Fake_GamepadConnected(SDL_Gamepad *pad)
{
    return pad->opens > 0;
}

/**
 * Gives the property set of a faked pad.
 * @param pad Unused.
 * @return A nonzero set.
 */
SDL_PropertiesID Fake_GetGamepadProperties(SDL_Gamepad *pad)
{
    (void)pad;
    return 1;
}

/**
 * Every faked pad has a rumble motor.
 * @param props Unused.
 * @param name Unused.
 * @param fallback Unused.
 * @return True.
 */
bool Fake_GetBooleanProperty(SDL_PropertiesID props, const char *name, bool fallback)
{
    (void)props;
    (void)name;
    (void)fallback;
    return true;
}

/**
 * Records a rumble.
 * @param pad The pad.
 * @param low Low frequency motor speed.
 * @param high Unused.
 * @param ms Unused.
 * @return True.
 */
bool Fake_RumbleGamepad(SDL_Gamepad *pad, Uint16 low, Uint16 high, Uint32 ms)
{
    (void)high;
    (void)ms;
    ++pad->rumbles;
    pad->motor = low;
    return true;
}

/**
 * Asks every seat for a full rumble, as a match tick does.
 */
static void rumble_all(void)
{
    for (int i = 0; i < PADS; ++i)
        fakes[i].rumbles = 0;
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        const int status = IN_SdlRumble(seat, 1.0f, 10);
        TEST_CHECK(status == MOTECH_OK || status == MOTECH_ERR_NOT_FOUND);
    }
}

/**
 * Checks that exactly one faked pad was rumbled and every seat but its own reads vibration off.
 * @param pad The pad expected to rumble, -1 for none.
 * @param seat The seat it sits on, -1 for none.
 */
static void only(int pad, int seat)
{
    rumble_all();
    for (int i = 0; i < PADS; ++i)
        TEST_CHECK(fakes[i].rumbles == (i == pad) && (i != pad || fakes[i].motor > 0));
    for (int i = 0; i < IN_PLAYERS; ++i)
        TEST_CHECK(IN_TuneGet(i, IN_TUNE_VIBRATION) == (i == seat) && IN_TunePad(i).vibration == (i == seat));
}

/**
 * Turns the saved vibration rows of every seat on or off, as a config file does.
 * @param registry The cvar registry.
 * @param value The text of the rows.
 */
static void saved_rows(MoTechCvarRegistry *registry, const char *value)
{
    for (int seat = 0; seat < IN_PLAYERS; ++seat)
        TEST_CHECK(motech_cvar_set(registry, IN_TuneName(seat, IN_TUNE_VIBRATION), value) == MOTECH_OK);
}

int main(void)
{
    MoTechCvarRegistry *registry = motech_engine_cvars(InTest_Engine());
    TEST_CHECK(registry && motech_cvar_register(registry, "in_vibration", "1", MOTECH_CVAR_ARCHIVE));
    TEST_CHECK(IN_TuneRegister(registry) == MOTECH_OK);
    saved_rows(registry, "1");
    TEST_CHECK(IN_RunnerBegin(nullptr) == MOTECH_OK);

    /* The scan and a hotplug leave the real controller closed. */
    TEST_CHECK(IN_SdlScan() == PADS - 1);
    SDL_Event added = {0};
    added.gdevice.type = SDL_EVENT_GAMEPAD_ADDED;
    added.gdevice.which = FIRST_ID + REAL;
    IN_SdlEvent(&added);
    /* The virtual pads sit on seats 0 to 2. Controllers finds nothing else to plug in or turn to. */
    TEST_CHECK(IN_SdlSeatPlug(3, true) == MOTECH_ERR_NOT_FOUND);
    for (int turn = 0; turn < 2 * PADS; ++turn)
        TEST_CHECK(IN_SdlSeatTurn(0, 1) == MOTECH_OK);
    IN_SdlShutdown();
    TEST_CHECK(IN_SdlScan() == PADS - 1);
    TEST_CHECK(fakes[REAL].opened_ever == 0);

    /* Every saved row says on, and no seat vibrates. */
    only(-1, -1);

    /* A refused name changes nothing. */
    TEST_CHECK(IN_RunnerBegin("9") == MOTECH_ERR_INVALID);
    only(-1, -1);

    /* One seat, even when the saved rows say off. */
    saved_rows(registry, "0");
    TEST_CHECK(IN_RunnerBegin("2") == MOTECH_OK);
    only(2, 1);

    /* One make: the first seated DualSense alone. */
    TEST_CHECK(IN_RunnerBegin("ps5") == MOTECH_OK);
    only(2, 1);
    TEST_CHECK(IN_RunnerBegin("xbox") == MOTECH_OK);
    only(1, 0);

    /* A seat with no pad and a make nothing reports move no motor. */
    TEST_CHECK(IN_RunnerBegin("4") == MOTECH_OK);
    only(-1, -1);
    TEST_CHECK(IN_RunnerBegin("switch") == MOTECH_OK);
    only(-1, -1);
    TEST_CHECK(fakes[REAL].opened_ever == 0);

    /* A freed virtual pad moves the menus and no player, and the real one stays closed. */
    TEST_CHECK(IN_SdlSeatPlug(2, false) == MOTECH_OK && fakes[3].opens == 1 && fakes[REAL].opened_ever == 0);
    MoTechInputEvent event;
    while (IN_SdlPop(&event) == 1) {
    }
    SDL_Event south = {0};
    south.gbutton.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    south.gbutton.which = FIRST_ID + 3;
    south.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
    south.gbutton.down = true;
    IN_SdlEvent(&south);
    TEST_CHECK(IN_SdlPop(&event) == 1 && event.code == IN_CODE_PAD(IN_PAD_MENU_SEAT + IN_MENU_SEAT_SPARE, 0));
    TEST_CHECK(IN_SdlPop(&event) == 0);

    IN_SdlShutdown();
    InTest_Destroy();
    return 0;
}
