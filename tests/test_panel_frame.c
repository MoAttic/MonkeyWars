/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The lit frame of the Enhanced Menus floating box (code/ui/n64c_panel_frame.h). */
#include "ui/n64c_panel_frame.h"
#include "test_check.h"
#include <math.h>

static unsigned alpha_of(uint32_t argb) { return argb >> 24; }

static void frame_is_six_cells_inside_the_box(void)
{
    N64cPanelFrameCell c[N64C_PANEL_FRAME_CELLS];
    const int n = n64c_panel_frame_cells(10.0f, 20.0f, 150.0f, 120.0f, 1.0f, 1.0f, 255, c, N64C_PANEL_FRAME_CELLS);
    Test_Check(n == N64C_PANEL_FRAME_CELLS, "the frame is six cells");
    for (int i = 0; i < n; ++i)
        Test_Check(c[i].x >= 10.0f && c[i].y >= 20.0f && c[i].x + c[i].w <= 150.001f && c[i].y + c[i].h <= 120.001f &&
                       c[i].w > 0.0f && c[i].h > 0.0f,
                   "every cell lies inside the box and so takes the box's own clip");
}

static void frame_is_lit_from_above(void)
{
    N64cPanelFrameCell c[N64C_PANEL_FRAME_CELLS];
    n64c_panel_frame_cells(0.0f, 0.0f, 140.0f, 100.0f, 1.0f, 1.0f, 255, c, N64C_PANEL_FRAME_CELLS);
    const N64cPanelFrameCell *glow = &c[0], *shade = &c[1], *rim_top = &c[4], *rim_bottom = &c[5];
    Test_Check(glow->y == 0.0f && alpha_of(glow->argb[0]) == N64C_PANEL_FRAME_GLOW_ALPHA && alpha_of(glow->argb[2]) == 0,
               "an amber glow settles down from the top edge and fades out");
    Test_Check((glow->argb[0] & 0xFFFFFFu) == (N64C_PANEL_FRAME_AMBER & 0xFFFFFFu), "the glow is amber");
    Test_Check(shade->y + shade->h == 100.0f && alpha_of(shade->argb[0]) == 0 &&
                   alpha_of(shade->argb[2]) == N64C_PANEL_FRAME_SHADE_ALPHA && (shade->argb[2] & 0xFFFFFFu) == 0,
               "the box deepens toward its bottom edge in black");
    Test_Check(alpha_of(rim_top->argb[0]) == N64C_PANEL_FRAME_RIM_TOP_ALPHA && rim_top->y == 0.0f,
               "a bright amber rim catches the top edge");
    Test_Check(alpha_of(rim_bottom->argb[0]) == N64C_PANEL_FRAME_RIM_BOTTOM_ALPHA &&
                   alpha_of(rim_bottom->argb[0]) < alpha_of(rim_top->argb[0]) && rim_bottom->y + rim_bottom->h == 100.0f,
               "a dimmer rim closes the bottom edge");
    Test_Check(c[2].x == 0.0f && c[3].x + c[3].w == 140.0f && alpha_of(c[2].argb[0]) == N64C_PANEL_FRAME_SIDE_ALPHA &&
                   alpha_of(c[2].argb[1]) == 0 && alpha_of(c[3].argb[1]) == N64C_PANEL_FRAME_SIDE_ALPHA &&
                   alpha_of(c[3].argb[0]) == 0,
               "each side deepens toward its own edge");
}

static void frame_follows_scale_and_alpha(void)
{
    N64cPanelFrameCell one[N64C_PANEL_FRAME_CELLS], two[N64C_PANEL_FRAME_CELLS], half[N64C_PANEL_FRAME_CELLS];
    n64c_panel_frame_cells(0.0f, 0.0f, 200.0f, 200.0f, 1.0f, 1.0f, 255, one, N64C_PANEL_FRAME_CELLS);
    n64c_panel_frame_cells(0.0f, 0.0f, 200.0f, 200.0f, 2.0f, 2.0f, 255, two, N64C_PANEL_FRAME_CELLS);
    n64c_panel_frame_cells(0.0f, 0.0f, 200.0f, 200.0f, 1.0f, 1.0f, 128, half, N64C_PANEL_FRAME_CELLS);
    Test_Check(fabsf(two[0].h - 2.0f * one[0].h) < 0.001f && fabsf(two[2].w - 2.0f * one[2].w) < 0.001f,
               "the glow and the sides follow the draw scale");
    Test_Check(alpha_of(half[0].argb[0]) == (unsigned)N64C_PANEL_FRAME_GLOW_ALPHA * 128u / 255u &&
                   alpha_of(half[4].argb[0]) == (unsigned)N64C_PANEL_FRAME_RIM_TOP_ALPHA * 128u / 255u,
               "every alpha follows the draw alpha, so the frame fades with the box");
    N64cPanelFrameCell none[N64C_PANEL_FRAME_CELLS];
    Test_Check(n64c_panel_frame_cells(0.0f, 0.0f, 200.0f, 200.0f, 1.0f, 1.0f, 0, none, N64C_PANEL_FRAME_CELLS) == 0,
               "a box faded out draws no frame");
}

static void small_and_bad_boxes(void)
{
    N64cPanelFrameCell c[N64C_PANEL_FRAME_CELLS];
    const int n = n64c_panel_frame_cells(0.0f, 0.0f, 12.0f, 20.0f, 1.0f, 1.0f, 255, c, N64C_PANEL_FRAME_CELLS);
    Test_Check(n == N64C_PANEL_FRAME_CELLS, "a small box still has its frame");
    Test_Check(c[0].h + c[1].h <= 20.001f && c[0].y + c[0].h <= c[1].y + 0.001f,
               "a box shorter than the glow and the shade shares its height and the two never overlap");
    Test_Check(c[2].w + c[3].w <= 12.001f, "the two sides never cross in a narrow box");
    Test_Check(n64c_panel_frame_cells(5.0f, 5.0f, 5.0f, 50.0f, 1.0f, 1.0f, 255, c, N64C_PANEL_FRAME_CELLS) == 0 &&
                   n64c_panel_frame_cells(5.0f, 5.0f, 50.0f, 5.0f, 1.0f, 1.0f, 255, c, N64C_PANEL_FRAME_CELLS) == 0,
               "an empty box has no frame");
    Test_Check(n64c_panel_frame_cells(0.0f, 0.0f, 50.0f, 50.0f, 1.0f, 1.0f, 255, c, N64C_PANEL_FRAME_CELLS - 1) == 0,
               "too little room for the cells writes none");
}

int main(void)
{
    frame_is_six_cells_inside_the_box();
    frame_is_lit_from_above();
    frame_follows_scale_and_alpha();
    small_and_bad_boxes();
    return 0;
}
