/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The same player and the same pad at 30, 60, 120 and 240 steps a second. Walking, jumping and falling, the rhythm of a held
 * and a tapped button and the opening of a menu take as long and go as far at each rate, within the limits stated here. The
 * state handlers, the gravity, the pad reader and the menu motion are the game's own. */
#include "locomotion_rig.h"

#include "COMMON/FIXED_STEP.H"
#include "COMMON/ITEMRECAT20V1.H"
#include "motech/status.h"
#include "ui/mwui_transition.h"

#include <stdio.h>
#include <string.h>

extern void Control_CommitProfileInput(void *pad);
extern void Control_UpdateControllerInput(ControllerProfile *pad, s8 x, s8 y, u32 buttons);

static const int rates[] = {30, 60, 120, 240};
enum { RATES = sizeof rates / sizeof rates[0], BUTTON = 0x2000 };
static const double JUMP_HEIGHT_LIMIT = 0.0025;

/** The largest part by which a measure at one rate differs from the measure at 60 steps a second. */
static double spread(const char *what, const double measured[RATES]) {
    double worst = 0.0;
    (void)printf("%s:", what);
    for (int i = 0; i < RATES; i++) {
        worst = fmax(worst, fabs(measured[i] / measured[1] - 1.0));
        (void)printf(" %.4f at %d", measured[i], rates[i]);
    }
    (void)printf(", apart by %.2f percent\n", worst * 100.0);
    return worst;
}

static void check_walk(void) {
    double distance[RATES], speed[RATES];
    for (int i = 0; i < RATES; i++) {
        Rig *rig = Rig_Fresh(0);
        rig->in.lift = 1.0f;
        Rig_Run(rig, rates[i], 10.0f);
        const CVector3 at = Rig_Body(rig)->position0;
        distance[i] = hypot(at.x, at.z);
        speed[i] = rig->player.movementSpeed;
    }
    Test_Check(spread("walk of ten seconds, units", distance) < 0.01, "a walk goes as far at any tick rate");
    Test_Check(spread("top speed of a walk", speed) < 0.01, "a walk is as fast at any tick rate");
}

/** Flies a held jump or a side leap at each rate, from the ground to the ground. */
static void check_rise(bool leap) {
    double apex[RATES], air[RATES];
    for (int i = 0; i < RATES; i++) {
        Rig *rig = Rig_Fresh(0);
        rig->in.held = PRESS_JUMP;
        if (leap) {
            rig->in.strafe = rig->player.strafe = 1.0f;
            Rig_Enter(rig, STATE_LEAP);
            /* A state is entered inside a step, which then moves the player with no state time spent. */
            rig->player.stateTime = -Rig_Step(rates[i]);
        } else {
            rig->in.pressed = PRESS_JUMP;
        }
        apex[i] = 0.0;
        int ticks = 0;
        do {
            Rig_Tick(rig, rates[i]);
            apex[i] = fmax(apex[i], Rig_Body(rig)->position0.y);
            ticks++;
        } while ((Rig_Body(rig)->position0.y > 0.0f || apex[i] == 0.0) && ticks < 3 * rates[i]);
        Test_Check(ticks < 3 * rates[i], "the player lands");
        air[i] = (double)ticks / rates[i];
    }
    (void)spread(leap ? "height of a leap, units" : "height of a jump, units", apex);
    (void)spread(leap ? "air time of a leap, seconds" : "air time of a jump, seconds", air);
    for (int i = 0; i < RATES; i++) {
        Test_Check(fabs(apex[i] / apex[1] - 1.0) < JUMP_HEIGHT_LIMIT, "a jump or a leap is as high at any tick rate");
        Test_Check(fabs(air[i] - air[1]) < 1.0 / 30.0 + 1e-9, "a jump or a leap lasts as long to one cartridge frame");
    }
}

/** What a pad tells the game over a script of one button. */
typedef struct {
    int presses, repeats, doubles, shorts;
} Heard;

/** Holds the button during each span of seconds and counts what the game hears until the end. */
static Heard play(int hz, const double (*spans)[2], int count, double end) {
    static ControllerProfile pad;
    Heard heard = {0};
    memset(&pad, 0, sizeof pad);
    pad.connected = 1;
    g_tickSeconds = 1.0 / hz;
    for (int tick = 0; tick < (int)lround(end * hz); tick++) {
        /* The middle of the tick, so the edge of a span never falls on the edge of a tick. */
        const double now = (tick + 0.5) / hz;
        u32 down = 0;
        for (int i = 0; i < count; i++)
            down |= spans[i][0] <= now && now < spans[i][1] ? BUTTON : 0u;
        Control_UpdateControllerInput(&pad, 0, 0, down);
        Control_CommitProfileInput(&pad);
        const bool pressed = ((u32)pad.pressedButtons & (u32)BUTTON) != 0u;
        heard.presses += pressed;
        heard.repeats += !pressed && ((u32)pad.buttonState & (u32)BUTTON) != 0u;
        heard.shorts += ((u32)pad.history[0] & (u32)BUTTON) != 0u;
        heard.doubles += ((u32)pad.history[1] & (u32)BUTTON) != 0u;
    }
    return heard;
}

static void check_buttons(void) {
    static const double held[][2] = {{1.0, 6.0}};
    static const double quick[][2] = {{1.0, 1.1}, {1.4, 1.5}}, slow[][2] = {{1.0, 1.1}, {1.6, 1.7}};
    static const double longer[][2] = {{1.0, 1.2}};
    int repeats[RATES];
    for (int i = 0; i < RATES; i++) {
        const Heard hold = play(rates[i], held, 1, 7.0);
        repeats[i] = hold.repeats;
        (void)printf("a button held five seconds at %d: %d press, %d repeats\n", rates[i], hold.presses, hold.repeats);
        Test_Check(hold.presses == 1 && hold.shorts == 0, "a held button is one press");
        const Heard two = play(rates[i], quick, 2, 3.0), apart = play(rates[i], slow, 2, 3.0);
        Test_Check(two.presses == 2 && two.doubles == 1 && two.shorts == 2, "two quick taps are a double tap");
        Test_Check(apart.presses == 2 && apart.doubles == 0, "two slow taps are none");
        Test_Check(play(rates[i], longer, 1, 3.0).shorts == 0, "a fifth of a second is no short hold");
    }
    for (int i = 0; i < RATES; i++)
        Test_Check(abs(repeats[i] - repeats[1]) <= 1 && repeats[i] > 40, "a held button repeats as often at any tick rate");
    g_tickSeconds = 1.0 / 60.0;
}

/** The panels of a menu step on authored frames alone, so they open in a fifth of a second. */
static void check_menu(void) {
    for (int i = 0; i < RATES; i++) {
        MwuiTransition panel;
        Test_Check(mwui_transition_init(&panel, MWUI_MOTION_CALM) == MOTECH_OK &&
                       mwui_transition_open(&panel) == MWUI_EVENT_OPEN_SOUND,
                   "a panel starts");
        Game_AuthoredClockReset();
        int ticks = 0;
        while (panel.page.phase != MOTECH_UI_OPEN && ticks < rates[i]) {
            Game_AuthoredClockAdvance(1.0 / rates[i]);
            if (Game_AuthoredClockTake())
                (void)mwui_transition_step(&panel);
            ticks++;
        }
        (void)printf("a panel opens in %.4f seconds at %d\n", (double)ticks / rates[i], rates[i]);
        Test_Check(fabs((double)ticks / rates[i] - 0.2) < 1e-9, "a panel opens in a fifth of a second");
    }
    Game_AuthoredClockReset();
}

int main(void) {
    check_walk();
    check_rise(false);
    check_rise(true);
    check_buttons();
    check_menu();
    puts("rate_parity: ok at 30, 60, 120 and 240 steps a second");
    return 0;
}
