/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_menu_parity.c
 * @brief The first menu after the press prompt: its opening runs at the cartridge's own speed, is drawn at the render rate,
 *        and its text is the archive Font 0 with the archive measure rule.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../../../tests/test_matrix.h"
#include "../mwui_theme.h"
#include "../mwui_transition.h"
#include "../ui_text.h"
#include "COMMON/FIXED_STEP.H"
#include "motech/status.h"

/** The opening of a panel takes the original's six ticks and the main menu's five: no speedup and no slow down. */
static void check_open_speed(void)
{
    MwuiTransition t;
    Test_Check(mwui_transition_init(&t, MWUI_MOTION_EXPAND) == MOTECH_OK, "a panel starts");
    Test_Check(mwui_transition_open(&t) == MWUI_EVENT_OPEN_SOUND, "the opening sounds");
    int ticks = 0;
    unsigned events = 0u;
    while (t.page.phase != MOTECH_UI_OPEN && ticks < 32) {
        events |= (unsigned)mwui_transition_step(&t);
        ticks++;
    }
    Test_Check(ticks == MWUI_OPEN_TICKS && ticks == 6, "the opening takes six built frames, as the original's");
    Test_Check((events & (unsigned)MWUI_EVENT_OPENED) != 0u && mwui_transition_pose(&t).x == 1.0f && mwui_transition_pose(&t).y == 1.0f, "it lands at full extent");
    /* 6 built frames of two steps at 60 a second is 200 ms: the opening is not run in less */
    Test_Check(fabs((double)ticks * (double)GAME_TICKS_PER_FRAME / GAME_TICK_HZ - 12.0 / 60.0) < 1e-9, "200 ms at 60 steps");
    Test_Check(mwui_transition_init(&t, MWUI_MOTION_UNFOLD) == MOTECH_OK && mwui_transition_open(&t) == MWUI_EVENT_OPEN_SOUND,
               "a calm panel starts with the same cue");
    float tallest = 0.0f;
    for (ticks = 0; t.page.phase != MOTECH_UI_OPEN && ticks < 32; ticks++) {
        (void)mwui_transition_step(&t);
        tallest = fmaxf(tallest, mwui_transition_pose(&t).y);
    }
    Test_Check(ticks == MWUI_UNFOLD_TICKS && ticks == 5 && tallest == 1.0f, "a calm panel opens in five and never past its size");
    Test_Check(mwui_transition_hold_ticks(&t) == MWUI_SWITCH_HOLD_TICKS, "it holds the rock as long as any panel");
}

/**
 * Draws the opening at 60 renders a second and at 144: each render reads the panel at its own phase of the built frame, so
 * the extent changes on every render and never steps at 30 a second, and it never runs ahead of the newest built frame.
 */
static void check_open_at_render_rate(void)
{
    static const double rates[] = {60.0, 144.0, 240.0, 360.0, 984.0};
    for (size_t k = 0; k < sizeof rates / sizeof rates[0]; k++) {
        MwuiTransition before, now;
        Test_Check(mwui_transition_init(&now, MWUI_MOTION_EXPAND) == MOTECH_OK, "a panel starts");
        (void)mwui_transition_open(&now);
        before = now;
        const double built_seconds = (double)GAME_TICKS_PER_FRAME / GAME_TICK_HZ;
        const double render_dt = 1.0 / rates[k];
        double clock = 0.0;
        int renders = 0, repeats = 0;
        float last_x = -1.0f;
        while (now.page.phase != MOTECH_UI_OPEN) {
            before = now;
            (void)mwui_transition_step(&now);
            const double start = clock;
            while (clock < start + built_seconds - 1e-9) {
                const double steps = floor((clock - start) * 60.0 + 1e-9);
                const double phase = Game_FramePhase((uint32_t)steps, (clock - start) * 60.0 - steps);
                const MwuiPose shown = mwui_transition_at(&before, &now, phase);
                const float from = mwui_transition_pose(&before).x, to = mwui_transition_pose(&now).x;
                const float lo = fminf(from, to), hi = fmaxf(from, to);
                Test_Check(shown.x >= lo - 1e-6f && shown.x <= hi + 1e-6f, "a render stays between two built frames");
                if (from != to) {
                    renders++;
                    repeats += shown.x == last_x;
                    last_x = shown.x;
                }
                clock += render_dt;
            }
        }
        /* the x growth is three built frames, 100 ms: 6 renders at 60 a second, at least as many at any higher rate */
        Test_Check(renders >= 6, "the first third of the opening is drawn at every render");
        Test_Check(repeats == 0, "no two renders of a growing panel show the same extent: the opening is not capped at 30");
        Test_Check(mwui_transition_pose(&now).x == 1.0f && mwui_transition_pose(&now).y == 1.0f, "the opening ends at the cartridge's extent");
    }
}

/** Game_FramePhase never runs ahead: it reaches 1 at the next build and rises on each render in between. */
static void check_phase_is_continuous(void)
{
    double last = -1.0;
    for (int r = 0; r <= 8; r++) {
        const double alpha = (double)(r % 4) / 4.0;
        const double phase = Game_FramePhase((uint32_t)(r / 4), alpha);
        Test_Check(phase >= last - 1e-12, "the phase never steps back inside a built frame");
        Test_Check(phase >= 0.0 && phase <= 1.0, "the phase stays in 0 to 1");
        if (r % 4)
            last = phase;
    }
    Test_Check(Game_FramePhase(0, 0.0) == 0.0 && Game_FramePhase(2, 0.0) == 1.0,
               "the phase runs from 0 on the build to 1 when the next frame is due");
}

/** A phase that is not a number or out of range stays between the two built frames, and a missing frame is closed. */
static void check_hostile_phase(void)
{
    MwuiTransition shut, open;
    Test_Check(mwui_transition_init(&shut, MWUI_MOTION_EXPAND) == MOTECH_OK &&
                   mwui_transition_init(&open, MWUI_MOTION_EXPAND) == MOTECH_OK,
               "two panels start");
    mwui_transition_show(&open);
    static const double phases[] = {(double)NAN, -(double)INFINITY, -1.0, 2.0, (double)INFINITY};
    for (size_t i = 0; i < sizeof phases / sizeof phases[0]; i++) {
        const MwuiPose end = mwui_transition_pose(phases[i] > 1.0 ? &open : &shut);
        const MwuiPose shown = mwui_transition_at(&shut, &open, phases[i]);
        Test_Check(fabsf(shown.x - end.x) < 1e-6f && fabsf(shown.y - end.y) < 1e-6f, "the phase is clamped");
    }
    Test_Check(!mwui_transition_at(nullptr, &open, 0.5).visible && !mwui_transition_at(&shut, nullptr, 0.5).visible,
               "a missing frame reads closed");
    Test_Check(Game_FramePhase(0, (double)NAN) == 0.0 && Game_FramePhase(0, -1.0) == 0.0 &&
                   Game_FramePhase(UINT32_MAX, (double)INFINITY) == 1.0,
               "the frame phase stays in 0 to 1");
}

/**
 * The archive Font 0 rule: a line is the sum of its glyph widths plus the letter spacing once between each pair, no pair
 * kerning, scaled by the glyph box height over the line height.
 */
static void check_font_parity(void)
{
    enum { CELL = 24, SPACING = 2 };
    static uint8_t px[(UI_FONT_COLUMNS * CELL) * (UI_FONT_ROWS * CELL) * 4];
    memset(px, 255, sizeof px);
    const MoTechImage atlas = {UI_FONT_COLUMNS * CELL, UI_FONT_ROWS * CELL, px};
    const MoTechImage *const banks[1] = {&atlas};
    UI_FontMetrics metrics;
    memset(&metrics, 0, sizeof metrics);
    for (unsigned i = 0; i < UI_FONT_COUNT; i++)
        metrics.widths[i] = (int8_t)(8 + (i % 13));
    metrics.letter_spacing = SPACING;
    metrics.line_height = CELL;
    metrics.bank_count = 1;
    UI_Font font;
    Test_Check(UI_FontInit(&font, banks, &metrics) == MOTECH_OK && font.cell_h == CELL, "the archive grid is 24 pixel cells");
    static const char *const labels[] = {"ENTER TRIALS", "MULTIPLAYER", "PLAYER STATS", "OPTIONS", "QUIT GAME", "ATTACK",
                                         "LTD"};
    for (size_t i = 0; i < sizeof labels / sizeof labels[0]; i++) {
        float expect = 0.0f;
        size_t length = 0;
        for (const char *c = labels[i]; *c; c++, length++)
            expect += (float)metrics.widths[(unsigned char)*c - UI_FONT_FIRST];
        expect += (float)(SPACING * (int)(length - 1));
        Test_Check(fabsf(UI_TextMeasure(&font, labels[i], (float)font.cell_h) - expect) < 1e-3f,
                   "a menu label measures as the sum of the archive widths and the letter spacing");
    }
    Test_Check(fabsf(UI_TextMeasure(&font, "ATTACK", (float)CELL) - UI_TextMeasure(&font, "AXXACK", (float)CELL) +
                     (float)(metrics.widths['X' - UI_FONT_FIRST] * 2 - metrics.widths['T' - UI_FONT_FIRST] * 2)) < 1e-3f,
               "the pairs AT and LT take no kerning");
    /* a glyph box of twice the line height draws every archive pixel twice as big */
    Test_Check(fabsf(UI_TextMeasure(&font, "A", 48.0f) - 2.0f * (float)metrics.widths['A' - UI_FONT_FIRST]) < 1e-3f,
               "the glyph scale follows the glyph box height over the line height");
    static const float heights[] = {0.0f, -24.0f, NAN, INFINITY};
    for (size_t i = 0; i < sizeof heights / sizeof heights[0]; i++)
        Test_Check(UI_TextMeasure(&font, "A", heights[i]) < 0.0f, "an impossible glyph height measures nothing");
    Test_Check(UI_TextMeasure(nullptr, "A", 24.0f) < 0.0f && UI_TextMeasure(&font, nullptr, 24.0f) < 0.0f,
               "a missing font or line measures nothing");
}

/** One tick of the oracle of a screen change: the lifecycle the panel stands at before the tick and after it. */
typedef struct SwitchTick {
    MwuiTransition before, now;
} SwitchTick;

/**
 * Builds the 13 ticks of a screen change from the original's curve: a close of an open panel, a hold, an open.
 * @param ticks receives MWUI_CLOSE_TICKS + MWUI_SWITCH_HOLD_TICKS + MWUI_OPEN_TICKS ticks
 * @return the count
 */
static int switch_ticks(SwitchTick *ticks)
{
    MwuiTransition now;
    Test_Check(mwui_transition_init(&now, MWUI_MOTION_EXPAND) == MOTECH_OK, "a panel starts");
    mwui_transition_show(&now);
    Test_Check(mwui_transition_close(&now) == MWUI_EVENT_CLOSE_SOUND, "the change starts with the closing cue");
    int n = 0;
    for (int i = 0; i < MWUI_CLOSE_TICKS; ++i, ++n) {
        ticks[n].before = now;
        (void)mwui_transition_step(&now);
        ticks[n].now = now;
    }
    Test_Check(now.page.phase == MOTECH_UI_CLOSED && mwui_transition_pose(&now).x == 0.0f, "the closing ends in six ticks with no width");
    for (int i = 0; i < MWUI_SWITCH_HOLD_TICKS; ++i, ++n)
        ticks[n] = (SwitchTick){now, now};
    MwuiTransition opening;
    Test_Check(mwui_transition_init(&opening, MWUI_MOTION_EXPAND) == MOTECH_OK, "a panel starts");
    Test_Check(mwui_transition_open(&opening) == MWUI_EVENT_OPEN_SOUND, "the change ends with the opening cue");
    now = opening;
    (void)mwui_transition_step(&now);
    ticks[n++] = (SwitchTick){opening, now};
    for (int i = 1; i < MWUI_OPEN_TICKS; ++i, ++n) {
        ticks[n].before = now;
        (void)mwui_transition_step(&now);
        ticks[n].now = now;
    }
    Test_Check(now.page.phase == MOTECH_UI_OPEN && mwui_transition_pose(&now).x == 1.0f &&
                   mwui_transition_pose(&now).y == 1.0f, "the opening ends in six ticks at full extent");
    return n;
}

/**
 * Draws the whole screen change at one render rate: each render reads the extent at its own phase of the built frame, never
 * outside the two ticks it stands between, and the change spans 13 built frames of two steps, 433 ms.
 * @param rate the render rate
 * @param user the ticks of the change
 * @return 0 when every check passes
 */
static int check_switch_render_rate(const TestMatrixRate *rate, void *user)
{
    const SwitchTick *ticks = user;
    const int span = MWUI_CLOSE_TICKS + MWUI_SWITCH_HOLD_TICKS + MWUI_OPEN_TICKS;
    const double built_seconds = (double)GAME_TICKS_PER_FRAME / GAME_TICK_HZ;
    const double total = (double)span * built_seconds;
    const double dt = TestMatrix_FrameSeconds(rate);
    int renders = 0;
    for (; (double)renders * dt < total - 1e-9; ++renders) {
        const double clock = (double)renders * dt;
        const int k = (int)floor(clock / built_seconds + 1e-9);
        const double into = clock - (double)k * built_seconds;
        const double steps = floor(into * GAME_TICK_HZ + 1e-9);
        const double phase = Game_FramePhase((uint32_t)steps, into * GAME_TICK_HZ - steps);
        const MwuiPose shown = mwui_transition_at(&ticks[k].before, &ticks[k].now, phase);
        const MwuiPose from = mwui_transition_pose(&ticks[k].before), to = mwui_transition_pose(&ticks[k].now);
        const float xlo = fminf(from.x, to.x), xhi = fmaxf(from.x, to.x);
        const float ylo = fminf(from.y, to.y), yhi = fmaxf(from.y, to.y);
        Test_Check(shown.x >= xlo - 1e-6f && shown.x <= xhi + 1e-6f && shown.y >= ylo - 1e-6f && shown.y <= yhi + 1e-6f,
                   "no render shows an extent outside the two ticks it stands between");
    }
    /* renders in 433 ms at the rate: the render rate is not capped at the 30 a second the ticks run at */
    Test_Check(fabs((double)renders - total * (double)rate->hz) <= 1.0 + 1e-9,
               "the change is drawn at every render of its 433 ms");
    return 0;
}

/**
 * Checks the screen change of the original: a close, a hold, an open, 13 built frames, 433 ms, at every render rate.
 */
static void check_screen_change(void)
{
    SwitchTick ticks[MWUI_CLOSE_TICKS + MWUI_SWITCH_HOLD_TICKS + MWUI_OPEN_TICKS];
    Test_Check(switch_ticks(ticks) == 13, "a screen change is 6 + 1 + 6 built frames");
    Test_Check(MWUI_SWITCH_HOLD_TICKS > 0 && MWUI_SOUND_MOVE == 3713 && MWUI_SOUND_LEAVE == 3700 &&
                   MWUI_SOUND_CLOSE == 3702 && MWUI_SOUND_OPEN == 3703,
               "the cues are the cartridge's own ids");
    /* the close mirrors the open: y falls 1, 2/3, 1/3, 0.05, then x falls 2/3, 1/3, 0 */
    static const float y_after[MWUI_CLOSE_TICKS] = {2.0f / 3.0f, 1.0f / 3.0f, 0.05f, 0.05f, 0.05f, 0.05f};
    static const float x_after[MWUI_CLOSE_TICKS] = {1.0f, 1.0f, 1.0f, 2.0f / 3.0f, 1.0f / 3.0f, 0.0f};
    /* the last tick leaves nothing to draw */
    for (int i = 0; i < MWUI_CLOSE_TICKS - 1; ++i)
        Test_Check(fabsf(mwui_transition_pose(&ticks[i].now).y - y_after[i]) < 1e-5f &&
                       fabsf(mwui_transition_pose(&ticks[i].now).x - x_after[i]) < 1e-5f,
                   "the close shrinks the height by a third a tick, then the width");
    Test_Check(TestMatrix_EachRate(check_switch_render_rate, ticks) == 0, "the change draws smoothly at every matrix rate");
    /* the change spans the same 433 ms however it is drawn: derived from the fixed step, not from a render rate */
    const double seconds = 13.0 * (double)GAME_TICKS_PER_FRAME / GAME_TICK_HZ;
    Test_Check(fabs(seconds - 13.0 * 2.0 / 60.0) < 1e-12 && fabs(seconds * 1000.0 - 433.3333333) < 1e-5,
               "a screen change takes 433 ms at the 2 step frame");
}

/**
 * Runs the first menu parity checks.
 * @return 0 when every check passes
 */
int main(void)
{
    check_screen_change();
    check_open_speed();
    check_open_at_render_rate();
    check_phase_is_continuous();
    check_hostile_phase();
    check_font_parity();
    return 0;
}
