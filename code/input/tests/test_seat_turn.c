/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The seats a player changes from Select Players, on faked SDL pads: a player plugs in on a free pad and out again, the
 * players above move down, an input another player holds changes places, and the first player can play on the keyboard and
 * mouse alone. */
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_stdinc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_actions.h"
#include "in_sdl.h"
#include "in_test_support.h"
#include "motech/status.h"

enum { PADS = 3, FIRST_ID = 11, VENDOR = 0x1209 };

/** One faked pad. SDL keeps the type opaque, so the test gives it its content. */
struct SDL_Gamepad {
    const char *name;
    int opens;
    int player;
};

static SDL_Gamepad fakes[PADS] = {{"pad one", 0, -1}, {"pad two", 0, -1}, {"pad three", 0, -1}};
static bool gamepads_started;

/* The linker option --wrap sends each SDL call to the symbol in the quotes, so every fake takes that symbol. */
SDL_InitFlags Fake_WasInit(SDL_InitFlags flags) __asm__("__wrap_SDL_WasInit");
SDL_JoystickID *Fake_GetGamepads(int *count) __asm__("__wrap_SDL_GetGamepads");
SDL_Gamepad *Fake_OpenGamepad(SDL_JoystickID id) __asm__("__wrap_SDL_OpenGamepad");
void Fake_CloseGamepad(SDL_Gamepad *pad) __asm__("__wrap_SDL_CloseGamepad");
bool Fake_SetGamepadPlayerIndex(SDL_Gamepad *pad, int player) __asm__("__wrap_SDL_SetGamepadPlayerIndex");
const char *Fake_GetGamepadName(SDL_Gamepad *pad) __asm__("__wrap_SDL_GetGamepadName");
SDL_GamepadType Fake_GetGamepadType(SDL_Gamepad *pad) __asm__("__wrap_SDL_GetGamepadType");
Uint16 Fake_GetGamepadVendor(SDL_Gamepad *pad) __asm__("__wrap_SDL_GetGamepadVendor");
Uint16 Fake_GetGamepadProduct(SDL_Gamepad *pad) __asm__("__wrap_SDL_GetGamepadProduct");
SDL_GamepadButtonLabel Fake_GetGamepadButtonLabel(SDL_Gamepad *pad, SDL_GamepadButton button)
    __asm__("__wrap_SDL_GetGamepadButtonLabel");

/**
 * Tells the plugin whether the faked gamepad subsystem runs.
 * @param flags Subsystems asked for.
 * @return The gamepad flag when it was asked for and runs, or 0.
 */
SDL_InitFlags Fake_WasInit(SDL_InitFlags flags)
{
    return gamepads_started ? flags & SDL_INIT_GAMEPAD : 0;
}

/**
 * Lists the faked pads in the order they were plugged in.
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
 * Opens a faked pad.
 * @param id Id of the pad.
 * @return The pad, or nullptr with the SDL error set for an id no pad has.
 */
SDL_Gamepad *Fake_OpenGamepad(SDL_JoystickID id)
{
    if (id < FIRST_ID || id >= FIRST_ID + PADS) {
        (void)SDL_SetError("no pad has the id %u", (unsigned)id);
        return nullptr;
    }
    SDL_Gamepad *pad = &fakes[id - FIRST_ID];
    ++pad->opens;
    return pad;
}

/**
 * Closes a faked pad, which must be open.
 * @param pad The pad.
 */
void Fake_CloseGamepad(SDL_Gamepad *pad)
{
    TEST_CHECK(pad != nullptr && pad->opens > 0);
    if (--pad->opens == 0)
        pad->player = -1;
}

/**
 * Records the player a faked pad shows on its lights.
 * @param pad The pad.
 * @param player Zero based player.
 * @return True.
 */
bool Fake_SetGamepadPlayerIndex(SDL_Gamepad *pad, int player)
{
    pad->player = player;
    return true;
}

/**
 * Names a faked pad.
 * @param pad The pad.
 * @return Its name.
 */
const char *Fake_GetGamepadName(SDL_Gamepad *pad)
{
    return pad->name;
}

/**
 * Gives the type of a faked pad.
 * @param pad Unused, the pads are alike.
 * @return The standard type.
 */
SDL_GamepadType Fake_GetGamepadType(SDL_Gamepad *pad)
{
    (void)pad;
    return SDL_GAMEPAD_TYPE_STANDARD;
}

/**
 * Gives the USB vendor of a faked pad.
 * @param pad Unused, the pads are alike.
 * @return The vendor id.
 */
Uint16 Fake_GetGamepadVendor(SDL_Gamepad *pad)
{
    (void)pad;
    return VENDOR;
}

/**
 * Gives the USB product of a faked pad.
 * @param pad The pad.
 * @return A product id of its own for each pad.
 */
Uint16 Fake_GetGamepadProduct(SDL_Gamepad *pad)
{
    return (Uint16)(pad - fakes + 1);
}

/**
 * Gives the letter on a button of a faked pad.
 * @param pad Unused, the pads are alike.
 * @param button Button asked for, always the east one.
 * @return The letter B.
 */
SDL_GamepadButtonLabel Fake_GetGamepadButtonLabel(SDL_Gamepad *pad, SDL_GamepadButton button)
{
    (void)pad;
    TEST_CHECK(button == SDL_GAMEPAD_BUTTON_EAST);
    return SDL_GAMEPAD_BUTTON_LABEL_B;
}

/**
 * Tells which pad a player holds. A held pad is open once and shows its player.
 * @param player Zero based player.
 * @return The number of the pad, or -1 for none.
 */
static int pad_of(int player)
{
    const char *name = IN_SdlPadName(player);
    for (int i = 0; name && i < PADS; ++i)
        if (!strcmp(name, fakes[i].name)) {
            TEST_CHECK(fakes[i].opens == 1 && fakes[i].player == player);
            return i;
        }
    return -1;
}

/**
 * Checks which pad each player holds.
 * @param a The pad of the first player, -1 for none.
 * @param b The pad of the second player.
 * @param c The pad of the third player.
 * @return True when all three match and the fourth player holds none.
 */
static bool seated(int a, int b, int c)
{
    return pad_of(0) == a && pad_of(1) == b && pad_of(2) == c && pad_of(3) == -1;
}

/**
 * Moves an axis of a faked pad.
 * @param pad Number of the pad.
 * @param axis SDL axis number.
 * @param value Raw value.
 */
static void move_axis(int pad, int axis, int value)
{
    SDL_Event event = {0};
    event.gaxis.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    event.gaxis.which = (SDL_JoystickID)(FIRST_ID + pad);
    event.gaxis.axis = (Uint8)axis;
    event.gaxis.value = (Sint16)value;
    IN_SdlEvent(&event);
}

/**
 * A pad taken away with its stick pushed centres that axis, so its player stops. An axis no gamepad has makes no event.
 */
static void unplugging_centres_the_stick(void)
{
    MoTechInputEvent event;
    while (IN_SdlPop(&event) == 1) {
    }
    move_axis(1, 200, 32767);
    TEST_CHECK(IN_SdlPop(&event) == 0);
    move_axis(1, SDL_GAMEPAD_AXIS_LEFTY, -32768);
    while (IN_SdlPop(&event) == 1) {
    }
    TEST_CHECK(IN_SdlSeatPlug(1, false) == MOTECH_OK);
    bool centred = false;
    while (IN_SdlPop(&event) == 1)
        centred = centred || (event.type == MOTECH_INPUT_AXIS && event.value == 0.0f &&
                              event.code == IN_CODE_PAD(1, IN_PAD_ANALOG_BASE + SDL_GAMEPAD_AXIS_LEFTY));
    TEST_CHECK(centred);
}

int main(void)
{
    /* Nobody is seated before the gamepad subsystem runs. */
    TEST_CHECK(IN_SdlScan() == 0 && seated(-1, -1, -1));
    gamepads_started = true;
    TEST_CHECK(IN_SdlScan() == PADS && seated(0, 1, 2));

    /* Out of range, the first player and a state already reached. */
    TEST_CHECK(IN_SdlSeatPlug(0, false) == MOTECH_ERR_INVALID && IN_SdlSeatPlug(IN_PLAYERS, true) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_SdlSeatTurn(-1, 1) == MOTECH_ERR_INVALID && IN_SdlSeatTurn(IN_PLAYERS, 1) == MOTECH_ERR_INVALID);
    TEST_CHECK(IN_SdlSeatPlug(1, true) == MOTECH_OK && seated(0, 1, 2));
    TEST_CHECK(IN_SdlSeatPlug(3, true) == MOTECH_ERR_NOT_FOUND && seated(0, 1, 2));

    /* A player out: the one above moves down, and the freed pad plugs the next one in. */
    TEST_CHECK(IN_SdlSeatPlug(1, false) == MOTECH_OK && seated(0, 2, -1));
    TEST_CHECK(IN_SdlSeatPlug(2, true) == MOTECH_OK && seated(0, 2, 1));

    /* An input another player holds changes places. */
    TEST_CHECK(IN_SdlSeatTurn(1, 1) == MOTECH_OK); /* from pad three around the end to pad one, the first player's */
    TEST_CHECK(seated(2, 0, 1));

    /* The first player turns past the last pad to the keyboard and mouse alone, and back. */
    TEST_CHECK(IN_SdlSeatTurn(0, 1) == MOTECH_OK && seated(-1, 0, 1));
    TEST_CHECK(IN_SdlSeatTurn(0, -1) == MOTECH_OK && seated(2, 0, 1));

    /* The first player takes the pad of the second from the keyboard: the third player moves down. */
    TEST_CHECK(IN_SdlSeatTurn(0, 1) == MOTECH_OK && IN_SdlSeatTurn(0, 1) == MOTECH_OK && seated(0, 1, -1));

    /* A refresh seats the pad nobody holds. */
    TEST_CHECK(IN_SdlScan() == 1 && seated(0, 1, 2));

    TEST_CHECK(IN_SdlSeatTurn(1, 0) == MOTECH_ERR_INVALID && IN_SdlSeatTurn(1, 2) == MOTECH_ERR_INVALID && seated(0, 1, 2));
    unplugging_centres_the_stick();

    IN_SdlShutdown();
    for (int i = 0; i < PADS; ++i)
        TEST_CHECK(fakes[i].opens == 0);
    InTest_Destroy();
    return 0;
}
