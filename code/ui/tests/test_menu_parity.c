/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_menu_parity.c
 * @brief The first menu after the press prompt: its opening runs at the cartridge's own speed, and its text is the archive Font 0 with the archive measure rule.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../../tests/test_menu_steps.h"
#include "../../../tests/test_check.h"
#include "../menu_transition.h"
#include "../mwui_theme.h"
#include "../ui_screen_type.h"
#include "../ui_text.h"
#include "COMMON/FIXED_STEP.H"
#include "motech/status.h"

/** The opening of a panel takes the original's five pictures, the main menu's too: no speedup and no slow down. */
static void check_open_speed(void)
{
    static const UI_ScreenType *const types[] = {&UI_SCREEN_MENU, &UI_SCREEN_RESULTS, &UI_SCREEN_MAIN};
    for (size_t m = 0; m < sizeof types / sizeof types[0]; m++) {
        MenuRun run;
        menu_run_init(&run, types[m]->in_anim, types[m]->out_anim);
        Test_Check(menu_run_open(&run, types[m]->in_sound), "a panel starts");
        int steps = 0;
        unsigned events = 0u;
        float tallest = 0.0f;
        while (run.phase != MENU_PHASE_OPEN && steps < 32) {
            events |= menu_run_step(&run, MENU_STEP);
            tallest = fmaxf(tallest, menu_run_view(&run, 0.0).pose.rows.y);
            steps++;
        }
        Test_Check(steps == STEPS_IN, "the opening is over on the step after its last picture");
        Test_Check(tallest == 1.2f, "the rows of every pane overshoot");
        const MenuPose rest = menu_run_view(&run, 0.0).pose;
        Test_Check((events & (unsigned)MWUI_EVENT_OPENED) != 0u && rest.rows.x == 1.0f && rest.rows.y == 1.0f, "it lands at full extent");
        /* 5 authored frames at 30 a second is 167 ms: the opening is not run in less */
        Test_Check(fabs(menu_anim_seconds(types[m]->in_anim) - 5.0 / GAME_AUTHORED_HZ) < 1e-9, "the opening lasts 167 ms");
    }
}

/**
 * The archive Font 0 rule: a line is the sum of its glyph widths plus the letter spacing once between each pair, no pair
 * kerning, scaled by the glyph box height over the line height.
 */
static void check_font_parity(void)
{
    enum { CELL = 24, PITCH = CELL + 2 * UI_FONT_GUTTER, SPACING = 2 };
    static uint8_t px[(UI_FONT_COLUMNS * PITCH) * (UI_FONT_ROWS * PITCH) * 4];
    memset(px, 255, sizeof px);
    const MoTechImage atlas = {UI_FONT_COLUMNS * PITCH, UI_FONT_ROWS * PITCH, px};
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

/**
 * Holds each screen type to what the cartridge's own menu code plays: how the screen comes and goes, and the cue of everything it
 * does. Two differ by choice. The cartridge opens the Options of a match with no slide and no thud, and here their steel sounds
 * as every other console does. The steel of character select and of weapon select lands with no thud, which is kept for a lock there.
 */
static void check_screen_types(void)
{
    static const struct {
        const UI_ScreenType *type;
        const MenuAnim *in, *out;
        uint32_t in_cue, land_cue, out_cue, move, turn, strap;
    } types[] = {
        {&UI_SCREEN_BOOT, &MENU_ANIM_SPRING_IN, &MENU_ANIM_FOLD_OUT, 0, 0, 0, 0, 0, 0},
        {&UI_SCREEN_BACKDROP, &MENU_ANIM_SPRING_IN, &MENU_ANIM_FOLD_OUT, 0, 0, 0, 0, 0, 0},
        {&UI_SCREEN_PROMPT, &MENU_ANIM_SPRING_IN, &MENU_ANIM_FOLD_OUT, 0, 0, 0, 0, 0, 0},
        {&UI_SCREEN_MENU, &MENU_ANIM_SPRING_IN, &MENU_ANIM_FOLD_OUT, 3703, 0, 3702, 3700, 3713, 3708},
        {&UI_SCREEN_MAIN, &MENU_ANIM_MAIN_IN, &MENU_ANIM_MAIN_OUT, 3703, 0, 3702, 3700, 3713, 3708},
        {&UI_SCREEN_OPTIONS, &MENU_ANIM_SPRING_IN, &MENU_ANIM_FOLD_OUT, 3703, 0, 3702, 3700, 3713, 3708},
        {&UI_SCREEN_OPTIONS_STEEL, &MENU_ANIM_DOORS_IN, &MENU_ANIM_DOORS_OUT, 3704, 3705, 3704, 3700, 3713, 3708},
        {&UI_SCREEN_RESULTS, &MENU_ANIM_CALM_IN, &MENU_ANIM_FOLD_OUT, 3703, 0, 3702, 3700, 3713, 3708},
        {&UI_SCREEN_PAUSE, &MENU_ANIM_STILL, &MENU_ANIM_STILL, 0, 0, 0, 3700, 3713, 3708},
        {&UI_SCREEN_PAUSE_DIALOG, &MENU_ANIM_STILL, &MENU_ANIM_STILL, 0, 0, 0, 3700, 3713, 3708},
        {&UI_SCREEN_CONSOLE, &MENU_ANIM_DOORS_IN, &MENU_ANIM_DOORS_OUT, 3704, 3705, 3704, 3700, 3713, 3708},
        {&UI_SCREEN_FIGHTERS, &MENU_ANIM_DOORS_IN, &MENU_ANIM_DOORS_OUT, 3704, 0, 3704, 3711, 3711, 3708},
        {&UI_SCREEN_RACKS, &MENU_ANIM_DOORS_IN, &MENU_ANIM_DOORS_OUT, 3704, 0, 3704, 3707, 3707, 3708},
        {&UI_SCREEN_MAP, &MENU_ANIM_DOORS_IN, &MENU_ANIM_DOORS_OUT, 3704, 3705, 3704, 3709, 3709, 3708},
        {&UI_SCREEN_MEDALS, &MENU_ANIM_DOORS_IN, &MENU_ANIM_DOORS_OUT, 3704, 3705, 3704, 3710, 3713, 3708},
        {&UI_SCREEN_CAREER, &MENU_ANIM_DOORS_IN, &MENU_ANIM_DOORS_OUT, 3704, 3705, 3704, 0, 0, 3708},
        {&UI_SCREEN_DIALOG, &MENU_ANIM_SPRING_IN, &MENU_ANIM_FOLD_OUT, 3703, 0, 3702, 3700, 3713, 3708},
        {&UI_SCREEN_NOTICE, &MENU_ANIM_SPRING_IN, &MENU_ANIM_FOLD_OUT, 3703, 0, 3715, 3700, 3713, 3708},
        {&UI_SCREEN_NOTICE_STEEL, &MENU_ANIM_DOORS_IN, &MENU_ANIM_DOORS_OUT, 3704, 3705, 3715, 3700, 3713, 3708},
        {&UI_SCREEN_COVER, &MENU_ANIM_STILL, &MENU_ANIM_STILL, 0, 0, 0, 0, 0, 0},
    };
    for (size_t i = 0; i < sizeof types / sizeof types[0]; i++) {
        const UI_ScreenType *type = types[i].type;
        Test_Check(type->in_anim == types[i].in && type->out_anim == types[i].out, "a screen comes and goes as on the cartridge");
        Test_Check((uint32_t)type->in_sound == types[i].in_cue && (uint32_t)type->land_sound == types[i].land_cue &&
                       (uint32_t)type->out_sound == types[i].out_cue,
                   "and sounds the cartridge's own cues on the way");
        Test_Check((uint32_t)type->move_sound == types[i].move && (uint32_t)type->turn_sound == types[i].turn &&
                       (uint32_t)type->strap_sound == types[i].strap,
                   "its cursor, its rows and its strap too");
    }
    Test_Check(MENU_SOUND_LEVEL == 1120 && MENU_SOUND_STATIC == 3701 && MENU_SOUND_WHOOSH == 3715, "as do the sounds of no one screen");
}

/**
 * Checks the screen change of the original: a close, the bare rock and an open, 12 pictures, 400 ms.
 */
static void check_screen_change(void)
{
    const double close = menu_anim_seconds(&MENU_ANIM_FOLD_OUT), open = menu_anim_seconds(&MENU_ANIM_SPRING_IN);
    Test_Check(fabs(close + MENU_BARE_SECONDS + open - 12.0 / GAME_AUTHORED_HZ) < 1e-9, "a screen change is 5 + 2 + 5 pictures");
    MenuRun run;
    menu_run_init(&run, &MENU_ANIM_SPRING_IN, &MENU_ANIM_FOLD_OUT);
    menu_run_show(&run);
    Test_Check(menu_run_close(&run, MENU_SOUND_CLOSE) && menu_run_step(&run, MENU_STEP / 2.0) == (unsigned)MWUI_EVENT_CLOSE_SOUND,
               "the change starts with the closing cue");
    static const float y_after[] = {0.667f, 0.333f, 0.046f, 0.046f, 0.046f};
    static const float x_after[] = {1.0f, 1.0f, 1.0f, 0.667f, 0.333f};
    for (int i = 0; i < 5; ++i) {
        if (i > 0)
            (void)menu_run_step(&run, i == 1 ? MENU_STEP / 2.0 : MENU_STEP);
        const MenuScale rows = menu_run_view(&run, 0.0).pose.rows;
        Test_Check(fabsf(rows.y - y_after[i]) < 1e-5f && fabsf(rows.x - x_after[i]) < 1e-5f, "the close shrinks the height, then the width");
    }
    (void)menu_run_step(&run, MENU_STEP);
    Test_Check(menu_run_view(&run, 0.0).pose.rows.x == 0.0f, "the closing ends after five pictures with no width");
    Test_Check((menu_run_step(&run, MENU_STEP) & (unsigned)MWUI_EVENT_CLOSED) != 0u && run.phase == MENU_PHASE_CLOSED, "and says so on the next step");
}

/**
 * Runs the first menu parity checks.
 * @return 0 when every check passes
 */
int main(void)
{
    check_screen_types();
    check_screen_change();
    check_open_speed();
    check_font_parity();
    return 0;
}
