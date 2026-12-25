/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The relative mouse capture policy: captured only while a mouse exists and the window is focused and active with no menu,
 * console, pause or touch mode up, and released in every other one of the 128 states. The expected value is the plain
 * sentence of the rule, computed for each state, never a table. */
#include "input/in_look.h"

#include <stdio.h>

#include "test_check.h"

static int bit(unsigned state, unsigned index)
{
    return (int)((state >> index) & 1u);
}

static void every_state_follows_the_rule(void)
{
    int wrong = 0, captured = 0;
    for (unsigned state = 0; state < 128; ++state) {
        const bool has_mouse = bit(state, 0), focused = bit(state, 1), active = bit(state, 2), menu = bit(state, 3);
        const bool console = bit(state, 4), paused = bit(state, 5), touch = bit(state, 6);
        IN_LookCaptureSet(console, paused, touch);
        const MoTechCaptureDecision got = IN_LookCaptureDecide(has_mouse, focused, active, menu);
        const bool want = has_mouse && focused && active && !menu && !console && !paused && !touch;
        wrong += got.capture_relative != want;
        wrong += got.show_system_cursor != (has_mouse && !want);
        wrong += got.capture_relative && got.show_system_cursor;
        captured += got.capture_relative;
    }
    Test_Check(wrong == 0, "every one of the 128 states gives the decision of the rule");
    Test_Check(captured == 1, "exactly one state captures");
}

static void focus_loss_releases(void)
{
    IN_LookCaptureSet(false, false, false);
    Test_Check(IN_LookCaptureDecide(true, true, true, false).capture_relative, "a focused window with a mouse captures");
    Test_Check(!IN_LookCaptureDecide(true, false, true, false).capture_relative, "focus loss releases");
    Test_Check(!IN_LookCaptureDecide(true, true, false, false).capture_relative, "an inactive window releases");
    Test_Check(!IN_LookCaptureDecide(false, true, true, false).capture_relative, "no mouse never captures");
    Test_Check(IN_LookCaptureDecide(true, false, true, false).show_system_cursor, "a released mouse shows the cursor");
    Test_Check(!IN_LookCaptureDecide(false, false, false, false).show_system_cursor, "no mouse shows no cursor");
}

int main(void)
{
    every_state_follows_the_rule();
    focus_loss_releases();
    puts("capture_policy ok");
    return 0;
}
