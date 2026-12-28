/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file test_menu_parity.c
 * @brief The first menu after the press prompt: its opening runs at the cartridge's own speed, holds each pose for its
 *        built frame, and its text is the archive Font 0 with the archive measure rule.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../../tests/test_check.h"
#include "../menu_cues.h"
#include "../mwui_theme.h"
#include "../mwui_transition.h"
#include "../ui_text.h"
#include "COMMON/FIXED_STEP.H"
#include "motech/status.h"

/** The opening of a panel takes the original's six ticks, the main menu's too: no speedup and no slow down. */
static void check_open_speed(void)
{
    static const MwuiMotion motions[] = {MWUI_MOTION_SPRING, MWUI_MOTION_CALM, MWUI_MOTION_MAIN};
    for (size_t m = 0; m < sizeof motions / sizeof motions[0]; m++) {
        MwuiTransition t;
        Test_Check(mwui_transition_init(&t, motions[m]) == MOTECH_OK, "a panel starts");
        Test_Check(mwui_transition_open(&t) == MWUI_EVENT_OPEN_SOUND, "the opening sounds");
        int ticks = 0;
        unsigned events = 0u;
        float tallest = 0.0f;
        while (t.page.phase != MOTECH_UI_OPEN && ticks < 32) {
            events |= (unsigned)mwui_transition_step(&t);
            tallest = fmaxf(tallest, mwui_transition_pose(&t).rows.y);
            ticks++;
        }
        Test_Check(ticks == MWUI_OPEN_TICKS && ticks == 6, "the opening takes six built frames, as the original's");
        Test_Check(tallest == 1.2f, "the rows of every pane overshoot");
        Test_Check((events & (unsigned)MWUI_EVENT_OPENED) != 0u && mwui_transition_pose(&t).rows.x == 1.0f &&
                       mwui_transition_pose(&t).rows.y == 1.0f,
                   "it lands at full extent");
        Test_Check(mwui_transition_hold_ticks(&t) == MWUI_SWITCH_HOLD_TICKS, "it holds the rock as long as any panel");
        /* 6 built frames of two steps at 60 a second is 200 ms: the opening is not run in less */
        Test_Check(fabs((double)ticks * (double)GAME_TICKS_PER_FRAME / GAME_TICK_HZ - 12.0 / 60.0) < 1e-9,
                   "200 ms at 60 steps");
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

/** A frame phase that is not a number or out of range stays in 0 to 1. */
static void check_hostile_phase(void)
{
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

/**
 * Holds every act of the menus to the cue the cartridge plays for it, and every change to its cue and its sweep.
 */
static void check_menu_table(void)
{
    static const struct {
        MenuAct act;
        uint32_t cue;
    } acts[] = {{MENU_ACT_NONE, 0},      {MENU_ACT_OPEN, 3703},   {MENU_ACT_CLOSE, 3702},   {MENU_ACT_SLIDE, 3704},
                {MENU_ACT_LAND, 3705},   {MENU_ACT_TICK, 3700},   {MENU_ACT_TURN, 3713},    {MENU_ACT_LEVEL, 1120},
                {MENU_ACT_STATIC, 3701}, {MENU_ACT_STRAP, 3708},  {MENU_ACT_REFUSE, 3708},  {MENU_ACT_BOT, 3712},
                {MENU_ACT_FIGHTER, 3711}, {MENU_ACT_ITEM, 3707},  {MENU_ACT_PLACE, 3709},   {MENU_ACT_MEDAL, 3710},
                {MENU_ACT_WHOOSH, 3715}};
    Test_Check(sizeof acts / sizeof acts[0] == MENU_ACT_KINDS, "every act is held");
    for (size_t i = 0; i < sizeof acts / sizeof acts[0]; i++)
        Test_Check(menu_cue(acts[i].act) == acts[i].cue, "an act sounds the cartridge's own cue");

    static const struct {
        MenuGo go;
        int ticks;
    } sweeps[] = {{MENU_GO_PAUSE_OPTIONS, 10}, {MENU_GO_PAUSE_RETURN, 10}, {MENU_GO_MATCH_QUIT, 11},
                  {MENU_GO_MATCH_SKIP, 11},    {MENU_GO_MATCH_START, 11},  {MENU_GO_TRIAL_START, 18},
                  {MENU_GO_RESULTS, 11},       {MENU_GO_TITLE, 11},        {MENU_GO_DESKTOP, 11},
                  {MENU_GO_BOOT, 11}};
    for (size_t i = 0; i < sizeof sweeps / sizeof sweeps[0]; i++) {
        const MenuTransition transition = menu_transition(sweeps[i].go);
        Test_Check(transition.act == MENU_ACT_WHOOSH && lround(menu_sweep_dark_seconds(transition.sweep) * 30.0) == sweeps[i].ticks &&
                       fabs(menu_sweep_seconds(transition.sweep) - menu_sweep_dark_seconds(transition.sweep) - 0.5) < 1e-12,
                   "a change that covers the picture whooshes and takes its measured ticks");
    }
    const MenuTransition pause = menu_transition(MENU_GO_PAUSE);
    Test_Check(sizeof sweeps / sizeof sweeps[0] == MENU_GO_KINDS - 1 && pause.act == MENU_ACT_NONE && pause.sweep == MENU_SWEEP_KINDS,
               "the pause alone is silent and covers nothing");
}

/**
 * Holds the frames and the pages to what the cartridge's own menu code plays: which cue its panels slide, land and fold with, and
 * which one each page answers its cursor, its rows and its strap with.
 */
static void check_page_tables(void)
{
    const MenuFrameCues glass = menu_frame_cues(MENU_FRAME_GLASS), steel = menu_frame_cues(MENU_FRAME_STEEL);
    const MenuFrameCues still = menu_frame_cues(MENU_FRAME_STILL);
    Test_Check(menu_cue(glass.arrive) == 3703 && glass.land == MENU_ACT_NONE && menu_cue(glass.depart) == 3702, "glass folds");
    Test_Check(menu_cue(steel.arrive) == 3704 && menu_cue(steel.land) == 3705 && menu_cue(steel.depart) == 3704,
               "steel slides, lands with a thud and slides away");
    Test_Check(still.arrive == MENU_ACT_NONE && still.land == MENU_ACT_NONE && still.depart == MENU_ACT_NONE,
               "a still panel makes no sound");
    static const struct {
        MenuPage page;
        uint32_t move, turn, strap, leaves;
    } pages[] = {{MENU_PAGE_SILENT, 0, 0, 0, 0},
                 {MENU_PAGE_LIST, 3700, 3713, 3708, 3700},
                 {MENU_PAGE_OPTIONS, 3700, 3713, 3708, 3700},
                 {MENU_PAGE_NOTICE, 3700, 3713, 3708, 3700},
                 {MENU_PAGE_RESULTS, 3700, 3713, 3708, 0},
                 {MENU_PAGE_BOTS, 3712, 3713, 0, 0},
                 {MENU_PAGE_FIGHTERS, 3711, 3711, 3708, 3704},
                 {MENU_PAGE_RACKS, 3707, 3707, 3708, 3704},
                 {MENU_PAGE_MAP, 3709, 3709, 3708, 0},
                 {MENU_PAGE_MEDALS, 3710, 3713, 3708, 0}};
    Test_Check(sizeof pages / sizeof pages[0] == MENU_PAGE_KINDS, "every page is held");
    for (size_t i = 0; i < sizeof pages / sizeof pages[0]; i++) {
        const MenuCueSheet sheet = menu_cue_sheet(pages[i].page, MENU_FRAME_STEEL);
        Test_Check(menu_cue(sheet.move) == pages[i].move && menu_cue(sheet.turn) == pages[i].turn &&
                       menu_cue(sheet.strap) == pages[i].strap && menu_cue(sheet.leaves) == pages[i].leaves,
                   "a page answers with the cartridge's own cues");
        const MenuCueSheet paused = menu_cue_sheet(pages[i].page, MENU_FRAME_STILL);
        Test_Check(paused.move == MENU_ACT_NONE && paused.turn == MENU_ACT_NONE && paused.strap == MENU_ACT_NONE &&
                       paused.leaves == MENU_ACT_NONE && paused.hears == 0,
                   "a page that is simply there is silent, as the pause bay");
    }
    Test_Check(menu_cue_sheet(MENU_PAGE_SILENT, MENU_FRAME_GLASS).hears == 0 &&
                   menu_cue_sheet(MENU_PAGE_RESULTS, MENU_FRAME_GLASS).hears == 0,
               "the boot and the results never sound their frame");
}

/**
 * Checks the screen change of the original: a close, a hold, an open, 13 built frames, 433 ms.
 */
static void check_screen_change(void)
{
    Test_Check(MWUI_CLOSE_TICKS + MWUI_SWITCH_HOLD_TICKS + MWUI_OPEN_TICKS == 13, "a screen change is 6 + 1 + 6 built frames");
    Test_Check(MWUI_SWITCH_HOLD_TICKS > 0, "and the rock is bare between them");
    MwuiTransition now;
    Test_Check(mwui_transition_init(&now, MWUI_MOTION_SPRING) == MOTECH_OK, "a panel starts");
    mwui_transition_show(&now);
    Test_Check(mwui_transition_close(&now) == MWUI_EVENT_CLOSE_SOUND, "the change starts with the closing cue");
    static const float y_after[MWUI_CLOSE_TICKS - 1] = {0.667f, 0.333f, 0.046f, 0.046f, 0.046f};
    static const float x_after[MWUI_CLOSE_TICKS - 1] = {1.0f, 1.0f, 1.0f, 0.667f, 0.333f};
    for (int i = 0; i < MWUI_CLOSE_TICKS - 1; ++i) {
        (void)mwui_transition_step(&now);
        Test_Check(fabsf(mwui_transition_pose(&now).rows.y - y_after[i]) < 1e-5f &&
                       fabsf(mwui_transition_pose(&now).rows.x - x_after[i]) < 1e-5f,
                   "the close shrinks the height, then the width");
    }
    (void)mwui_transition_step(&now);
    Test_Check(now.page.phase == MOTECH_UI_CLOSED && mwui_transition_pose(&now).rows.x == 0.0f,
               "the closing ends in six ticks with no width");
    const double seconds = 13.0 * (double)GAME_TICKS_PER_FRAME / GAME_TICK_HZ;
    Test_Check(fabs(seconds * 1000.0 - 433.3333333) < 1e-5, "a screen change takes 433 ms at the 2 step frame");
}

/**
 * Runs the first menu parity checks.
 * @return 0 when every check passes
 */
int main(void)
{
    check_menu_table();
    check_page_tables();
    check_screen_change();
    check_open_speed();
    check_phase_is_continuous();
    check_hostile_phase();
    check_font_parity();
    return 0;
}
