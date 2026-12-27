/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The keyboard state machines: movement and walk speed, the weapon wheel key modes. No SDL, no timing. */
#include "input/in_keyboard.h"
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "test_matrix.h"

static int failures, checks;
#define CHECK(x) do { ++checks; if (!(x)) { \
    printf("FAIL %s:%d: %s\n", __func__, __LINE__, #x); ++failures; } } while (0)

static IN_KeyboardTuning tuning(void)
{
    IN_KeyboardTuning t;
    IN_KeyboardDefaults(&t);
    return t;
}

static void defaults(void)
{
    const IN_KeyboardTuning t = tuning();
    CHECK(IN_KeyboardValid(&t));
    CHECK(t.walk_speed == 50 && t.wheel_key == IN_WHEEL_KEY_HOLD);
    CHECK(t.wheel_pick == IN_WHEEL_PICK_MOUSE && t.wheel_cursor_speed == 8 && t.number_keys == 1);
    CHECK(t.wheel_select == IN_WHEEL_SELECT_RELEASE);
    CHECK(IN_WheelCursorGain(&t) == 1.f);
    IN_KeyboardTuning bad = t;
    bad.walk_speed = 24;
    CHECK(!IN_KeyboardValid(&bad));
    bad = t;
    bad.walk_speed = 91;
    CHECK(!IN_KeyboardValid(&bad));
    bad = t;
    bad.wheel_key = 3;
    CHECK(!IN_KeyboardValid(&bad));
    bad = t;
    bad.wheel_cursor_speed = 0;
    CHECK(!IN_KeyboardValid(&bad));
    bad.wheel_cursor_speed = 33;
    CHECK(!IN_KeyboardValid(&bad));
    IN_KeyboardTuning fast = t;
    fast.wheel_cursor_speed = 16;
    CHECK(IN_WheelCursorGain(&fast) == 2.f);
    fast.wheel_cursor_speed = 1;
    CHECK(IN_WheelCursorGain(&fast) == 0.125f);
}

static void walk_hold(void)
{
    IN_KeyboardTuning t = tuning();
    CHECK(IN_WalkLevel(&t, 0, 80) == 80);
    CHECK(IN_WalkLevel(&t, 1, 80) == 40);
    CHECK(IN_WalkLevel(&t, 1, 80) == 40);
    CHECK(IN_WalkLevel(&t, 0, 80) == 80); /* let go, it runs again */
    t.walk_speed = 25;
    CHECK(IN_WalkLevel(&t, 1, 80) == 20);
    t.walk_speed = 90;
    CHECK(IN_WalkLevel(&t, 1, 80) == 72);
    t.walk_speed = 75;
    CHECK(IN_WalkLevel(&t, 1, 80) == 60);
}

/* The keys as a stick: full on one axis, on the unit circle between two, and never past it. */
static void move_keys(void)
{
    for (int x = -2; x <= 2; ++x)
        for (int y = -2; y <= 2; ++y) {
            const IN_KeyStick move = IN_KeyboardMove((float)x, (float)y);
            const float length = hypotf(move.x, move.y);
            CHECK(x == 0 && y == 0 ? length == 0.0f : fabsf(length - 1.0f) < 1e-6f);
            CHECK((move.x > 0) == (x > 0) && (move.x < 0) == (x < 0) && (move.y > 0) == (y > 0) && (move.y < 0) == (y < 0));
            CHECK(x == 0 || y == 0 || abs(x) != abs(y) || fabsf(fabsf(move.x) - fabsf(move.y)) < 1e-6f);
        }
}

static IN_WheelStep step(IN_WheelKey *w, const IN_KeyboardTuning *t, int key, int click, int cancel)
{
    return IN_WheelKeyStep(w, t, key, click, cancel);
}

static void wheel_hold_release(void)
{
    const IN_KeyboardTuning t = tuning();
    IN_WheelKey w = {0};
    IN_WheelStep s = step(&w, &t, 0, 0, 0);
    CHECK(!s.held && !s.cancel);
    s = step(&w, &t, 1, 0, 0);
    CHECK(s.held && !s.cancel && !s.click_used);
    s = step(&w, &t, 1, 0, 0);
    CHECK(s.held);
    s = step(&w, &t, 1, 1, 0); /* a click picks nothing on release select */
    CHECK(s.held && !s.click_used);
    s = step(&w, &t, 0, 0, 0); /* release picks */
    CHECK(!s.held && !s.cancel);
    s = step(&w, &t, 0, 0, 0);
    CHECK(!s.held && !s.cancel);
}

static void wheel_hold_click(void)
{
    IN_KeyboardTuning t = tuning();
    t.wheel_select = IN_WHEEL_SELECT_CLICK;
    IN_WheelKey w = {0};
    CHECK(step(&w, &t, 1, 0, 0).held);
    IN_WheelStep s = step(&w, &t, 1, 1, 0); /* the click picks */
    CHECK(!s.held && !s.cancel && s.click_used);
    s = step(&w, &t, 1, 0, 0); /* key still down: stays shut */
    CHECK(!s.held);
    s = step(&w, &t, 0, 0, 0);
    CHECK(!s.held && !s.cancel);
    CHECK(step(&w, &t, 1, 0, 0).held); /* a new press opens again */
    s = step(&w, &t, 0, 0, 0); /* release without a click cancels */
    CHECK(!s.held && s.cancel);
}

static void wheel_toggle(void)
{
    IN_KeyboardTuning t = tuning();
    t.wheel_key = IN_WHEEL_KEY_TOGGLE;
    IN_WheelKey w = {0};
    CHECK(step(&w, &t, 1, 0, 0).held);
    CHECK(step(&w, &t, 1, 0, 0).held); /* still down, no edge */
    CHECK(step(&w, &t, 0, 0, 0).held); /* release keeps it open */
    CHECK(step(&w, &t, 0, 0, 0).held);
    IN_WheelStep s = step(&w, &t, 1, 0, 0); /* second press picks */
    CHECK(!s.held && !s.cancel && !s.click_used);
    CHECK(!step(&w, &t, 1, 0, 0).held); /* held down: does not reopen */
    CHECK(!step(&w, &t, 0, 0, 0).held);

    CHECK(step(&w, &t, 1, 0, 0).held);
    CHECK(step(&w, &t, 0, 0, 0).held);
    s = step(&w, &t, 0, 1, 0); /* click picks */
    CHECK(!s.held && !s.cancel && s.click_used);

    CHECK(step(&w, &t, 1, 0, 0).held);
    CHECK(step(&w, &t, 0, 0, 0).held);
    s = step(&w, &t, 0, 0, 1); /* escape cancels */
    CHECK(!s.held && s.cancel && !s.click_used);
    CHECK(!step(&w, &t, 0, 0, 0).held);
}

static void wheel_cancel_and_off(void)
{
    IN_KeyboardTuning t = tuning();
    IN_WheelKey w = {0};
    CHECK(step(&w, &t, 1, 0, 0).held);
    IN_WheelStep s = step(&w, &t, 1, 0, 1); /* escape in hold mode */
    CHECK(!s.held && s.cancel);
    CHECK(!step(&w, &t, 1, 0, 0).held); /* key still down: stays shut */
    CHECK(!step(&w, &t, 0, 0, 0).held);
    CHECK(step(&w, &t, 1, 0, 0).held);

    t.wheel_key = IN_WHEEL_KEY_OFF; /* turning it off while open closes it as a cancel */
    s = step(&w, &t, 1, 0, 0);
    CHECK(!s.held && s.cancel);
    s = step(&w, &t, 1, 0, 0);
    CHECK(!s.held && !s.cancel);
    CHECK(!step(&w, &t, 0, 0, 0).held);
    CHECK(!step(&w, &t, 1, 1, 0).held);
}

static void bad_tuning_and_large_run(void)
{
    IN_KeyboardTuning t = tuning();
    CHECK(!IN_KeyboardValid(NULL));
    CHECK(IN_WalkLevel(&t, 1, INT_MAX) == INT_MAX / 2);
    CHECK(IN_WalkLevel(&t, 1, INT_MIN) == INT_MIN / 2);
    t.walk_speed = INT_MAX; /* a speed out of range does not walk */
    CHECK(IN_WalkLevel(&t, 1, 80) == 80);
}

/* One press held for a second walks on every tick and opens the wheel once at every rate, 37 Hz and 984 Hz included. */
static void press_is_one_edge_at_every_rate(void)
{
    IN_KeyboardTuning t = tuning();
    t.wheel_key = IN_WHEEL_KEY_TOGGLE;
    for (size_t r = 0; r < TEST_MATRIX_RATE_COUNT; ++r) {
        IN_WheelKey wheel = {0};
        for (unsigned i = 0; i < test_matrix_rates[r].hz; ++i) {
            CHECK(IN_WalkLevel(&t, 1, 80) == 40);
            CHECK(step(&wheel, &t, 1, 0, 0).held);
        }
    }
}

int main(void)
{
    bad_tuning_and_large_run();
    press_is_one_edge_at_every_rate();
    defaults();
    walk_hold();
    move_keys();
    wheel_hold_release();
    wheel_hold_click();
    wheel_toggle();
    wheel_cancel_and_off();
    printf("%d checks, %d failures\n", checks, failures);
    return failures != 0;
}
