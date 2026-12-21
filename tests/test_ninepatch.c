/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The 9-Slice solver (code/ui/ninepatch.c): every branch, from a full nine cell cut to the refusals. */
#define _GNU_SOURCE
#include <fenv.h>
#include "ui/ninepatch.h"
#include "test_check.h"
#include <math.h>

static bool near(double a, double b) { return fabs(a - b) < 1e-9; }

static void full_cut(void)
{
    NineSlice c[NINE_CELLS];
    const int n = ninepatch_solve((NineRect){0, 0, 100, 60}, 40, 20, (NineInsets){10, 10, 4, 4}, 1.0, c);
    Test_Check(n == 9, "a roomy cut keeps all nine cells");
    Test_Check(near(c[0].dst.x1, 10) && near(c[0].dst.y1, 4), "top left corner keeps its source size");
    Test_Check(near(c[4].dst.x0, 10) && near(c[4].dst.x1, 90) && near(c[4].dst.y0, 4) && near(c[4].dst.y1, 56),
               "the centre stretches on both axes");
    Test_Check(near(c[8].dst.x0, 90) && near(c[8].dst.y0, 56) && near(c[8].dst.x1, 100) && near(c[8].dst.y1, 60),
               "bottom right corner sits in the corner");
    Test_Check(near(c[4].src.x0, 0.25) && near(c[4].src.x1, 0.75) && near(c[4].src.y0, 0.2) && near(c[4].src.y1, 0.8),
               "source rects are normalized");
    Test_Check(near(c[1].dst.x0, c[0].dst.x1) && near(c[1].dst.x1, c[2].dst.x0), "cells share their edges");
}

static void scaled_corners(void)
{
    NineSlice c[NINE_CELLS];
    ninepatch_solve((NineRect){10, 20, 210, 120}, 40, 20, (NineInsets){10, 10, 4, 4}, 2.0, c);
    Test_Check(near(c[0].dst.x0, 10) && near(c[0].dst.x1, 30) && near(c[0].dst.y0, 20) && near(c[0].dst.y1, 28),
               "corners scale uniformly and honour the destination origin");
}

static void three_slice(void)
{
    NineSlice c[NINE_CELLS];
    const int n = ninepatch_solve((NineRect){0, 0, 100, 50}, 40, 20, (NineInsets){0, 0, 5, 5}, 1.0, c);
    Test_Check(n == 3, "a vertical 3-Slice keeps one column of three cells");
    Test_Check(rect_empty(c[0].dst) && !rect_empty(c[1].dst) && !rect_empty(c[4].dst),
               "side columns are empty, the middle column is not");
    const int h = ninepatch_solve((NineRect){0, 0, 100, 50}, 40, 20, (NineInsets){8, 8, 0, 0}, 1.0, c);
    Test_Check(h == 3, "a horizontal 3-Slice keeps one row of three cells");
}

static void squeezed(void)
{
    NineSlice c[NINE_CELLS];
    const int n = ninepatch_solve((NineRect){0, 0, 10, 100}, 40, 20, (NineInsets){10, 10, 4, 4}, 1.0, c);
    Test_Check(n == 6, "a destination narrower than its corners closes the centre column");
    Test_Check(near(c[0].dst.x1, 5) && near(c[2].dst.x0, 5), "the two insets shrink together and meet");
    NineSlice o[NINE_CELLS];
    ninepatch_solve((NineRect){0, 0, 100, 100}, 20, 20, (NineInsets){15, 15, 0, 0}, 1.0, o);
    Test_Check(near(o[3].src.x1, 0.5) && near(o[5].src.x0, 0.5), "insets that overrun the source are held inside it");
}

static void refusals(void)
{
    NineSlice c[NINE_CELLS];
    const NineRect ok = {0, 0, 10, 10};
    const NineInsets in = {1, 1, 1, 1};
    Test_Check(ninepatch_solve((NineRect){0, 0, 0, 10}, 4, 4, in, 1, c) == 0, "an empty destination answers 0");
    Test_Check(ninepatch_solve(ok, 0, 4, in, 1, c) == 0, "a source with no width answers 0");
    Test_Check(ninepatch_solve(ok, 4, 0, in, 1, c) == 0, "a source with no height answers 0");
    Test_Check(ninepatch_solve(ok, 4, 4, in, 0, c) == 0, "a scale of zero answers 0");
    Test_Check(ninepatch_solve(ok, 4, 4, (NineInsets){-1, 1, 1, 1}, 1, c) == 0, "a negative left inset answers 0");
    Test_Check(ninepatch_solve(ok, 4, 4, (NineInsets){1, -1, 1, 1}, 1, c) == 0, "a negative right inset answers 0");
    Test_Check(ninepatch_solve(ok, 4, 4, (NineInsets){1, 1, -1, 1}, 1, c) == 0, "a negative top inset answers 0");
    Test_Check(ninepatch_solve(ok, 4, 4, (NineInsets){1, 1, 1, -1}, 1, c) == 0, "a negative bottom inset answers 0");
    Test_Check(ninepatch_solve((NineRect){NAN, 0, 10, 10}, 4, 4, in, 1, c) == 0, "NaN x0 answers 0");
    Test_Check(ninepatch_solve((NineRect){0, NAN, 10, 10}, 4, 4, in, 1, c) == 0, "NaN y0 answers 0");
    Test_Check(ninepatch_solve((NineRect){0, 0, INFINITY, 10}, 4, 4, in, 1, c) == 0, "infinite x1 answers 0");
    Test_Check(ninepatch_solve((NineRect){0, 0, 10, INFINITY}, 4, 4, in, 1, c) == 0, "infinite y1 answers 0");
    Test_Check(ninepatch_solve(ok, NAN, 4, in, 1, c) == 0, "NaN source width answers 0");
    Test_Check(ninepatch_solve(ok, 4, NAN, in, 1, c) == 0, "NaN source height answers 0");
    Test_Check(ninepatch_solve(ok, 4, 4, in, NAN, c) == 0, "NaN scale answers 0");
    Test_Check(ninepatch_solve(ok, 4, 4, (NineInsets){NAN, 1, 1, 1}, 1, c) == 0, "NaN inset left answers 0");
    Test_Check(ninepatch_solve(ok, 4, 4, (NineInsets){1, NAN, 1, 1}, 1, c) == 0, "NaN inset right answers 0");
    Test_Check(ninepatch_solve(ok, 4, 4, (NineInsets){1, 1, NAN, 1}, 1, c) == 0, "NaN inset top answers 0");
    Test_Check(ninepatch_solve(ok, 4, 4, (NineInsets){1, 1, 1, NAN}, 1, c) == 0, "NaN inset bottom answers 0");
    for (int i = 0; i < NINE_CELLS; i++)
        Test_Check(rect_empty(c[i].dst), "refused cells come back empty");
}

/* The game runs with the invalid and divide by zero traps unmasked, so a solve that makes a NaN or divides by zero is a
 * SIGFPE and not a bad number. Every skin's insets are cut into boxes of every shape on the window sizes the menu runs
 * at, with the traps on: 1562 x 947, 4:3, 21:9, 32:9 and a portrait window, and boxes from nothing to the whole window. */
typedef struct {
    double w, h, l, r, t, b;
} SweepSkin;
static const SweepSkin k_skins[] = {
    {64, 64, 16, 16, 16, 16}, {60, 60, 14, 14, 14, 14}, {36, 36, 10, 10, 10, 10}, {80, 80, 20, 20, 20, 20},
    {8, 1080, 0, 0, 0, 0},    {4, 4, 0, 0, 0, 0},       {48, 24, 8, 8, 4, 4},     {68, 12, 2, 2, 0, 0},
    {12, 32, 0, 0, 6, 6},     {48, 24, 8, 8, 4, 0},     {36, 40, 14, 14, 0, 15},  {40, 3, 0, 0, 0, 0},
};
static const double k_windows[][2] = {{1562, 947}, {1024, 768}, {1280, 960}, {2560, 1080},
                                      {3440, 1440}, {5120, 1440}, {1080, 1920}, {720, 1280}};
static const double k_sizes[] = {0.0, 1e-9, 0.25, 0.5, 1.0, 3.0, 7.5, 20.0, 33.3, 100.0, 281.0, 947.0, 1562.0, 5120.0};

static void trapped_sweep(void)
{
    const int saved = fegetexcept();
    feclearexcept(FE_ALL_EXCEPT);
    feenableexcept(FE_INVALID | FE_DIVBYZERO);
    int cells = 0;
    for (size_t wi = 0; wi < sizeof k_windows / sizeof *k_windows; ++wi) {
        const double scale = k_windows[wi][1] / 240.0;
        const double texel = (4.0 / 18.0) * scale;
        for (size_t si = 0; si < sizeof k_skins / sizeof *k_skins; ++si) {
            const SweepSkin *s = &k_skins[si];
            for (size_t xi = 0; xi < sizeof k_sizes / sizeof *k_sizes; ++xi)
                for (size_t yi = 0; yi < sizeof k_sizes / sizeof *k_sizes; ++yi) {
                    const double ox = k_windows[wi][0] * 0.37, oy = k_windows[wi][1] * 0.11;
                    NineSlice c[NINE_CELLS];
                    const int n = ninepatch_solve((NineRect){ox, oy, ox + k_sizes[xi], oy + k_sizes[yi]}, s->w, s->h,
                                                  (NineInsets){s->l, s->r, s->t, s->b}, texel, c);
                    cells += n;
                    Test_Check(n >= 0 && n <= NINE_CELLS, "a solve answers a cell count");
                    for (int i = 0; i < NINE_CELLS; i++)
                        Test_Check(isfinite(c[i].dst.x0) && isfinite(c[i].dst.x1) && isfinite(c[i].src.x0) &&
                                       isfinite(c[i].src.y1),
                                   "every cell of a solve is a finite number");
                }
        }
    }
    Test_Check(cells > 0, "the sweep cut real cells");
    feclearexcept(FE_ALL_EXCEPT);
    fedisableexcept(FE_ALL_EXCEPT);
    if (saved) feenableexcept(saved);
}

int main(void)
{
    trapped_sweep();
    full_cut();
    scaled_corners();
    three_slice();
    squeezed();
    refusals();
    return 0;
}
