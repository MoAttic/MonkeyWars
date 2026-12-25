/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The menu lifecycle (code/ui/mwui_transition.c): the cartridge's open and close curves, reversals and the blend between
 * two ticks. */
#include "ui/mwui_transition.h"
#include "test_check.h"
#include <math.h>
#include <stddef.h>

static int near(float a, float b)
{
    return fabsf(a - b) < 1e-4f;
}

static void opening_curve(void)
{
    MwuiTransition t;
    mwui_transition_init(&t);
    Test_Check(t.state == MWUI_CLOSED && t.x == 0.0f && near(t.y, 0.05f) && !mwui_transition_visible(&t), "a panel starts closed and unseen");
    Test_Check(mwui_transition_step(&t) == 0 && t.state == MWUI_CLOSED, "a closed panel does not move");
    Test_Check(mwui_transition_open(&t) == MWUI_EVENT_OPEN_SOUND && t.state == MWUI_OPENING && mwui_transition_visible(&t),
               "opening plays the open sound and shows the panel");
    Test_Check(mwui_transition_open(&t) == 0, "a second open asks for no second sound");
    const float x[7] = {1.0f / 3.0f, 2.0f / 3.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    const float y[7] = {0.05f, 0.05f, 0.05f, 0.05f + 1.0f / 3.0f, 0.05f + 2.0f / 3.0f, 1.2f, 1.0f};
    int events = 0, ticks = 0;
    for (; ticks < 7; ticks++) {
        events = mwui_transition_step(&t);
        Test_Check(near(t.x, x[ticks]) && near(t.y, y[ticks]), "each tick of the opening follows the cartridge's curve");
    }
    Test_Check(events == MWUI_EVENT_OPENED && t.state == MWUI_OPEN && ticks == MWUI_OPEN_TICKS, "the opening ends on its seventh tick");
    Test_Check(mwui_transition_step(&t) == 0 && t.state == MWUI_OPEN && near(t.x, 1.0f) && near(t.y, 1.0f),
               "an open panel stays at full extent");
}

static void closing_curve(void)
{
    MwuiTransition t;
    mwui_transition_show(&t);
    Test_Check(t.state == MWUI_OPEN && near(t.x, 1.0f) && near(t.y, 1.0f), "a shown panel is open at full extent");
    Test_Check(mwui_transition_close(&t) == MWUI_EVENT_CLOSE_SOUND && t.state == MWUI_CLOSING, "closing plays the close sound");
    Test_Check(mwui_transition_close(&t) == 0, "a second close asks for no second sound");
    const float x[7] = {1.0f, 1.0f, 1.0f, 2.0f / 3.0f, 1.0f / 3.0f, 0.0f, 0.0f};
    const float y[7] = {2.0f / 3.0f, 1.0f / 3.0f, 0.05f, 0.05f, 0.05f, 0.05f, 0.05f};
    int events = 0, ticks = 0;
    for (; ticks < 7; ticks++) {
        events = mwui_transition_step(&t);
        Test_Check(near(t.x, x[ticks]) && near(t.y, y[ticks]), "each tick of the closing follows the cartridge's curve");
    }
    Test_Check(events == MWUI_EVENT_CLOSED && t.state == MWUI_CLOSED && ticks == MWUI_CLOSE_TICKS && !mwui_transition_visible(&t),
               "the closing ends on its seventh tick and the panel is gone");
    Test_Check(mwui_transition_close(&t) == 0, "a closed panel asks for no close sound");
    Test_Check(mwui_transition_open(&t) == MWUI_EVENT_OPEN_SOUND && near(t.y, 0.05f) && t.x == 0.0f,
               "a closed panel opens again from the start");
}

static void reversals_never_jump(void)
{
    MwuiTransition t;
    mwui_transition_init(&t);
    mwui_transition_open(&t);
    mwui_transition_step(&t);
    mwui_transition_step(&t);
    const float before = t.x;
    Test_Check(mwui_transition_close(&t) == MWUI_EVENT_CLOSE_SOUND, "an opening can be turned into a closing");
    mwui_transition_step(&t);
    Test_Check(t.x <= before + 1e-6f && t.x >= before - 1.0f / 3.0f - 1e-4f, "the closing carries on from where the opening stood");
    mwui_transition_open(&t);
    const float mid = t.x;
    mwui_transition_step(&t);
    Test_Check(t.x >= mid && t.x <= mid + 1.0f / 3.0f + 1e-4f, "an opening after that carries on from there");
    /* A closing in the overshoot tick shrinks y from 1.2. */
    mwui_transition_init(&t);
    mwui_transition_open(&t);
    for (int i = 0; i < 6; i++)
        mwui_transition_step(&t);
    Test_Check(near(t.y, 1.2f), "the opening passes the target on its sixth tick");
    mwui_transition_close(&t);
    mwui_transition_step(&t);
    Test_Check(near(t.y, 1.2f - 1.0f / 3.0f), "a closing from the overshoot steps y down by a third");
    int guard = 0;
    while (t.state != MWUI_CLOSED && guard++ < 40)
        mwui_transition_step(&t);
    Test_Check(t.state == MWUI_CLOSED, "every closing ends");
    /* x above its target steps down by the retreat step. */
    mwui_transition_init(&t);
    t.state = MWUI_OPENING;
    t.x = 1.05f;
    mwui_transition_step(&t);
    Test_Check(near(t.x, 1.04f), "an x past the target steps back by the cartridge's retreat step");
    /* x below zero steps up while closing. */
    t.state = MWUI_CLOSING;
    t.x = -0.5f;
    t.y = 0.05f;
    mwui_transition_step(&t);
    Test_Check(near(t.x, -0.49f), "an x below zero steps up by the cartridge's step");
    /* x and y already at the target end the opening. */
    t.state = MWUI_OPENING;
    t.x = 1.0f;
    t.y = 1.0f;
    Test_Check(mwui_transition_step(&t) == MWUI_EVENT_OPENED && t.state == MWUI_OPEN, "a panel already at the target ends its opening");
}

/* A render between two menu ticks blends the step at any render rate, from 30 to 984 Hz and at odd rates alike. */
static void render_blend_is_continuous(void)
{
    MwuiTransition t, before;
    mwui_transition_init(&t);
    mwui_transition_open(&t);
    const double rates[] = {30.0, 37.0, 60.0, 120.0, 240.0, 984.0};
    for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
        const unsigned renders = (unsigned)(rates[r] / 30.0 + 0.5); /* renders inside one menu tick of 1 / 30 s */
        before = t;
        mwui_transition_step(&t);
        float last = before.x;
        for (unsigned i = 1; i <= renders; ++i) {
            const double phase = (double)i / (double)renders;
            const MwuiTransition shown = mwui_transition_at(&before, &t, phase);
            Test_Check(shown.state == t.state, "a blend keeps the newest state");
            Test_Check(shown.x + 1e-5f >= last || t.x < before.x, "a blend never steps back");
            Test_Check(fabsf(shown.x - last) <= fabsf(t.x - before.x) / (float)renders + 1e-4f, "a blend moves one share a render");
            last = shown.x;
        }
        Test_Check(near(last, t.x), "the last render of a tick shows the newest tick");
    }
    const MwuiTransition a = {MWUI_OPEN, 0.0f, 0.0f}, b = {MWUI_OPEN, 1.0f, 1.0f};
    Test_Check(near(mwui_transition_at(&a, &b, 0.25).x, 0.25f) && near(mwui_transition_at(&a, &b, -4.0).x, 0.0f) &&
                   near(mwui_transition_at(&a, &b, 9.0).y, 1.0f) && near(mwui_transition_at(&a, &b, NAN).x, 0.0f),
               "the phase is clamped and a bad one counts as 0");
}

/* A broken fraction never stalls a curve or reaches the picture. */
static void broken_fractions_end(void)
{
    const float bad[] = {NAN, INFINITY, -INFINITY, 1e30f, -1e30f};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        for (int closing = 0; closing < 2; ++closing) {
            MwuiTransition t = {closing ? MWUI_CLOSING : MWUI_OPENING, bad[i], bad[i]};
            const MwuiTransition shown = mwui_transition_at(&t, &t, 0.5);
            Test_Check(isfinite(shown.x) && isfinite(shown.y), "a blend of a broken state is a number");
            int ticks = 0;
            while (t.state != (closing ? MWUI_CLOSED : MWUI_OPEN) && ticks < 40) {
                mwui_transition_step(&t);
                ticks++;
            }
            Test_Check(ticks <= MWUI_OPEN_TICKS && isfinite(t.x) && isfinite(t.y), "the curve ends in its own ticks");
        }
    }
    mwui_transition_init(NULL);
    mwui_transition_show(NULL);
    Test_Check(mwui_transition_open(NULL) == 0 && mwui_transition_close(NULL) == 0 && mwui_transition_step(NULL) == 0 &&
                   !mwui_transition_visible(NULL) && mwui_transition_at(NULL, NULL, 0.5).state == MWUI_CLOSED,
               "no panel does nothing");
}

int main(void)
{
    broken_fractions_end();
    render_blend_is_continuous();
    opening_curve();
    closing_curve();
    reversals_never_jump();
    return 0;
}
