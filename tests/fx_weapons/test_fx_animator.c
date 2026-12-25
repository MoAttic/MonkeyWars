/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The animator script and the fill mode: fades with no duration, a script that never waits, a word that is no opcode, and
 * the clamped fill colour. The real unit runs, the globals and the fatal exit are stood in here. */
#include "COMMON/EFFECTCONTRIBUTION.H"
#include "COMMON/RUNTIME_DECLARATIONS.H"
#include "RENDER/ANIMATION_FRAME_AND_RIBBON_VIEWS.H"
#include "PORT/GAME_FAIL.H"
#include "test_check.h"

#include <math.h>
#include <setjmp.h>
#include <string.h>

extern void Fx_UpdateAnimatorScript(Animator *animator);
extern void Fx_UpdateFillMode(void);

f32 g_frameElapsedTime = 1.0f;
f32 g_menuModelFillColor[5];
s32 g_menuModelFillEnabled;

static jmp_buf fatal;

_Noreturn void G_Fatal(const char *format, ...) {
    (void)format;
    longjmp(fatal, 1);
}

f32 Graphu64_RandomBetween(f32 low, f32 high) {
    return (low + high) * 0.5f;
}

/** Runs one update and tells whether it stopped the game. */
static bool stops_the_game(Animator *animator) {
    if (setjmp(fatal) != 0) {
        return true;
    }
    Fx_UpdateAnimatorScript(animator);
    return false;
}

static Animator start(f32 *script) {
    Animator animator;
    memset(&animator, 0, sizeof animator);
    animator.loop = script;
    animator.script = script;
    return animator;
}

static void test_fades(void) {
    static f32 value[] = {3, 2.0f, 4, 6.0f, 2.0f, 0};
    Animator animator = start(value);
    Test_Check(!stops_the_game(&animator) && animator.value == 2.0f && animator.mode == 4, "a value is set, then fades");
    Fx_UpdateAnimatorScript(&animator);
    Test_Check(animator.value == 4.0f, "half way after half the time");

    static f32 instant[] = {4, 6.0f, 0.0f, 0};
    animator = start(instant);
    Fx_UpdateAnimatorScript(&animator);
    g_frameElapsedTime = 0.0f;
    Fx_UpdateAnimatorScript(&animator);
    Test_Check(animator.value == 6.0f && !isnan(animator.value), "a fade with no duration ends at its target");

    static f32 colour[] = {6, 10.0f, 20.0f, 30.0f, 40.0f, 0.0f, 0};
    animator = start(colour);
    Fx_UpdateAnimatorScript(&animator);
    Fx_UpdateAnimatorScript(&animator);
    g_frameElapsedTime = 1.0f;
    Test_Check(animator.rgb[0] == 10.0f && animator.rgb[2] == 30.0f && animator.alpha == 40.0f, "a colour does the same");
}

/** A one second fade and the wait after it take the same time at a slow and a fast tick rate. */
static void test_tick_rates(void) {
    static const int rates[] = {37, 984};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        const int rate = rates[i];
        static f32 script[] = {4, 10.0f, 1.0f, 1, 1.0f, 3, 7.0f, 0};
        Animator animator = start(script);
        g_frameElapsedTime = 1.0f / (f32)rate;
        Fx_UpdateAnimatorScript(&animator); /* reads the fade */
        const int half = rate / 2;
        for (int tick = 0; tick < half; tick++) {
            Fx_UpdateAnimatorScript(&animator);
        }
        Test_Check(fabsf(animator.value - 10.0f * (f32)half / (f32)rate) < 0.01f, "the fade follows the clock");
        int ticks = half;
        while (animator.value != 7.0f && ticks < 3 * rate) {
            Fx_UpdateAnimatorScript(&animator);
            ++ticks;
        }
        Test_Check(ticks >= 2 * rate - 1 && ticks <= 2 * rate + 3, "the fade and the wait last two seconds");
    }
    g_frameElapsedTime = 1.0f;
}

static void test_broken_scripts(void) {
    static f32 spinning[] = {7, 0.0f, 8};
    Animator animator = start(spinning);
    Test_Check(stops_the_game(&animator), "a script that never waits stops the game instead of hanging it");

    static f32 unknown[] = {9.0f};
    animator = start(unknown);
    Test_Check(stops_the_game(&animator), "a word past the last opcode");

    static f32 negative[] = {-1.0f};
    animator = start(negative);
    Test_Check(stops_the_game(&animator), "a word under the first opcode");

    static f32 not_a_number[] = {NAN};
    animator = start(not_a_number);
    Test_Check(stops_the_game(&animator), "a word that is not a number");

    animator = start(0);
    animator.mode = 1;
    Test_Check(!stops_the_game(&animator), "a finished wait with no script reads nothing");
    Fx_UpdateAnimatorScript(0);
}

static void fill(f32 red, f32 alpha, f32 target) {
    g_menuModelFillColor[0] = red;
    g_menuModelFillColor[3] = alpha;
    g_menuModelFillColor[4] = target;
    g_menuModelFillEnabled = -1;
    Fx_UpdateFillMode();
}

static void test_fill_mode(void) {
    fill(300.0f, 0.0f, 255.0f);
    Test_Check(g_menuModelFillColor[0] == 255.0f && g_menuModelFillEnabled == 0, "no alpha and a full target is off");
    fill(-5.0f, 0.0f, 128.0f);
    Test_Check(g_menuModelFillColor[0] == 0.0f && g_menuModelFillColor[3] == 128.0f && g_menuModelFillEnabled == 1,
               "a target alone becomes the alpha");
    fill(NAN, 10.0f, 400.0f);
    Test_Check(g_menuModelFillColor[0] == 0.0f && g_menuModelFillEnabled == 3, "a full target over an alpha");
    fill(1.0f, 10.0f, 20.0f);
    Test_Check(g_menuModelFillEnabled == 6, "a part target over an alpha");
}

int main(void) {
    test_fades();
    test_tick_rates();
    test_broken_scripts();
    test_fill_mode();
    puts("fx_animator: ok");
    return 0;
}
