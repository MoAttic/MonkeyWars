/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module One to four seats on SDL virtual gamepads that the input rig plugs in and presses by
 * input frame, beside the keyboard: each press reaches its own seat, seat changes and state
 * transitions leave nothing stuck.
 */
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_scancode.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "in_plugin.h"
#include "in_rig.h"
#include "in_sdl.h"
#include "pipeline.h"

/* The input frames of the rig script. A pad plugs one frame at a time so seat n takes pad n. */
enum {
    PRESS_FRAME = 20,
    RELEASE_FRAME = 30,
    HOLD_FRAME = 40,
    LET_GO_FRAME = 80,
    UNPLUG_FRAME = 90,
};

static int frame;

static void run_to(int target) {
    while (frame < target) {
        (void)Pipe_Poll();
        ++frame;
    }
}

/** @return One bit for each seat that holds START on this tick. */
static unsigned start_mask(void) {
    unsigned mask = 0;
    for (int player = 0; player < IN_PLAYERS; ++player) {
        if ((unsigned)Pipe_Read(player).buttons & (unsigned)IN_PAD_START) {
            mask |= 1u << (unsigned)player;
        }
    }
    return mask;
}

/** Writes a rig script to a temporary file, loads it and removes it. */
static void load_rig_script(int seats) {
    static const char *const kinds[IN_PLAYERS] = {"xbox", "ps5", "switch", ""};
    char path[] = "/tmp/input_tick_rig_XXXXXX";
    const int fd = mkstemp(path);
    TEST_CHECK(fd >= 0);
    FILE *file = fdopen(fd, "w");
    TEST_CHECK(file != nullptr);
    for (int seat = 0; seat < seats; ++seat) {
        (void)fprintf(file, "%d %d plug %s\n", 2 + seat * 2, seat + 1, kinds[seat]);
    }
    for (int seat = 0; seat < seats; ++seat) {
        (void)fprintf(file, "%d %d start down\n", PRESS_FRAME + seat, seat + 1);
    }
    for (int seat = 0; seat < seats; ++seat) {
        (void)fprintf(file, "%d %d start up\n", RELEASE_FRAME, seat + 1);
    }
    for (int seat = 0; seat < seats; ++seat) {
        (void)fprintf(file, "%d %d start down\n", HOLD_FRAME, seat + 1);
    }
    for (int seat = 0; seat < seats; ++seat) {
        (void)fprintf(file, "%d %d start up\n", LET_GO_FRAME, seat + 1);
    }
    for (int seat = 0; seat < seats; ++seat) {
        (void)fprintf(file, "%d %d unplug\n", UNPLUG_FRAME, seat + 1);
    }
    TEST_CHECK(fclose(file) == 0);
    TEST_CHECK(IN_RigLoad(path, nullptr) == MOTECH_OK);
    TEST_CHECK(unlink(path) == 0);
}

static void play(int seats) {
    const unsigned all = (1u << (unsigned)seats) - 1u;
    Pipe_Start(60, nullptr, nullptr);
    frame = 0;
    load_rig_script(seats);
    run_to(PRESS_FRAME - 2);
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        TEST_CHECK(IN_SdlPadConnected(seat) == (seat < seats));
    }
    (void)start_mask();

    /* The keyboard of seat one and every pad act at once, each on its own seat. */
    Pipe_Key(SDL_SCANCODE_W, true);
    run_to(RELEASE_FRAME - 2);
    TEST_CHECK(start_mask() == all);
    TEST_CHECK(Pipe_Read(0).stick_y == IN_STICK_MAX);
    for (int seat = 1; seat < IN_PLAYERS; ++seat) {
        TEST_CHECK(Pipe_Read(seat).stick_y == 0);
    }
    Pipe_Key(SDL_SCANCODE_W, false);
    run_to(RELEASE_FRAME + 3);
    TEST_CHECK(start_mask() == 0u && Pipe_Read(0).stick_y == 0);

    /* A seat change while every pad holds START lets go on the seats whose pad moved. */
    run_to(HOLD_FRAME + 3);
    TEST_CHECK(start_mask() == all);
    const int turned = IN_SdlSeatTurn(0, 1);
    TEST_CHECK(turned == MOTECH_OK);
    (void)Pipe_Poll();
    ++frame;
    (void)start_mask();
    const unsigned after = start_mask();
    if (seats == 1) {
        /* The only pad turns to the keyboard and mouse alone. */
        TEST_CHECK(!IN_SdlPadConnected(0) && after == 0u);
    } else {
        /* Seats one and two change pads, the others keep theirs. */
        TEST_CHECK(after == (all & ~3u));
    }

    /* The console takes over: every held button is let go on every seat. */
    motech_console_set_open(motech_engine_console(InTest_Engine()), true);
    (void)Pipe_Poll();
    ++frame;
    (void)start_mask();
    TEST_CHECK(start_mask() == 0u);
    motech_console_set_open(motech_engine_console(InTest_Engine()), false);
    run_to(LET_GO_FRAME + 3);
    TEST_CHECK(start_mask() == 0u);

    /* Pads unplug: no seat keeps a bit. */
    run_to(UNPLUG_FRAME + 3);
    for (int seat = 0; seat < IN_PLAYERS; ++seat) {
        TEST_CHECK(!IN_SdlPadConnected(seat));
    }
    TEST_CHECK(start_mask() == 0u);
    Pipe_Stop();
}

/** A pad pulled out while held lets go, and the players above move down. */
static void unplug_while_held(void) {
    Pipe_Start(60, nullptr, nullptr);
    frame = 0;
    load_rig_script(3);
    run_to(HOLD_FRAME + 3);
    (void)start_mask();
    TEST_CHECK(start_mask() == 7u);
    TEST_CHECK(IN_SdlSeatPlug(1, false) == MOTECH_OK);
    (void)Pipe_Poll();
    (void)start_mask();
    /* Seat one kept its pad and stays held. Seat three moved to seat two, which let go. */
    TEST_CHECK(start_mask() == 1u);
    TEST_CHECK(IN_SdlPadConnected(1) && !IN_SdlPadConnected(2));
    TEST_CHECK(IN_SdlSeatPlug(2, true) == MOTECH_OK);
    (void)Pipe_Poll();
    TEST_CHECK(IN_SdlPadConnected(2) && start_mask() == 1u);
    Pipe_FocusLost();
    (void)Pipe_Poll();
    (void)start_mask();
    TEST_CHECK(start_mask() == 0u);
    Pipe_Stop();
}

int main(void) {
    TEST_CHECK(SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1"));
    TEST_CHECK(SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0"));
    TEST_CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    for (int seats = 1; seats <= IN_PLAYERS; ++seats) {
        play(seats);
    }
    unplug_while_held();
    SDL_Quit();
    return EXIT_SUCCESS;
}
