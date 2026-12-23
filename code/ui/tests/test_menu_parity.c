/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_menu_parity.c
 * @brief The first menu after the press prompt: its opening runs at the cartridge's own speed, is drawn at the render rate,
 *        and its text is the Sprite 2 font with the cartridge's advance and a gold gradient.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../mwui_theme.h"
#include "../mwui_transition.h"
#include "../ui_text.h"
#include "COMMON/FRAMETIMING_RATE.H"

/** Brightness of an 0xAARRGGBB color, the plain sum of its channels. */
static int bright(uint32_t argb)
{
    return (int)((argb >> 16) & 0xFFu) + (int)((argb >> 8) & 0xFFu) + (int)(argb & 0xFFu);
}

/** The opening of the main menu takes the cartridge's seven ticks: no speedup and no slow down. */
static void check_open_speed(void)
{
    MwuiTransition t;
    mwui_transition_init(&t);
    Test_Check(mwui_transition_open(&t) == MWUI_EVENT_OPEN_SOUND, "the opening sounds");
    int ticks = 0;
    int events = 0;
    while (t.state != MWUI_OPEN && ticks < 32) {
        events |= mwui_transition_step(&t);
        ticks++;
    }
    Test_Check(ticks == MWUI_OPEN_TICKS && ticks == 7, "the opening takes seven built frames, as the cartridge's");
    Test_Check((events & MWUI_EVENT_OPENED) != 0 && t.x == 1.0f && t.y == 1.0f, "it lands at full extent");
    /* 7 built frames of two retraces at 60 a second is 233 ms: the opening is not run in less */
    Test_Check(fabs((double)ticks * (double)GAME_FRAME_MIN_RETRACES / 60.0 - 14.0 / 60.0) < 1e-9, "233 ms at 60 retraces");
}

/**
 * Draws the opening at 60 renders a second and at 144: each render reads the panel at its own phase of the built frame, so
 * the extent changes on every render and never steps at 30 a second, and it never runs ahead of the newest built frame.
 */
static void check_open_at_render_rate(void)
{
    static const double rates[] = {60.0, 144.0, 240.0};
    for (size_t k = 0; k < sizeof rates / sizeof rates[0]; k++) {
        MwuiTransition before, now;
        mwui_transition_init(&now);
        (void)mwui_transition_open(&now);
        before = now;
        const double built_seconds = (double)GAME_FRAME_MIN_RETRACES / 60.0;
        const double render_dt = 1.0 / rates[k];
        double clock = 0.0;
        int renders = 0, repeats = 0;
        float last_x = -1.0f;
        while (now.state != MWUI_OPEN) {
            before = now;
            (void)mwui_transition_step(&now);
            const double start = clock;
            while (clock < start + built_seconds - 1e-9) {
                const double retraces = floor((clock - start) * 60.0 + 1e-9);
                const double phase = Game_FramePhase((uint32_t)retraces, 1u, 0u, (clock - start) * 60.0 - retraces);
                const MwuiTransition shown = mwui_transition_at(&before, &now, phase);
                const float lo = fminf(before.x, now.x), hi = fmaxf(before.x, now.x);
                Test_Check(shown.x >= lo - 1e-6f && shown.x <= hi + 1e-6f, "a render stays between two built frames");
                if (before.x != now.x) {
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
        Test_Check(now.x == 1.0f && now.y == 1.0f, "the opening ends at the cartridge's extent");
    }
}

/** Game_FramePhase never runs ahead: it reaches 1 at the next build and rises on each render in between. */
static void check_phase_is_continuous(void)
{
    double last = -1.0;
    for (int r = 0; r <= 8; r++) {
        const double alpha = (double)(r % 4) / 4.0;
        const double phase = Game_FramePhase((uint32_t)(r / 4), 1u, 0u, alpha);
        Test_Check(phase >= last - 1e-12, "the phase never steps back inside a built frame");
        Test_Check(phase >= 0.0 && phase <= 1.0, "the phase stays in 0 to 1");
        if (r % 4)
            last = phase;
    }
    Test_Check(Game_FramePhase(0, 1u, 0u, 0.0) == 0.0 && Game_FramePhase(2, 1u, 0u, 0.0) == 1.0,
               "the phase runs from 0 on the build to 1 when the next frame is due");
}

/** The cartridge's text advance: the inked width and one gap, with its own pair kerning (A before T, L before T). */
static void check_font_parity(void)
{
    static uint8_t px[(UI_FONT_COLUMNS * 24) * (UI_FONT_ROWS * 24) * 4];
    memset(px, 255, sizeof px);
    const MoTechImage atlas = {UI_FONT_COLUMNS * 24, UI_FONT_ROWS * 24, px};
    uint8_t widths[UI_FONT_COUNT];
    for (unsigned i = 0; i < UI_FONT_COUNT; i++)
        widths[i] = (uint8_t)(8 + (i % 13));
    UI_Font font;
    Test_Check(UI_FontInit(&font, &atlas, widths) == MOTECH_OK && font.cell_h == 24, "the Sprite 2 grid is 24 pixel cells");
    static const char *const labels[] = {"ENTER TRIALS", "MULTIPLAYER", "PLAYER STATS", "OPTIONS", "QUIT GAME", "ATTACK",
                                         "LTD"};
    for (size_t i = 0; i < sizeof labels / sizeof labels[0]; i++) {
        float expect = 0.0f;
        for (const char *c = labels[i]; *c; c++) {
            float factor = 1.0f; /* Menu_GetGlyphAdvance: A before T 0.8, L before T 0.7 */
            if (*c == 'A' && c[1] == 'T')
                factor = 0.8f;
            else if (*c == 'L' && c[1] == 'T')
                factor = 0.7f;
            expect += *c == ' ' ? UI_FONT_SPACE : ((float)widths[(unsigned char)*c - UI_FONT_FIRST] + UI_FONT_TRACKING) * factor;
        }
        Test_Check(fabsf(UI_TextMeasure(&font, labels[i], (float)font.cell_h) - expect) < 1e-3f,
                   "a menu label measures as the sum of the cartridge's advances");
    }
    /* 1 to 1 with the sprite: a glyph of the cell's height is drawn at the sprite's own scale */
    Test_Check(fabsf(UI_TextMeasure(&font, "A", 48.0f) - 2.0f * ((float)widths['A' - UI_FONT_FIRST] + UI_FONT_TRACKING)) < 1e-3f,
               "the glyph scale follows the glyph height with no extra squeeze");
}

/** The gold of the menu text is a gradient: its top is lighter than its foot, and the highlighted row is the brighter gold. */
static void check_gold_gradient(void)
{
    const MwuiTheme *theme = mwui_theme_shared();
    Test_Check(bright(theme->color[MWUI_COLOR_TEXT_TOP]) > bright(theme->color[MWUI_COLOR_TEXT]),
               "a row's text is lighter on top than at its foot");
    Test_Check(bright(theme->color[MWUI_COLOR_TEXT_FOCUS_TOP]) > bright(theme->color[MWUI_COLOR_TEXT_FOCUS]),
               "the highlighted text is lighter on top than at its foot");
    Test_Check(bright(theme->color[MWUI_COLOR_TEXT_FOCUS_TOP]) > bright(theme->color[MWUI_COLOR_TEXT_TOP]),
               "the highlighted row is the brighter gold");
    Test_Check(bright(theme->color[MWUI_COLOR_TEXT_FOCUS]) > bright(theme->color[MWUI_COLOR_TEXT]),
               "the highlighted foot is the brighter gold");
    for (int c = MWUI_COLOR_TEXT_TOP; c <= MWUI_COLOR_TEXT_FOCUS_TOP; c++) {
        const uint32_t rgb = theme->color[c];
        const int r = (int)((rgb >> 16) & 0xFFu), g = (int)((rgb >> 8) & 0xFFu), b = (int)(rgb & 0xFFu);
        Test_Check(r >= g && g > b, "the gradient stays a gold: red over green over blue");
    }
}

/**
 * Runs the first menu parity checks.
 * @return 0 when every check passes
 */
int main(void)
{
    check_open_speed();
    check_open_at_render_rate();
    check_phase_is_continuous();
    check_font_parity();
    check_gold_gradient();
    return 0;
}
