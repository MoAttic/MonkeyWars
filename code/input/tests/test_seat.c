/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The prompt family of Player 1 follows the device of the last input: the keyboard family whenever a key, a mouse button,
 * the wheel or mouse motion arrives, and the family of the pad again when a pad button or a stick past its threshold
 * arrives. A seat with no pad stays on the keyboard family. */
#include <SDL3/SDL_events.h>
#include <stdio.h>
#include <stdlib.h>

#include "in_actions.h"
#include "in_sdl.h"
#include "in_seat.h"
#include "in_test_support.h"

/**
 * Sends one SDL event through the plugin translation and empties the ring.
 * @param event The event.
 */
static void send(const SDL_Event *event)
{
    IN_SdlEvent(event);
    MoTechInputEvent out;
    while (IN_SdlPop(&out))
        ;
}

/**
 * Builds a mouse button event.
 * @param down True for a press.
 * @return The event.
 */
static SDL_Event mouse_button(bool down)
{
    SDL_Event event = {0};
    event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    event.button.button = SDL_BUTTON_LEFT;
    event.button.down = down;
    return event;
}

int main(void)
{
    /* Player 1 plays on an Xbox pad: pad input shows its family. */
    TEST_CHECK(IN_SeatFamilySet(0, MOTECH_PROMPT_XBOX) == MOTECH_OK);
    TEST_CHECK(IN_SeatFamily(0) == MOTECH_PROMPT_XBOX);

    /* A key press moves Player 1 to the keyboard family and a key release alone does not matter. */
    InTest_Key(SDL_SCANCODE_RETURN, true);
    TEST_CHECK(IN_SeatFamily(0) == MOTECH_PROMPT_KEYBOARD);
    InTest_Key(SDL_SCANCODE_RETURN, false);
    TEST_CHECK(IN_SeatFamily(0) == MOTECH_PROMPT_KEYBOARD);

    /* Pad input brings the family of the pad back. */
    IN_SeatInputPad(0);
    TEST_CHECK(IN_SeatFamily(0) == MOTECH_PROMPT_XBOX);

    /* A mouse button, the wheel and mouse motion each move it to the keyboard family. */
    SDL_Event event = mouse_button(true);
    send(&event);
    TEST_CHECK(IN_SeatFamily(0) == MOTECH_PROMPT_KEYBOARD);
    IN_SeatInputPad(0);
    event = (SDL_Event){0};
    event.type = SDL_EVENT_MOUSE_WHEEL;
    event.wheel.y = 1.0f;
    send(&event);
    TEST_CHECK(IN_SeatFamily(0) == MOTECH_PROMPT_KEYBOARD);
    IN_SeatInputPad(0);
    event = (SDL_Event){0};
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.xrel = 3.0f;
    send(&event);
    TEST_CHECK(IN_SeatFamily(0) == MOTECH_PROMPT_KEYBOARD);
    IN_SeatInputPad(0);
    TEST_CHECK(IN_SeatFamily(0) == MOTECH_PROMPT_XBOX);

    /* The pad family of the seat stays known while the keyboard shows. */
    InTest_Key(SDL_SCANCODE_RETURN, true);
    TEST_CHECK(IN_SeatFamily(0) == MOTECH_PROMPT_KEYBOARD && IN_SeatPadFamily(0) == MOTECH_PROMPT_XBOX);
    IN_SeatInputPad(0);

    /* The other seats are not touched by the keyboard. */
    TEST_CHECK(IN_SeatFamilySet(1, MOTECH_PROMPT_PLAYSTATION) == MOTECH_OK);
    InTest_Key(SDL_SCANCODE_A, true);
    TEST_CHECK(IN_SeatFamily(1) == MOTECH_PROMPT_PLAYSTATION);
    IN_SeatInputPad(1);
    TEST_CHECK(IN_SeatFamily(1) == MOTECH_PROMPT_PLAYSTATION);

    /* A seat with no pad stays on the keyboard family under pad input. */
    IN_SeatUnbind(0);
    TEST_CHECK(IN_SeatFamily(0) == MOTECH_PROMPT_KEYBOARD);
    IN_SeatInputPad(0);
    TEST_CHECK(IN_SeatFamily(0) == MOTECH_PROMPT_KEYBOARD);

    /* A seat out of range is ignored. */
    IN_SeatInputKeyboard(-1);
    IN_SeatInputPad(IN_PLAYERS);
    TEST_CHECK(IN_SeatFamily(IN_PLAYERS) == MOTECH_PROMPT_FAMILY_COUNT);

    InTest_Destroy();
    return 0;
}
