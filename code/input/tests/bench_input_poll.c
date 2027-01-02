/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module Microbenchmark of the input polls a match tick makes: the menu queries of every seat, one poll of events and the
 * pad read of every player. It is no test. It prints the nanoseconds each takes.
 */
#include <SDL3/SDL_scancode.h>
#include <stdio.h>
#include <stdlib.h>

#include "in_actions.h"
#include "in_life.h"
#include "in_pad.h"
#include "in_plugin.h"
#include "in_script.h"
#include "in_test_support.h"
#include "motech/engine.h"
#include "sys/sys_public.h"

enum { TICKS = 200000, ROUNDS = 7 };

static volatile uint32_t sink;

/** Asks what every seat holds, as the menus do each tick. */
static void menu_queries(void)
{
    uint32_t all = 0;
    for (int seat = 0; seat < IN_MENU_SEATS; ++seat)
        all |= IN_MenuHeld(seat);
    sink = all;
}

/** Polls a frame with one key press or release. */
static void event_frame(void)
{
    static bool down;
    down = !down;
    InTest_Key(SDL_SCANCODE_UP, down);
    (void)InTest_Frame();
}

/** Reads every pad and its status, as the controller poll does each tick. */
static void pad_read(void)
{
    IN_ContPad pads[IN_PLAYERS];
    IN_ContStatus status[IN_PLAYERS];
    IN_PadReadAll(pads);
    IN_PadStatusAll(status);
    sink = (uint32_t)pads[0].button + status[0].status;
}

/** Runs one kind of work and prints the best round. */
static void measure(const char *name, void (*work)(void), int ticks)
{
    double best = 0.0;
    for (int round = 0; round < ROUNDS; ++round) {
        const uint64_t start = Sys_Nanoseconds();
        for (int tick = 0; tick < ticks; ++tick)
            work();
        const double spent = (double)(Sys_Nanoseconds() - start) / (double)ticks;
        if (round == 0 || spent < best)
            best = spent;
    }
    printf("%-14s %10.1f ns\n", name, best);
}

int main(void)
{
    MoTechEngine *engine = InTest_Engine();
    TEST_CHECK(engine);
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(motech_engine_register_plugin(engine, &info) >= 0);
    (void)InTest_Frame();
    for (int player = 0; player < IN_PLAYERS; ++player)
        TEST_CHECK(IN_ScriptPad(player, IN_PAD_A, 40, 40) == MOTECH_OK);
    (void)InTest_Frame();
    measure("menu_queries", menu_queries, TICKS);
    measure("pad_read", pad_read, TICKS);
    measure("event_frame", event_frame, TICKS / 10);
    IN_Shutdown();
    InTest_Destroy();
    return 0;
}
