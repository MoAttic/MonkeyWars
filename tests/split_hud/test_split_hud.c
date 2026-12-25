/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The layout of the match HUD in all seven split screen combos, on a 16:9 and a 4:3 frame, on extreme and uneven frames
 * and on both reference grids: the kill counter keeps the native right margin, the kill names end beside it, every sprite
 * keeps its shape, a ring of sprites, which marks the reticle, stays in the middle of its panel, no line of text leaves
 * its panel, the third view stands where its placement says and the panels hold still at every frame rate. The HUD is
 * authored for a frame at least as wide as its grid, so a narrower frame is not asked to hold the counter, the wheel, the
 * corner icon or a line of text inside a panel. */
#include "PORT/HUD_COUNTER.H"

#include <limits.h>
#include <math.h>
#include <stdio.h>

#include "COMMON/HUD_FIT.H"
#include "split_combos.h"

/** The kill counter as the cartridge authors it: its mover column and row, and the digits inside the counter. */
static const float k_mover_x = -82.0f, k_mover_y = 16.0f, k_digits = 48.0f, k_digit_width = 13.0f;

/** Pixels from the first kill digit to the right edge of each panel in a native frame of 1080 lines. The panels of a combo
 * whose counter passes column 200 of the grid hold it 12 columns further in. */
static const float k_margin[SPLIT_COMBO_COUNT][SPLIT_COMBO_MAX_VIEWS] = {
    {138.0f},
    {51.0f, 87.0f},
    {86.6f, 86.6f},
    {50.6f, 86.6f, 50.6f},
    {50.6f, 86.6f, 86.6f},
    {50.6f, 86.6f, 86.6f},
    {50.6f, 86.6f, 50.6f, 86.6f},
};

static int s_checks;

/** Checks one fact of a panel and names the panel when it fails. */
static void expect(bool holds, const char *what, const SplitCombo *combo, const SplitFrame *frame, int view) {
    char text[200];
    (void)snprintf(text, sizeof text, "%s: %s, %s, view %d", what, combo->name, frame->name, view + 1);
    Test_Check(holds, text);
    ++s_checks;
}

static bool near_to(float a, float b, float slack) {
    return fabsf(a - b) <= slack;
}

/** Checks every element of one panel. px and py are the target pixels of one reference pixel. */
static void check_panel(size_t c, const SplitFrame *frame, int index, const HudCounterView *view, float px, float py) {
    const SplitCombo *combo = &split_combos[c];
    const float right = view->left + view->width, bottom = view->top + view->height;
    const bool wide = view->square <= 1.0001f;

    /* The kill counter. The margin is a share of the frame height, so it is compared on 1080 lines. */
    const HudScorePlace score = Hud_ScorePlace(view, k_mover_x, k_mover_y);
    const float digits = score.x + k_digits * score.across;
    expect(near_to((right - digits) * px * 1080.0f / frame->height, k_margin[c][index], 1.0f),
           "the kills keep the native right margin", combo, frame, index);
    expect(!wide || (score.x > view->left && digits + 2.0f * k_digit_width * score.across <= right),
           "two kill digits stay in the panel", combo, frame, index);
    expect(near_to(score.across * px, score.scale * py, 0.01f), "the kills keep square pixels", combo, frame, index);
    expect(score.y >= view->top && score.y < view->top + view->height * 0.25f, "the kills stay at the top", combo, frame,
           index);

    /* The kill names end 12 reference pixels before the counter, whatever their width, at the drawn width of the glyphs. */
    for (int step = 0; step < 4; ++step) {
        const float width = 20.0f + 45.0f * (float)step;
        const float end = Hud_KillNameLeft(score.x, width, 0.0f, view->square) + width * view->square;
        expect(near_to((score.x - end) * px, 12.0f * view->square * px, 0.05f), "a kill name ends beside the counter", combo,
               frame, index);
    }

    /* A ring of 64 texel icons at the largest size the wheels draw. */
    float sumX = 0.0f, sumY = 0.0f;
    for (int slot = 0; slot < 8; ++slot) {
        const float angle = (float)slot * 0.785398163f;
        const HudSpritePlace icon =
            Hud_CentredSprite(view, 320.0f, 240.0f, 0.6f * sinf(angle), -0.6f * cosf(angle), 64.0f, 64.0f, 1.3f);
        const float width = 64.0f * icon.scaleX * view->square, height = 64.0f * icon.scaleY;
        expect(near_to(width * px / (height * py), 1.0f, 0.05f), "a wheel icon keeps its shape", combo, frame, index);
        expect(!wide || (icon.x >= view->left - 0.5f && icon.x + width <= right + 0.5f && icon.y >= view->top - 0.5f &&
                         icon.y + height <= bottom + 0.5f),
               "a wheel icon stays in the panel", combo, frame, index);
        sumX += icon.x + width * 0.5f;
        sumY += icon.y + height * 0.5f;
    }
    expect(near_to(sumX / 8.0f, view->left + view->width * 0.5f, 0.05f) &&
               near_to(sumY / 8.0f, view->top + view->height * 0.5f, 0.05f),
           "the wheel stands in the middle of the panel", combo, frame, index);

    /* The Frag Tag and flag icon of the lower right corner. */
    const HudSpritePlace corner = Hud_CornerSprite(view, -50.0f);
    expect(near_to(corner.scaleX, corner.scaleY, 0.0001f) &&
               near_to((right - corner.x) * px, (bottom - corner.y) * py, 0.05f) && (!wide || corner.x > view->left),
           "the corner icon keeps its shape and its distance from both edges", combo, frame, index);

    /* The longest centred line. */
    const float limit = Hud_LineLimit(view->referenceWidth, view->width, view->square);
    expect(limit > 0.0f && (!wide || limit * view->square < view->width), "the longest line fits the panel", combo, frame,
           index);
    if (combo->views == 1) {
        expect(near_to(limit, view->referenceWidth - 44.0f, 0.001f), "one view keeps the limit of the cartridge", combo, frame,
               index);
    }
}

/** Checks every panel of every combo on one frame and grid. */
static void check_frame(const SplitGrid *grid, const SplitFrame *frame) {
    const float px = frame->width / grid->width, py = frame->height / grid->height;
    for (size_t c = 0; c < SPLIT_COMBO_COUNT; ++c) {
        Com_ViewRect rects[SPLIT_COMBO_MAX_VIEWS];
        Split_ComboRects(&split_combos[c], grid, rects);
        for (int i = 0; i < split_combos[c].views; ++i) {
            const HudCounterView view = {rects[i].left, rects[i].top, rects[i].width, rects[i].height,
                                         grid->width,   grid->height, Hud_FitSquareWidth(px, py)};
            check_panel(c, frame, i, &view, px, py);
        }
    }
}

/**
 * The third of three views stands at the left, the centre or the right of the lower half of a reference viewport of any
 * size, and a viewport tall enough to stack the views in one column has one place for it.
 */
static void check_placements(float width, float height) {
    const SplitGrid grid = {width, height};
    const bool stacked = height > width * 2.0f;
    for (int placement = 0; placement < COM_SPLIT_PLACE_COUNT; ++placement) {
        const SplitCombo combo = {"3P", 3, COM_SPLIT_LAYOUT_COLUMNS, placement};
        Com_ViewRect rects[SPLIT_COMBO_MAX_VIEWS];
        Split_ComboRects(&combo, &grid, rects);
        const float slack = width * 1e-5f;
        const float cell = stacked ? width : width * 0.5f;
        const float left = stacked ? 0.0f : (float)placement * width * 0.25f;
        Test_Check(near_to(rects[2].left, left, slack) && near_to(rects[2].width, cell, slack),
                   "the third view stands where its placement says");
        Test_Check(rects[2].top > rects[0].top && rects[2].left + rects[2].width <= width + slack,
                   "the third view stays in the lower part of the viewport");
    }
}

/** The panels of a combo are the same at every solve of one second of frames. */
static void check_rate(int rate) {
    for (size_t c = 0; c < SPLIT_COMBO_COUNT; ++c) {
        Com_ViewRect first[SPLIT_COMBO_MAX_VIEWS], next[SPLIT_COMBO_MAX_VIEWS];
        Split_ComboRects(&split_combos[c], &split_grids[0], first);
        for (int frame = 1; frame < rate; ++frame) {
            Split_ComboRects(&split_combos[c], &split_grids[0], next);
            for (int i = 0; i < split_combos[c].views; ++i) {
                Test_Check(next[i].left == first[i].left && next[i].top == first[i].top &&
                               next[i].width == first[i].width && next[i].height == first[i].height,
                           "a panel holds still from frame to frame");
            }
        }
    }
}

/** A value that names no placement is refused and leaves no division behind. */
static void check_refusals(void) {
    Com_ViewportSpec spec = {.width = 480.0f, .height = 360.0f, .ideal_cell_aspect = 4.0f / 3.0f, .count = 3};
    unsigned char cells[COM_VIEWPORT_MAX_CELLS];
    Test_Check(Com_SplitApplyPlacement(-1, &spec, cells) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyPlacement(COM_SPLIT_PLACE_COUNT, &spec, cells) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyPlacement(COM_SPLIT_PLACE_RIGHT, NULL, cells) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyPlacement(COM_SPLIT_PLACE_RIGHT, &spec, NULL) == COM_SPLIT_ERR_LAYOUT,
               "a missing argument or an unknown placement is refused");
    spec.count = 0;
    Test_Check(Com_SplitApplyPlacement(COM_SPLIT_PLACE_RIGHT, &spec, cells) == COM_SPLIT_ERR_SURFACE,
               "a division of no views is refused");
    Test_Check(Com_SplitApplyPlacement(INT_MIN, &spec, cells) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyPlacement(INT_MAX, &spec, cells) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyLayout(-1, 2, &spec) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyLayout(COM_SPLIT_LAYOUT_COUNT, 2, &spec) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyLayout(COM_SPLIT_LAYOUT_ROWS, 2, NULL) == COM_SPLIT_ERR_LAYOUT,
               "a layout value outside its range is refused");
    static const int counts[] = {-1, COM_VIEWPORT_MAX_CELLS + 1, INT_MIN, INT_MAX};
    for (size_t i = 0; i < sizeof counts / sizeof *counts; ++i) {
        spec.count = counts[i];
        Test_Check(Com_SplitApplyPlacement(COM_SPLIT_PLACE_RIGHT, &spec, cells) == COM_SPLIT_ERR_SURFACE,
                   "a count of views outside the contract is refused");
    }
    spec.count = 3;
    static const float sizes[] = {0.0f, -1.0f, NAN, INFINITY};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i) {
        spec.width = sizes[i];
        Test_Check(Com_SplitApplyPlacement(COM_SPLIT_PLACE_RIGHT, &spec, cells) == COM_SPLIT_ERR_SURFACE,
                   "a viewport with no usable size is refused");
    }
}

/** The fit of a picture stays inside a target of any size, and a target or scale of nothing is refused. */
static void check_fit_edges(void) {
    HudFitFrame fit;
    for (size_t f = 0; f < sizeof split_dynamic_frames / sizeof *split_dynamic_frames; ++f) {
        const uint32_t width = (uint32_t)split_dynamic_frames[f].width;
        const uint32_t height = (uint32_t)split_dynamic_frames[f].height;
        Test_Check(Hud_FitContain(width, height, 480, 360, &fit), "an extreme target has a fit");
        Test_Check(fit.x >= 0.0f && fit.y >= 0.0f && fit.x + fit.width <= split_dynamic_frames[f].width + 0.01f &&
                       fit.y + fit.height <= split_dynamic_frames[f].height + 0.01f &&
                       near_to(fit.width / fit.height, 4.0f / 3.0f, 0.001f),
                   "the fit keeps the shape inside the target");
    }
    Test_Check(!Hud_FitContain(0, 777, 480, 360, &fit) && !Hud_FitContain(1337, 0, 480, 360, &fit) &&
                   !Hud_FitContain(1337, 777, 0, 360, &fit) && !Hud_FitContain(1337, 777, 480, 0, &fit) &&
                   !Hud_FitContain(1337, 777, 480, 360, NULL),
               "an empty target, picture or result is refused");
    Test_Check(Hud_FitSquareWidth(0.0f, 1.0f) == 1.0f && Hud_FitSquareWidth(-1.0f, 1.0f) == 1.0f &&
                   Hud_FitSquareWidth(NAN, 1.0f) == 1.0f,
               "a scale of nothing leaves the width alone");
}

int main(void) {
    for (size_t g = 0; g < SPLIT_GRID_COUNT; ++g) {
        for (size_t f = 0; f < SPLIT_FRAME_COUNT; ++f) {
            check_frame(&split_grids[g], &split_frames[f]);
        }
        for (size_t f = 0; f < sizeof split_dynamic_frames / sizeof *split_dynamic_frames; ++f) {
            check_frame(&split_grids[g], &split_dynamic_frames[f]);
        }
    }
    for (size_t f = 0; f < sizeof split_dynamic_frames / sizeof *split_dynamic_frames; ++f) {
        check_placements(split_dynamic_frames[f].width, split_dynamic_frames[f].height);
    }
    for (size_t r = 0; r < sizeof split_rates / sizeof *split_rates; ++r) {
        check_rate(split_rates[r]);
    }
    check_refusals();
    check_fit_edges();
    (void)printf("split_hud: %d checks over %zu combos, 5 frames and 2 grids\n", s_checks, SPLIT_COMBO_COUNT);
    return 0;
}
