/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The 9-Slice solver (code/ui/n64c_ninepatch.c): every branch, from a full nine cell cut to the refusals. */
#include "ui/n64c_ninepatch.h"
#include "test_check.h"
#include <math.h>

static bool near(double a, double b) { return fabs(a - b) < 1e-9; }

static void full_cut(void)
{
    N64cNineSlice c[N64C_NINE_CELLS];
    const int n = n64c_ninepatch_solve((N64cRect){0, 0, 100, 60}, 40, 20, (N64cNineInsets){10, 10, 4, 4}, 1.0, c);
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
    N64cNineSlice c[N64C_NINE_CELLS];
    n64c_ninepatch_solve((N64cRect){10, 20, 210, 120}, 40, 20, (N64cNineInsets){10, 10, 4, 4}, 2.0, c);
    Test_Check(near(c[0].dst.x0, 10) && near(c[0].dst.x1, 30) && near(c[0].dst.y0, 20) && near(c[0].dst.y1, 28),
               "corners scale uniformly and honour the destination origin");
}

static void three_slice(void)
{
    N64cNineSlice c[N64C_NINE_CELLS];
    const int n = n64c_ninepatch_solve((N64cRect){0, 0, 100, 50}, 40, 20, (N64cNineInsets){0, 0, 5, 5}, 1.0, c);
    Test_Check(n == 3, "a vertical 3-Slice keeps one column of three cells");
    Test_Check(n64c_rect_empty(c[0].dst) && !n64c_rect_empty(c[1].dst) && !n64c_rect_empty(c[4].dst),
               "side columns are empty, the middle column is not");
    const int h = n64c_ninepatch_solve((N64cRect){0, 0, 100, 50}, 40, 20, (N64cNineInsets){8, 8, 0, 0}, 1.0, c);
    Test_Check(h == 3, "a horizontal 3-Slice keeps one row of three cells");
}

static void squeezed(void)
{
    N64cNineSlice c[N64C_NINE_CELLS];
    const int n = n64c_ninepatch_solve((N64cRect){0, 0, 10, 100}, 40, 20, (N64cNineInsets){10, 10, 4, 4}, 1.0, c);
    Test_Check(n == 6, "a destination narrower than its corners closes the centre column");
    Test_Check(near(c[0].dst.x1, 5) && near(c[2].dst.x0, 5), "the two insets shrink together and meet");
    N64cNineSlice o[N64C_NINE_CELLS];
    n64c_ninepatch_solve((N64cRect){0, 0, 100, 100}, 20, 20, (N64cNineInsets){15, 15, 0, 0}, 1.0, o);
    Test_Check(near(o[3].src.x1, 0.5) && near(o[5].src.x0, 0.5), "insets that overrun the source are held inside it");
}

static void refusals(void)
{
    N64cNineSlice c[N64C_NINE_CELLS];
    const N64cRect ok = {0, 0, 10, 10};
    const N64cNineInsets in = {1, 1, 1, 1};
    Test_Check(n64c_ninepatch_solve((N64cRect){0, 0, 0, 10}, 4, 4, in, 1, c) == 0, "an empty destination answers 0");
    Test_Check(n64c_ninepatch_solve(ok, 0, 4, in, 1, c) == 0, "a source with no width answers 0");
    Test_Check(n64c_ninepatch_solve(ok, 4, 0, in, 1, c) == 0, "a source with no height answers 0");
    Test_Check(n64c_ninepatch_solve(ok, 4, 4, in, 0, c) == 0, "a scale of zero answers 0");
    Test_Check(n64c_ninepatch_solve(ok, 4, 4, (N64cNineInsets){-1, 1, 1, 1}, 1, c) == 0, "a negative left inset answers 0");
    Test_Check(n64c_ninepatch_solve(ok, 4, 4, (N64cNineInsets){1, -1, 1, 1}, 1, c) == 0, "a negative right inset answers 0");
    Test_Check(n64c_ninepatch_solve(ok, 4, 4, (N64cNineInsets){1, 1, -1, 1}, 1, c) == 0, "a negative top inset answers 0");
    Test_Check(n64c_ninepatch_solve(ok, 4, 4, (N64cNineInsets){1, 1, 1, -1}, 1, c) == 0, "a negative bottom inset answers 0");
    Test_Check(n64c_ninepatch_solve((N64cRect){NAN, 0, 10, 10}, 4, 4, in, 1, c) == 0, "NaN x0 answers 0");
    Test_Check(n64c_ninepatch_solve((N64cRect){0, NAN, 10, 10}, 4, 4, in, 1, c) == 0, "NaN y0 answers 0");
    Test_Check(n64c_ninepatch_solve((N64cRect){0, 0, INFINITY, 10}, 4, 4, in, 1, c) == 0, "infinite x1 answers 0");
    Test_Check(n64c_ninepatch_solve((N64cRect){0, 0, 10, INFINITY}, 4, 4, in, 1, c) == 0, "infinite y1 answers 0");
    Test_Check(n64c_ninepatch_solve(ok, NAN, 4, in, 1, c) == 0, "NaN source width answers 0");
    Test_Check(n64c_ninepatch_solve(ok, 4, NAN, in, 1, c) == 0, "NaN source height answers 0");
    Test_Check(n64c_ninepatch_solve(ok, 4, 4, in, NAN, c) == 0, "NaN scale answers 0");
    Test_Check(n64c_ninepatch_solve(ok, 4, 4, (N64cNineInsets){NAN, 1, 1, 1}, 1, c) == 0, "NaN inset left answers 0");
    Test_Check(n64c_ninepatch_solve(ok, 4, 4, (N64cNineInsets){1, NAN, 1, 1}, 1, c) == 0, "NaN inset right answers 0");
    Test_Check(n64c_ninepatch_solve(ok, 4, 4, (N64cNineInsets){1, 1, NAN, 1}, 1, c) == 0, "NaN inset top answers 0");
    Test_Check(n64c_ninepatch_solve(ok, 4, 4, (N64cNineInsets){1, 1, 1, NAN}, 1, c) == 0, "NaN inset bottom answers 0");
    for (int i = 0; i < N64C_NINE_CELLS; i++)
        Test_Check(n64c_rect_empty(c[i].dst), "refused cells come back empty");
}

int main(void)
{
    full_cut();
    scaled_corners();
    three_slice();
    squeezed();
    refusals();
    return 0;
}
