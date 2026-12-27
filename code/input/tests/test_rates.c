/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @module The input path at dynamic rates: one second of render frames at 984 Hz and at 37 Hz over a 30 Hz game. Mouse
 * motion, taps and wheel notches reach the ticks once whatever the frame rate is.
 */
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_scancode.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game/src/ENGINE/CONTPAD/weapon_select.h"
#include "in_life.h"
#include "in_mouse.h"
#include "in_pad.h"
#include "in_plugin.h"
#include "in_sdl.h"
#include "in_test_support.h"
#include "in_tune.h"

enum { TICK_HZ = 30 };

/** What the ticks of one second read. */
typedef struct Second {
    double mouse;   /* mouse units */
    int left_reads; /* ticks that saw the wheel notch up */
    int start_reads; /* ticks that saw the tapped start button */
} Second;

/**
 * Sends one count of mouse motion to the right.
 */
static void mouse_count(void)
{
    const SDL_Event event = {.motion = {.type = SDL_EVENT_MOUSE_MOTION, .xrel = 1.0f}};
    IN_SdlEvent(&event);
}

/**
 * Runs one game tick for the first player and adds what it read.
 * @param sum The second so far.
 */
static void tick(Second *sum)
{
    IN_PadFrame frame;
    TEST_CHECK(IN_PadRead(0, &frame) == MOTECH_OK);
    sum->mouse += IN_ModernInputRead(0).mouse.x;
    sum->left_reads += ((unsigned)frame.buttons & (unsigned)IN_PAD_LEFT) != 0u;
    sum->start_reads += ((unsigned)frame.buttons & (unsigned)IN_PAD_START) != 0u;
}

/**
 * Plays one second: a mouse count each render frame, one wheel notch and one tap inside a single frame each, both in a
 * frame no tick follows.
 * @param fps Render frames a second, above the tick rate.
 * @return What the ticks read.
 */
static Second play(int fps)
{
    Second sum = {0};
    int owed = 0;
    bool notched = false;
    for (int render = 0; render < fps; ++render) {
        mouse_count();
        owed += TICK_HZ;
        const bool ticks = owed >= fps;
        if (!ticks && !notched && render > fps / 2) {
            notched = true;
            const SDL_Event wheel = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL, .y = 1.0f}};
            IN_SdlEvent(&wheel);
            InTest_Key(SDL_SCANCODE_ESCAPE, true);
            InTest_Key(SDL_SCANCODE_ESCAPE, false);
        }
        (void)InTest_Frame();
        if (ticks) {
            owed -= fps;
            tick(&sum);
        }
    }
    TEST_CHECK(notched);
    tick(&sum);
    return sum;
}

/**
 * The same second reads the same at both rates.
 * @param fps Render frames a second.
 */
static void rate_loses_nothing(int fps)
{
    const Second sum = play(fps);
    const double unit = IN_MouseSensitivityScale(IN_TuneGet(0, IN_TUNE_MOUSE_SENSITIVITY));
    TEST_CHECK(fabs(sum.mouse - (double)fps * unit) < 1e-6);
    TEST_CHECK(sum.left_reads == 1 && sum.start_reads == 1);
}

/**
 * Many frames with no tick between them keep the notch, and a second tick of the same frame reads nothing again.
 */
static void a_notch_waits_for_its_tick(void)
{
    IN_PadFrame frame;
    const SDL_Event wheel = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL, .y = -1.0f}};
    IN_SdlEvent(&wheel);
    for (int render = 0; render < 984 / TICK_HZ; ++render)
        (void)InTest_Frame();
    TEST_CHECK(IN_WheelNotches() == 0);
    TEST_CHECK(IN_PadRead(0, &frame) == MOTECH_OK && ((unsigned)frame.buttons & (unsigned)IN_PAD_RIGHT) != 0u);
    TEST_CHECK(IN_PadRead(0, &frame) == MOTECH_OK && ((unsigned)frame.buttons & (unsigned)IN_PAD_RIGHT) == 0u);
}

/**
 * A button let go and pressed again between two ticks is two presses: a tick between them sees it up. No tap is lost
 * or told twice.
 */
static void a_quick_second_press_is_told(void)
{
    static const bool levels[] = {false, true, false};
    unsigned given[5] = {0};
    IN_PadFrame frame;
    InTest_Key(SDL_SCANCODE_ESCAPE, true);
    for (size_t read = 0; read < sizeof given / sizeof given[0]; ++read) {
        if (read == 1)
            for (size_t i = 0; i < sizeof levels / sizeof levels[0]; ++i)
                InTest_Key(SDL_SCANCODE_ESCAPE, levels[i]);
        (void)InTest_Frame();
        TEST_CHECK(IN_PadRead(0, &frame) == MOTECH_OK);
        given[read] = (unsigned)frame.buttons & (unsigned)IN_PAD_START;
    }
    TEST_CHECK(given[0] != 0u && given[1] == 0u && given[2] != 0u && given[3] == 0u && given[4] == 0u);
}

/**
 * A number key picks a weapon, and one typed into the console does not.
 */
static void console_digits_pick_no_weapon(void)
{
    IN_PadFrame frame;
    MoTechConsole *console = motech_engine_console(InTest_Engine());
    (void)IN_TakeWeaponInput(0);
    InTest_Key(SDL_SCANCODE_2, true);
    InTest_Key(SDL_SCANCODE_2, false);
    (void)InTest_Frame();
    TEST_CHECK(IN_PadRead(0, &frame) == MOTECH_OK && IN_TakeWeaponInput(0).direct == 2);
    motech_console_set_open(console, true);
    (void)InTest_Frame();
    InTest_Key(SDL_SCANCODE_3, true);
    InTest_Key(SDL_SCANCODE_3, false);
    (void)InTest_Frame();
    motech_console_set_open(console, false);
    (void)InTest_Frame();
    TEST_CHECK(IN_PadRead(0, &frame) == MOTECH_OK && IN_TakeWeaponInput(0).direct == 0);
    IN_PadNumberKey(11);
    (void)InTest_Frame();
    TEST_CHECK(IN_PadRead(0, &frame) == MOTECH_OK && IN_TakeWeaponInput(0).direct == 0);
}

/**
 * The readers refuse a missing output, and motion far out of range stays finite.
 */
static void readers_refuse_bad_arguments(void)
{
    IN_PadFrame frame;
    IN_PadSnapshot(nullptr);
    IN_PadLatch(nullptr);
    IN_PadReadAll(nullptr);
    IN_PadStatusAll(nullptr);
    TEST_CHECK(IN_PadRead(0, nullptr) == MOTECH_ERR_INVALID && IN_PadRead(IN_PLAYERS, &frame) == MOTECH_ERR_INVALID);
    const SDL_Event flung = {.motion = {.type = SDL_EVENT_MOUSE_MOTION, .xrel = 3e38f}};
    IN_SdlEvent(&flung);
    IN_SdlEvent(&flung);
    (void)InTest_Frame();
    IN_SdlEvent(&flung);
    (void)InTest_Frame();
    TEST_CHECK(IN_PadRead(0, &frame) == MOTECH_OK && isfinite(IN_ModernInputRead(0).mouse.x));
}

int main(void)
{
    TEST_CHECK(InTest_Engine() != nullptr);
    const MoTechPluginInfo info = IN_Plugin();
    TEST_CHECK(info.kind == MOTECH_PLUGIN_INPUT);
    (void)InTest_Frame();
    IN_SdlMouseCaptured(true);
    rate_loses_nothing(984);
    rate_loses_nothing(37);
    a_notch_waits_for_its_tick();
    a_quick_second_press_is_told();
    console_digits_pick_no_weapon();
    readers_refuse_bad_arguments();
    IN_Shutdown();
    InTest_Destroy();
    printf("input rates passed\n");
    return 0;
}
