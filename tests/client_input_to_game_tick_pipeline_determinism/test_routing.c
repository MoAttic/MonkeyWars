/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Who gets an input: the console, the binding capture, a menu text entry or the match, and
 * what a focus loss lets go. Run with the argument "probe" to print how the engine pump treats
 * three cases this suite does not assert.
 */
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_scancode.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "in_capture.h"
#include "in_plugin.h"
#include "pipeline.h"
#include "sys/sys_public.h"

enum { PAD_START_KEY = 5, PAD_DPAD_DOWN_KEY = 11 };

static MoTechConsole *console(void) {
    return motech_engine_console(InTest_Engine());
}

/** Drops the latched taps, menu edges and pointer events of what came before. */
static void forget(void) {
    for (int player = 0; player < IN_PLAYERS; ++player) {
        (void)Pipe_Read(player);
        (void)IN_ConsumeMenuEdges(player);
    }
    IN_ClearMenuInputs();
}

static bool idle(int player) {
    const IN_PadFrame frame = Pipe_Read(player);
    return frame.buttons == 0 && frame.stick_x == 0 && frame.stick_y == 0;
}

static void console_blocks_the_game(void) {
    Pipe_Key(SDL_SCANCODE_W, true);
    Pipe_Button(1, true);
    Pipe_Pad(MOTECH_INPUT_BUTTON, 1, PAD_START_KEY, 1.0f);
    (void)Pipe_Poll();
    TEST_CHECK(Pipe_Read(0).stick_y == IN_STICK_MAX &&
               ((unsigned)Pipe_Read(0).buttons & (unsigned)IN_PAD_Z) != 0u);
    TEST_CHECK(((unsigned)Pipe_Read(1).buttons & (unsigned)IN_PAD_START) != 0u);

    /* Opening the console releases what is held. */
    motech_console_set_open(console(), true);
    (void)Pipe_Poll();
    forget();
    TEST_CHECK(idle(0) && idle(1));

    /* What is pressed while it is open reaches neither the game, the menus nor G_OnInput. */
    const int before = Pipe_Forwarded();
    Pipe_Key(SDL_SCANCODE_A, true);
    Pipe_Button(SDL_BUTTON_RIGHT, true);
    Pipe_Motion(25.0f, -9.0f);
    Pipe_Pad(MOTECH_INPUT_BUTTON, 2, PAD_START_KEY, 1.0f);
    Pipe_Pad(MOTECH_INPUT_BUTTON, IN_PAD_MENU_SEAT + 2, PAD_DPAD_DOWN_KEY, 1.0f);
    TEST_CHECK(Pipe_Poll() == 5);
    TEST_CHECK(Pipe_Forwarded() == before);
    TEST_CHECK(idle(0) && idle(2));
    MoTechPointerEvent pointer[IN_POINTER_QUEUE];
    TEST_CHECK(IN_DrainPointerEvents(pointer, IN_POINTER_QUEUE) == 0);
    TEST_CHECK(!IN_ConsumeAnyButtonPress() && IN_ConsumeMenuEdges(2) == 0u);

    Pipe_Key(SDL_SCANCODE_A, false);
    Pipe_Button(SDL_BUTTON_RIGHT, false);
    Pipe_Pad(MOTECH_INPUT_BUTTON, 2, PAD_START_KEY, 0.0f);
    Pipe_Pad(MOTECH_INPUT_BUTTON, IN_PAD_MENU_SEAT + 2, PAD_DPAD_DOWN_KEY, 0.0f);
    (void)Pipe_Poll();
    motech_console_set_open(console(), false);
    Pipe_Key(SDL_SCANCODE_W, false);
    Pipe_Button(1, false);
    Pipe_Pad(MOTECH_INPUT_BUTTON, 1, PAD_START_KEY, 0.0f);
    (void)Pipe_Poll();
    forget();
    for (int player = 0; player < IN_PLAYERS; ++player) {
        TEST_CHECK(idle(player));
    }
}

/**
 * Captures one press of a key and checks the game saw none of it.
 */
static void capture_key(int scancode, const char *name) {
    char captured[IN_CAPTURE_NAME] = {0};
    TEST_CHECK(IN_CaptureBegin() && !IN_CaptureBegin() && IN_CaptureActive());
    TEST_CHECK(IN_CapturePoll(captured) == 0);
    Pipe_Key(scancode, true);
    (void)Pipe_Poll();
    TEST_CHECK(IN_CapturePoll(captured) == 1 && !strcmp(captured, name));
    TEST_CHECK(idle(0) && IN_ConsumeMenuEdges(0) == 0u);
    Pipe_Key(scancode, false);
    (void)Pipe_Poll();
    TEST_CHECK(idle(0));
}

static void capture_consumes_the_press(void) {
    capture_key(SDL_SCANCODE_W, "w");
    capture_key(SDL_SCANCODE_SPACE, "space");
    capture_key(SDL_SCANCODE_X, "x");

    char captured[IN_CAPTURE_NAME] = {0};
    TEST_CHECK(IN_CaptureBegin());
    Pipe_Button(1, true);
    (void)Pipe_Poll();
    TEST_CHECK(IN_CapturePoll(captured) == 1 && !strcmp(captured, "mouse1"));
    TEST_CHECK(idle(0) && !IN_ConsumePointerPress());
    Pipe_Button(1, false);
    (void)Pipe_Poll();
    forget();

    /* The right button is captured by the name its factory bind has. */
    TEST_CHECK(IN_CaptureBegin());
    Pipe_Button(SDL_BUTTON_RIGHT, true);
    Pipe_Button(SDL_BUTTON_RIGHT, false);
    (void)Pipe_Poll();
    TEST_CHECK(IN_CapturePoll(captured) == 1 && !strcmp(captured, "mouse2") && idle(0));
    forget();

    /* A pad press names the pad key, and its release leaves nothing held. */
    TEST_CHECK(IN_CaptureBegin());
    Pipe_Pad(MOTECH_INPUT_BUTTON, 0, PAD_START_KEY, 1.0f);
    (void)Pipe_Poll();
    TEST_CHECK(IN_CapturePoll(captured) == 1 && !strcmp(captured, "pad5"));
    Pipe_Pad(MOTECH_INPUT_BUTTON, 0, PAD_START_KEY, 0.0f);
    (void)Pipe_Poll();
    forget();
    TEST_CHECK(idle(0));

    /* Escape cancels and is not the start button of the match. */
    TEST_CHECK(IN_CaptureBegin());
    Pipe_Key(SDL_SCANCODE_ESCAPE, true);
    (void)Pipe_Poll();
    TEST_CHECK(IN_CapturePoll(captured) == -1 && !IN_CaptureActive() && idle(0));
    Pipe_Key(SDL_SCANCODE_ESCAPE, false);
    (void)Pipe_Poll();
    TEST_CHECK(idle(0));

    /* With the capture over, the same key plays again. */
    Pipe_Key(SDL_SCANCODE_W, true);
    (void)Pipe_Poll();
    TEST_CHECK(Pipe_Read(0).stick_y == IN_STICK_MAX);
    Pipe_Key(SDL_SCANCODE_W, false);
    (void)Pipe_Poll();
    forget();
}

static int typed_count;

static bool take_typed(IN_TypedKey key, int ch) {
    (void)key;
    (void)ch;
    ++typed_count;
    return true;
}

static void menu_entry_and_match_routing(void) {
    IN_TypingSet(take_typed);
    Pipe_Key(SDL_SCANCODE_RETURN, true);
    TEST_CHECK(Pipe_Poll() == 0 && typed_count == 1);
    TEST_CHECK(idle(0) && IN_ConsumeMenuEdges(0) == 0u);
    Pipe_Key(SDL_SCANCODE_RETURN, false);
    (void)Pipe_Poll();
    IN_TypingSet(nullptr);

    Pipe_Key(SDL_SCANCODE_W, true);
    (void)Pipe_Poll();
    TEST_CHECK((IN_MenuHeld(0) & (1u << (unsigned)IN_MENU_UP)) != 0u && (IN_MenuHeld(1) & (1u << (unsigned)IN_MENU_UP)) == 0u);
    TEST_CHECK(IN_ConsumeMenuEdges(0) == (1u << (unsigned)IN_MENU_UP));
    TEST_CHECK(Pipe_Read(0).stick_y == IN_STICK_MAX);
    Pipe_Key(SDL_SCANCODE_W, false);
    (void)Pipe_Poll();
    forget();

    /* The mouse belongs to the match only with no menu, console or pause up. */
    IN_LookCaptureSet(false, false, false);
    TEST_CHECK(IN_LookCaptureDecide(true, true, true, false).capture_relative);
    TEST_CHECK(!IN_LookCaptureDecide(true, true, true, true).capture_relative);
    TEST_CHECK(!IN_LookCaptureDecide(true, false, true, false).capture_relative);
    IN_LookCaptureSet(true, false, false);
    TEST_CHECK(!IN_LookCaptureDecide(true, true, true, false).capture_relative);
    IN_LookCaptureSet(false, true, false);
    TEST_CHECK(!IN_LookCaptureDecide(true, true, true, false).capture_relative);
    IN_LookCaptureSet(false, false, false);
}

static void focus_loss_releases_what_is_held(void) {
    Pipe_Key(SDL_SCANCODE_W, true);
    Pipe_Key(SDL_SCANCODE_D, true);
    Pipe_Button(1, true);
    for (int player = 1; player < IN_PLAYERS; ++player) {
        Pipe_Pad(MOTECH_INPUT_BUTTON, player, PAD_START_KEY, 1.0f);
    }
    /* A scripted press and the queued events are tracked like any other held button. */
    (void)Pipe_Poll();
    TEST_CHECK(Pipe_Read(0).stick_x > 0 && Pipe_Read(0).stick_y > 0);
    for (int player = 1; player < IN_PLAYERS; ++player) {
        TEST_CHECK(((unsigned)Pipe_Read(player).buttons & (unsigned)IN_PAD_START) != 0u);
    }
    Pipe_FocusLost();
    TEST_CHECK(Pipe_Poll() == 3 + IN_PLAYERS - 1); /* two keys, a mouse button and a pad for each other player */
    forget();
    for (int player = 0; player < IN_PLAYERS; ++player) {
        TEST_CHECK(idle(player) && !IN_ActionDown(player, IN_ACT_START));
    }
    Pipe_FocusLost();
    TEST_CHECK(Pipe_Poll() == 0);
}

static int fired_ticks; /* the ticks that read the secondary fire down */
static int read_ticks;

static void count_secondary_fire(void *user) {
    (void)user;
    ++read_ticks;
    fired_ticks += ((unsigned)Pipe_Read(0).buttons & (unsigned)IN_PAD_B) != 0u;
}

/**
 * Taps the right button inside one picture, as a two finger tap of a trackpad does, at a host rate above, at and below the
 * tick rate. The simulation reads each tap in one tick.
 */
static void right_tap_fires_in_one_tick(double picture_hz) {
    enum { TAPS = 5, PICTURES_APART = 40 };
    Pipe_Start(60, count_secondary_fire, nullptr);
    fired_ticks = read_ticks = 0;
    for (int tap = 0; tap < TAPS; ++tap) {
        Pipe_Button(SDL_BUTTON_RIGHT, true);
        Pipe_Button(SDL_BUTTON_RIGHT, false);
        for (int picture = 0; picture < PICTURES_APART; ++picture) {
            (void)Pipe_Frame(1.0 / picture_hz);
        }
        TEST_CHECK(fired_ticks == tap + 1);
    }
    TEST_CHECK(read_ticks > TAPS);
    Pipe_Stop();
}

/**
 * Prints what the pipeline does in three cases, next to what a single delivery would give.
 */
static void probe(void) {
    Pipe_Start(60, nullptr, nullptr);
    (void)Pipe_Poll();

    Sys_Input window;
    Pipe_Motion(10.0f, 0.0f);
    TEST_CHECK(Sys_PollInput(&window));
    (void)InTest_Frame();
    (void)Pipe_Read(0);
    const double once = IN_ModernInputRead(0).mouse.x;
    Pipe_Motion(10.0f, 0.0f);
    (void)Pipe_Poll();
    (void)Pipe_Read(0);
    const double pumped = IN_ModernInputRead(0).mouse.x;
    printf("mouse motion of 10 counts: plugin poll alone %g units, engine pump %g units\n", once,
           pumped);

    char captured[IN_CAPTURE_NAME] = {0};
    TEST_CHECK(IN_CaptureBegin());
    Pipe_Pad(MOTECH_INPUT_BUTTON, 0, PAD_START_KEY, 1.0f);
    (void)Pipe_Poll();
    TEST_CHECK(IN_CapturePoll(captured) == 1);
    printf("pad button %s taken by the binding capture: player 1 start held = %d\n", captured,
           IN_ActionDown(0, IN_ACT_START));
    Pipe_Pad(MOTECH_INPUT_BUTTON, 0, PAD_START_KEY, 0.0f);
    (void)Pipe_Poll();
    forget();

    Pipe_Pad(MOTECH_INPUT_AXIS, 0, IN_PAD_ANALOG_BASE, 1.0f);
    (void)Pipe_Poll();
    motech_console_set_open(console(), true);
    (void)Pipe_Poll();
    Pipe_Pad(MOTECH_INPUT_AXIS, 0, IN_PAD_ANALOG_BASE, 0.0f);
    (void)Pipe_Poll();
    motech_console_set_open(console(), false);
    (void)Pipe_Poll();
    printf("stick let go while the console was open: player 1 stick_x = %d\n",
           Pipe_Read(0).stick_x);
    Pipe_Stop();
}

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "probe")) {
        probe();
        return EXIT_SUCCESS;
    }
    Pipe_Start(60, nullptr, nullptr);
    (void)Pipe_Poll();
    console_blocks_the_game();
    capture_consumes_the_press();
    menu_entry_and_match_routing();
    focus_loss_releases_what_is_held();
    Pipe_Stop();
    right_tap_fires_in_one_tick(240.0);
    right_tap_fires_in_one_tick(60.0);
    right_tap_fires_in_one_tick(30.0);
    SDL_Quit();
    return EXIT_SUCCESS;
}
