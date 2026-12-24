/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The seats a player changes from Select Players, on SDL virtual pads: a player plugs in on a free pad and out again, the
 * players above move down, an input another player holds changes places, and the first player can play on the keyboard and
 * mouse alone. */
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_actions.h"
#include "in_sdl.h"
#include "in_test_support.h"
#include "motech/status.h"

enum { PADS = 3 };
static const char *const names[PADS] = {"virtual one", "virtual two", "virtual three"};

/**
 * Tells which virtual pad a player holds.
 * @param player Zero based player.
 * @return The number of the pad, or -1 for none.
 */
static int pad_of(int player)
{
    const char *name = IN_SdlPadName(player);
    for (int i = 0; name && i < PADS; ++i)
        if (!strcmp(name, names[i]))
            return i;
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

int main(void)
{
    /* Only the virtual pads of the test count, whatever is plugged into the host. */
    TEST_CHECK(SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0") &&
               SDL_SetHint(SDL_HINT_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT, "0x1209/0x0001,0x1209/0x0002,0x1209/0x0003"));
    TEST_CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SDL_JoystickID ids[PADS];
    for (int i = 0; i < PADS; ++i) {
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.vendor_id = 0x1209;
        desc.product_id = (Uint16)(i + 1); /* SDL names every pad of one product alike */
        desc.name = names[i];
        ids[i] = SDL_AttachVirtualJoystick(&desc);
        TEST_CHECK(ids[i] != 0);
    }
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

    IN_SdlShutdown();
    for (int i = 0; i < PADS; ++i)
        TEST_CHECK(SDL_DetachVirtualJoystick(ids[i]));
    SDL_Quit();
    InTest_Destroy();
    return 0;
}
